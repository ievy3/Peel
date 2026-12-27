# SPDX-License-Identifier: GPL-3.0-or-later
"""Package only the local Duo Lite hardware check, never the release updater or game data."""
import hashlib
from pathlib import Path
import sys
import zipfile

here = Path(__file__).resolve().parent
root = here.parents[1]
td = root / "test-device"
out = Path(sys.argv[1])
app = "store/apps/peel-duolite-check/"
tile = "Peel Duo Lite Check"
files = {
    "store/tiles/" + tile + ".sh": here / (tile + ".sh"),
    **{f"store/tiles/media/{kind}/{tile}.png": td / "tile.png" for kind in ("label", "box")},
    **{app + n: Path(n) for n in ("check", "logo.png", "icon.png", "NotoSansKR-600.ttf")},
    app + "licenses/Peel.txt": root / "LICENSE",
    app + "licenses/BananaLinux.txt": root / "vendor/PeeledOS-LICENSE.txt",
    app + "licenses/BananaOS-Duo-Lite.txt": Path(sys.argv[2]),
    app + "licenses/NotoSansKR-OFL.txt": root / "vendor/NotoSansKR-OFL.txt",
}
with zipfile.ZipFile(out, "x", compression=zipfile.ZIP_DEFLATED) as z:
    for path, src in sorted(files.items()):
        b = src.read_bytes()
        if path.endswith(".sh"):
            b = b.replace(b"\r\n", b"\n")
        if path == app + "check" and (b[:5] != b"\x7fELF\x02" or b[18:20] != b"\xb7\x00"):
            raise ValueError("Expected AArch64 ELF64")
        entry = zipfile.ZipInfo(path, (2026, 12, 24, 0, 0, 0))
        entry.external_attr = (0o100755 if path.endswith((".sh", "/check")) else 0o100644) << 16
        z.writestr(entry, b, compress_type=zipfile.ZIP_DEFLATED)
with zipfile.ZipFile(out) as z:
    assert z.testzip() is None and set(z.namelist()) == set(files)
print(hashlib.sha256(out.read_bytes()).hexdigest(), out.name)
