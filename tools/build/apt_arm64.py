#!/usr/bin/env python3
"""Let apt on an amd64 Ubuntu 24.04 PC install arm64 packages. Used by setup-ubuntu.sh.

  apt_arm64.py plan    show what would change
  apt_arm64.py apply   change it (needs root)

Ubuntu serves arm64 from ports.ubuntu.com, not from its usual archive. So the entries of that archive
must not be asked for arm64, and an arm64 source is added if there is none. Other entries are never
changed. When they leave it unclear what to do, this stops before the first change.
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path
from urllib.parse import urlsplit

RELEASE = "noble"
NEEDED = {(f"{RELEASE}{pocket}", part) for pocket in ("", "-updates") for part in ("main", "universe")}
PORTS = "ports.ubuntu.com"
ADDED = "sources.list.d/peel-3ds-arm64.sources"
KEYRING = "/usr/share/keyrings/ubuntu-archive-keyring.gpg"
SOURCE = f"""# Added by tools/setup-ubuntu.sh of Peel-3DS
Types: deb
URIs: http://{PORTS}/ubuntu-ports/
Suites: {RELEASE} {RELEASE}-updates {RELEASE}-security
Components: main universe
Architectures: arm64
Signed-By: {KEYRING}
"""


class Conflict(Exception):
    pass


class Entry:
    """One enabled deb entry: a stanza of a .sources file or a line of a .list file."""

    def __init__(self, name, line, uris, suites, parts, archs, removed, removed_line=None):
        self.name, self.line = name, line  # line: index of the line that a change belongs to
        self.removed_line = removed_line  # that of an Architectures-Remove field
        self.uris, self.suites, self.parts = uris, suites, parts
        self.archs, self.removed = archs, removed  # archs is None without a limit

    def __str__(self):
        return f"{self.name}, line {self.line + 1} ({' '.join(self.uris)})"

    def asks_arm64(self):
        return (self.archs is None or "arm64" in self.archs) and "arm64" not in self.removed


def stanzas(text):
    """The stanzas of a .sources file as {field: (line index, value)}. The last of equal fields counts."""
    fields, last = {}, None
    for number, line in enumerate([*text.split("\n"), ""]):
        line = line.rstrip("\r")
        # Only an empty line ends a stanza. One with a space or a comment does not.
        if not line:
            if fields:
                yield fields
            fields, last = {}, None
        elif line.startswith("#"):
            continue
        elif line[0] in " \t":
            if last:
                fields[last] = (fields[last][0], (fields[last][1] + " " + line.strip()).strip())
        elif ":" in line:
            last, value = line.split(":", 1)
            last = last.strip().lower()
            fields[last] = (number, value.strip())


def is_off(value):
    """The values that apt takes for no. It takes any other for yes."""
    return value.lower() in ("no", "false", "without", "off", "disable") or re.fullmatch("0+", value) is not None


def read_sources(name, text):
    for fields in stanzas(text):
        def words(field):
            return fields.get(field, (0, ""))[1].replace(",", " ").split()
        if "deb" not in words("types") or is_off(fields.get("enabled", (0, ""))[1]):
            continue
        archs = words("architectures") + words("architectures-add") if words("architectures") else None
        yield Entry(name, fields["types"][0], words("uris"), words("suites"), words("components"), archs,
                    words("architectures-remove"), fields.get("architectures-remove", (None,))[0])


LINE = re.compile(r"^\s*deb\s+(?:\[(?P<options>[^]]*)\]\s*)?(?P<uri>\S+)\s+(?P<suite>\S+)(?P<parts>[^#]*)")


def read_list(name, text):
    for number, line in enumerate(text.split("\n")):
        match = LINE.match(line)
        if not match:
            continue
        # The last of equal options counts.
        options = dict(option.partition("=")[::2] for option in (match["options"] or "").split())

        def words(option):
            return options.get(option, "").replace(",", " ").split()
        archs = words("arch") + words("arch+") if words("arch") else None
        yield Entry(name, number, [match["uri"]], [match["suite"]], match["parts"].split(), archs, words("arch-"))


# apt passes over every other name, such as one with a space or a leading dot.
NAME = re.compile(r"[A-Za-z0-9_:-][A-Za-z0-9_:.-]*\.(list|sources)")


def read(apt):
    """The text of every source file that apt reads, by its name below /etc/apt."""
    files = [apt / "sources.list", *sorted((apt / "sources.list.d").glob("*"))]
    return {path.relative_to(apt).as_posix(): path.read_bytes().decode("utf-8", "surrogateescape")
            for path in files if NAME.fullmatch(path.name) and path.is_file()}


def entries(files):
    for name, text in files.items():
        yield from (read_sources if name.endswith(".sources") else read_list)(name, text)


def mirrors(uri, root):
    """The servers behind a URI. GitHub's runners name theirs in a file (mirror+file:)."""
    if not uri.startswith(("mirror+file:", "mirror:file:")):
        return [uri]
    path = root / urlsplit(uri.split(":", 1)[1].removeprefix("file:")).path.lstrip("/")
    try:
        lines = path.read_text(encoding="utf-8").splitlines()
    except OSError:
        return [uri]
    return [line.split()[0] for line in lines if line.strip() and not line.startswith("#")] or [uri]


def host(uri):
    return (urlsplit(uri).hostname or "").lower()


def x86_archive(uri):
    """Ubuntu's own archive, which has no arm64."""
    name = host(uri)
    return name in ("archive.ubuntu.com", "security.ubuntu.com") or name.endswith(".archive.ubuntu.com")


def make_plan(files, root=Path("/"), foreign=()):
    """The new text of each file to write, and the URIs that lose arm64. Raises Conflict if the entries are unclear."""
    found = list(entries(files))
    # What each server offers here. This tells a mirror of Ubuntu from another repository for noble.
    offers = {}
    for entry in found:
        for uri in entry.uris:
            offers.setdefault(uri.rstrip("/"), []).append(entry)

    def is_ubuntu(uri):
        suites = {s for e in offers[uri.rstrip("/")] for s in e.suites}
        parts = {p for e in offers[uri.rstrip("/")] for p in e.parts}
        return not uri.startswith("cdrom:") and RELEASE in {s.split("-")[0] for s in suites} and bool(
            parts & {"universe", "restricted", "multiverse"} or suites & {f"{RELEASE}-updates", f"{RELEASE}-security"})

    limit, have, ports = [], set(), []
    for entry in found:
        servers = [server for uri in entry.uris for server in mirrors(uri, root)]
        official = [x86_archive(server) for server in servers]
        if any(host(server) == PORTS for server in servers):
            ports.append(entry)
        if not entry.asks_arm64():
            continue
        if any(official):
            if not all(official):
                raise Conflict(f"{entry} mixes Ubuntu's archive, which has no arm64, with another server. "
                               "Split it into two entries")
            if entry.archs is not None:
                raise Conflict(f"{entry} asks Ubuntu's archive for arm64, which it does not have. "
                               "Take arm64 out of its architectures")
            limit.append(entry)
        elif any(is_ubuntu(uri) for uri in entry.uris):
            if entry.archs is None and "arm64" not in foreign and entry not in ports:
                raise Conflict(f"{entry} looks like a mirror of Ubuntu and names no architectures. If it has no arm64, "
                               "limit it to amd64 (Architectures: amd64, or [arch=amd64]). If it has, name both")
            have |= {(suite, part) for suite in entry.suites for part in entry.parts}

    changes = {}
    if not NEEDED <= have:
        if have & NEEDED:
            missing = ", ".join(" ".join(pair) for pair in sorted(NEEDED - have))
            raise Conflict(f"The existing arm64 sources lack: {missing}. Add these to them")
        if ports:
            raise Conflict(f"{ports[0]} uses {PORTS}, but not for arm64. Add arm64 to its architectures")
        if ADDED in files:
            raise Conflict(f"{ADDED} exists, but gives no arm64 packages. Correct or delete it")
        changes[ADDED] = SOURCE
    for entry in sorted(limit, key=lambda e: -e.line):
        lines = changes.get(entry.name, files[entry.name]).split("\n")
        if entry.name.endswith(".sources"):
            field = "Architectures-Remove:"
            if entry.removed_line is None:
                # Before the Types field, since that can go on in the next lines.
                lines.insert(entry.line, f"{field} arm64" + "\r" * lines[entry.line].endswith("\r"))
            else:
                old = lines[entry.removed_line]
                value = old[len(field):]
                space = " " if value and not value[0].isspace() else ""
                lines[entry.removed_line] = f"{old[:len(field)]} arm64{space}{value}"
        else:
            line = lines[entry.line]
            match = LINE.match(line)
            if match["options"] is None:
                line = re.sub(r"^(\s*deb)(\s+)", r"\1 [arch-=arm64]\2", line, count=1)
            else:
                # A second arch-= would replace the first one, so join them.
                old = list(re.finditer(r"(?<!\S)arch-=\S*", match["options"]))
                at = match.start("options") + old[-1].end() if old else match.end("options")
                more = ",arm64" if old else " arch-=arm64"
                line = line[:at] + more + line[at:]
            lines[entry.line] = line
        changes[entry.name] = "\n".join(lines)
    return changes, {uri for entry in limit for uri in entry.uris}


def apt_options(temp):
    """Options that keep apt away from the files of this PC."""
    result = []
    for option in (f"Dir::Etc::sourcelist={temp}/sources.list", f"Dir::Etc::sourceparts={temp}/sources.list.d",
                   f"Dir::State::lists={temp}/lists", f"Dir::Cache={temp}",
                   *(f"APT::Architectures::={arch}" for arch in ("amd64", "i386", "arm64"))):
        result += ["-o", option]
    return result


def copy_to(temp, files):
    (temp / "sources.list.d").mkdir()
    (temp / "lists/partial").mkdir(parents=True)
    for name, text in {"sources.list": "", **files}.items():
        (temp / name).write_bytes(text.encode("utf-8", "surrogateescape"))


def ask_apt(files, when):
    """Every index file that apt would fetch for amd64, i386 and arm64, and for the sources."""
    with tempfile.TemporaryDirectory() as temp:
        copy_to(Path(temp), files)
        # --print-uris reads the sources and downloads nothing.
        done = subprocess.run(["apt-get", "update", "--print-uris", *apt_options(temp)],
                              capture_output=True, text=True, env={**os.environ, "LC_ALL": "C.UTF-8"})
    if done.returncode:
        raise Conflict(f"apt does not accept the {when}:\n" + done.stderr.replace(temp, "/etc/apt").strip())
    return set(re.findall(r"^'([^']*)'", done.stdout, re.M))


def verify(files, changes, limited):
    """apt itself must see the intended difference and no other."""
    before, after = ask_apt(files, "present sources"), ask_apt({**files, **changes}, "result")
    archive = tuple(uri.rstrip("/") + "/dists/" for uri in limited)
    lost = {uri for uri in before if archive and uri.startswith(archive) and "/binary-arm64/" in uri}
    gained = {uri for uri in after if uri.startswith(f"http://{PORTS}/ubuntu-ports/")} if ADDED in changes else set()
    wrong = (before - lost) ^ (after - gained)
    if wrong:
        raise Conflict("apt would read these differently than intended: " + " ".join(sorted(wrong)[:3]))
    for suite, part in sorted(NEEDED):
        if not any(f"/dists/{suite}/{part}/binary-arm64/" in uri for uri in after):
            raise Conflict(f"apt would find no arm64 packages in {suite} {part}")


def write(path, data):
    """Replace a file in one step and keep its mode. A link stays a link."""
    path = Path(os.path.realpath(path))
    mode = path.stat().st_mode & 0o7777 if path.exists() else 0o644
    handle, temp = tempfile.mkstemp(dir=path.parent, prefix=".peel-3ds-", suffix=".save")
    try:
        with os.fdopen(handle, "wb") as file:
            file.write(data)
        os.chmod(temp, mode)
        os.replace(temp, path)
    except BaseException:
        os.unlink(temp)
        raise


def apply(apt, files, changes):
    done = []
    try:
        for name, text in changes.items():
            write(apt / name, text.encode("utf-8", "surrogateescape"))
            done.append(name)
    except OSError:
        for name in done:
            if name in files:
                write(apt / name, files[name].encode("utf-8", "surrogateescape"))
            else:
                (apt / name).unlink()
        raise


def run(mode, root=Path("/"), foreign=()):
    apt = root / "etc/apt"
    files = read(apt)
    changes, limited = make_plan(files, root, foreign)
    verify(files, changes, limited)
    for name, text in changes.items():
        old = files.get(name, "").splitlines()
        print(f"/etc/apt/{name}:" if name in files else f"/etc/apt/{name} (new):")
        new = text.splitlines()
        print("".join([*(f"  - {line}\n" for line in old if line not in new),
                       *(f"  + {line}\n" for line in new if line not in old)]), end="")
    if not changes:
        print("The apt sources need no change for arm64")
    if mode == "apply":
        apply(apt, files, changes)
    return changes


def main(args):
    if args not in (["plan"], ["apply"]):
        raise SystemExit(__doc__)
    foreign = subprocess.run(["dpkg", "--print-foreign-architectures"], capture_output=True, text=True, check=True)
    try:
        run(args[0], foreign=foreign.stdout.split())
    except Conflict as error:
        raise SystemExit(f"Nothing was changed. {error}") from None


if __name__ == "__main__":
    main(sys.argv[1:])
