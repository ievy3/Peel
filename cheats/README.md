# Peel cheat database

The built-in cheat list of Peel. It starts from a pristine copy of the Sharkive 3DS cheats and adds
Peel's own corrections, additions, exclusions and metadata. One stdlib-only tool,
`tools/cheatdb.py`, imports, reconciles, validates and builds the single-file device DB that ships
in the app as `runtime/cheats.db`.

Data: GPL-3.0 (derived from Sharkive). Tools: SPDX GPL-3.0-or-later.

Public text in this folder (notes, `*why`, CHANGELOG, commit messages) uses Title IDs, cheat IDs and
issue numbers only, never game names. The cheat names themselves stay as written upstream.

Peel rewrites the `*peel-db` part of cheat files: on the device the enabled built-in cheats are
written into `<save>/Azahar/cheats/<TID>.txt` as one block between `*peel-db begin` and
`*peel-db end`. Everything outside that block is the user's own text and is never reordered.

## Layout

```text
cheats/
├── upstream/            pristine Sharkive copy (3ds/, LICENSE, README.md, CONTRIBUTORS.txt,
│                        SOURCE.json, SHA256SUMS); written only by import-upstream
├── overrides/<TID>.txt  Peel corrections of upstream cheats, keyed by cheat ID
├── additions/<TID>.txt  new cheats contributed to Peel
├── disabled/disabled.tsv  cheats and titles kept out of the device DB, with reason
├── metadata/
│   ├── db.json          schema, DB version, upstream pin, DB hashes
│   ├── registry.tsv     every cheat ID ever minted (tool-managed)
│   ├── status.tsv       verification state (hand-edited; no row = Unverified)
│   ├── attributes.tsv   per-cheat corrections: ver, cat, keys; per-title tmdmap
│   ├── categories.tsv   keyword rules for automatic categories
│   └── CHANGELOG.md     dated DB changes (IDs and counts only)
├── tools/               cheatdb.py, test_cheatdb.py, fixtures/ (invented names only)
├── LICENSE              GPLv3 text, byte copy of upstream/LICENSE
├── CREDITS.md
└── README.md
```

`build/` is scratch output and is ignored by git. Nothing here refers to the rest of the repository:
`check` and `release` take the shipped DB and licence paths as required arguments. The shipped DB
lives in the app sources at `test-device/vendor/cheats.db`.

All hand-edited files are UTF-8 without BOM, LF line ends, no trailing whitespace. TSV files have one
header line starting with `#`, fields separated by single TABs, rows sorted as stated, and free-text
`note` fields of at most 200 characters.

## Cheat IDs

A cheat ID is 8 lowercase hex characters, unique across the whole DB. It is derived once, when it is
minted, and only looked up afterwards:

```text
sha256("peel-cheat-id/1\0" + TID + "\0" + norm_name + "\0" + norm_body + "\0" + salt)[:8]
```

`salt` counts up from 0 until the ID is not in the registry (active or retired). `norm_name` is the
name in Unicode NFC with whitespace runs collapsed and stripped; `norm_body` is the code lines,
stripped and uppercased, joined with `\n`. Minting runs over TIDs in ascending order, then file order.

On an upstream refresh, `reconcile` matches each title's new entries to its active registry rows in
passes: exact (name and code equal), rename (same code, unique on both sides), code fix (same name,
unique on both sides, and a similar body: same line count and opcode sequence, or at least half of the
old lines unchanged). Anything else gets a new ID; unmatched IDs are retired and never reused. A code
fix resets the cheat's status to Unverified. Exact duplicates within one title keep only the first.

## Titles

The DB is keyed by the base program ID the core uses. `00040000` files keep their TID. `0004000E`
(update) files are folded into `00040000<low 8>`: entries equal to a base entry are dropped, the rest
get flag `u`. `00040002` demos keep their TID. `00040010` system titles are disabled as a whole.

## File formats

### Overrides and additions

Gateway-compatible text, one block per cheat. Lines starting with `#` are maintainer comments.

```text
[Display name]
*id 3f9a01c2
*date 2026-12-19
*why Fix truncated B line (issue #51)
*base 77ab01c34e9d2f10/1c0e5f9a22b1d0e4
B05C5D00 00000000
2000003D 00000001
D2000000 00000000
```

| key | overrides | additions | meaning |
|---|---|---|---|
| `*id` | required | required (written by `mint`) | the stable cheat ID |
| `*date` | required | required | ISO date of the change (GPLv3 §5(a) dated notice) |
| `*why` | required | optional | one ASCII line: reason or source, with the issue number |
| `*by` | — | required | GitHub handle of the submitter, or `peel` |
| `*license` | — | required, `GPL-3.0` | the submitter may share the code under GPLv3 |
| `*keep-code` | optional | — | name-only override: the upstream code is kept, the block has no code |
| `*ver` | optional | optional | game version `M.m` or `any` |
| `*base` | required | — | `<body_sha16>/<name_sha16>` of the upstream entry it was written against |

Code lines are `XXXXXXXX XXXXXXXX`, uppercase. An override replaces the name and/or code of the
upstream cheat with the same `*id` in that TID.

### `disabled/disabled.tsv`

```text
#tid	id	base	reason	date	note
```

Sorted by `tid`, then `id`. `id` is `*` (with `base` `-`) to exclude a whole title. `reason` is one of
`bad-line`, `unsupported-op`, `loop-budget`, `patch-overflow`, `noop-write`, `unsafe`, `duplicate`,
`system-title`, `incompatible`, `other`. Disabled cheats keep their ID and are listed in the CHANGELOG.

### `metadata/registry.tsv` (tool-managed)

```text
#id	tid	origin	src	state	name_sha	body_sha	first_db	last_db
```

Sorted by `tid`, then `id`. `origin` is `u` (upstream) or `a` (addition); `src` is the upstream file the
cheat came from; `state` is `active` or `retired`; the shas are the first 16 hex of sha256 of the
normalised name and body; `first_db`/`last_db` are DB versions, `pending` until `release`, and
`last_db` is `-` while active.

### `metadata/status.tsv`

```text
#id	status	date	ref	note
```

`status` is `Unverified`, `Verified`, `Reported` or `Incompatible`; `ref` is an issue (`#61`) or `-`.
`Verified` needs a `ref`. `Incompatible` cheats are left out of the device DB.

### `metadata/attributes.tsv`

```text
#id	key	value
```

`ver` (`M.m` or `any`), `cat` (a category code), `keys` (`0`/`1`, the key-combo flag), and the
title-level `tmdmap` whose first column is a TID and whose value is `<tmd>=<M.m>` (may repeat).
Sorted by `id`, `key`, `value`. Attributes win over `*ver` and over derived values.

### `metadata/categories.tsv`

`order`, `category`, Python regex applied to the casefolded name. The first match wins; no match is
`other`. Codes: `money`, `health`, `items`, `stats`, `unlock`, `time`, `move`, `other` (`keys` is a
filter over flag `b`). Only generic words belong here.

### `metadata/db.json`

`schema`, `db_version` (`YYYYMMDD.N`), `upstream_commit`, `device_db_sha256`, `content_sha256`.
Only `release` changes it.

## Derived values

* Version: one token `v1.1`, `Ver.1.0`, `version 2.0` or `v1.0.0` in the name gives `M.m`;
  none, several, or a minor like `01` gives `any`.
* Flag `b` (needs a key combo): a `DD` line, a name starting with a parenthesised button combo such as
  `(L+R)`, or attribute `keys`.
* Flag `d`: the same name with different code in one title.

## Validation

`cheatdb.py validate` checks the effective set (upstream after folding, overrides applied, additions
added, disabled and Incompatible removed). ERRORs fail `build`, `check` and `release` unless the
cheat is disabled; WARNs are reported. A title disabled with `*` also waives the file-level F2, S1,
S2, S3 and R1 errors of its upstream files (shown as INFO), because `upstream/` stays pristine.

| rule | level | meaning |
|---|---|---|
| F1 | ERROR | file name is not `[0-9A-F]{16}.txt` |
| F2 | ERROR | BOM, NUL, invalid UTF-8 or a control character |
| F3 / F4 | WARN / ERROR | CRLF, trailing whitespace or missing final newline (upstream / own files) |
| S1 | ERROR | code before the first header |
| S2 | ERROR / WARN | header without code (except `*keep-code` overrides); in upstream files a WARN, the header is dropped as the core drops it |
| S3 | ERROR | unknown line or directive |
| S4 | ERROR | missing or duplicate directive, unknown or foreign override `*id` |
| N1-N3 | ERROR | empty name; `[`, `]`, TAB or control character; over 255 bytes |
| N4 / N5 | WARN | over 120 characters; same name with different code |
| C1 | ERROR | bad code line (lowercase: WARN upstream, ERROR in own files) |
| C2 | ERROR | opcode `F*`, `DE`, `DF` (outside E payloads) |
| C3 | ERROR | E patch longer than the lines after it, or over 1024 bytes |
| C4 | ERROR | a C loop inside a C loop before D1/D2 |
| C5 | ERROR | the execution simulation reaches the core line budget, or costs over 0x10000 lines |
| C6 | WARN | loop count over 0x400, or a loop with no D1/D2 |
| C7 | ERROR | only `00000000 00000000`, or only D0/D1/D2 |
| C8 | ERROR | more than 1024 code lines |
| D1 / D2 / D3 | WARN / WARN / INFO | exact duplicate dropped; same code under several names; identical blocks |
| L1 | ERROR | over 4096 cheats in a title, a block over 256 KiB, a compressed block over 64 KiB or over 3276 titles (the device reader's limits) |
| R1 | ERROR | upstream and registry out of step (run `reconcile`) |
| M1-M3 | ERROR | unknown ID in metadata; bad enum/date/version/order; `Verified` without `ref` |
| M4 | ERROR | `upstream/SHA256SUMS` does not match |
| M5 | ERROR | `LICENSE`, `upstream/LICENSE` and the shipped licence differ |
| M6 | ERROR | the Sharkive "last modified" date in a `--notices` file (repeatable) differs from the DB version date |
| V1 / V2 | ERROR | stale `*base`/`base` (run `rebase`); reference to a retired ID |
| P1 | WARN | non-ASCII text in `note`, `*why` or CHANGELOG |

C5 copies the control flow of the core's `GatewayCheat::Execute`: skip mode while a condition is
false (only conditionals, E skipping, D0 and D2 act there), loops that run count+1 times, D1/D2
jump-back. Each cheat runs with all conditions true, all false, and once per conditional with only
that one false. The worst executed line count is the cheat's `cost`, stored in the device DB.

`validate --suggest-disabled` prints `disabled.tsv` rows for every upstream ERROR.

## Device DB (`runtime/cheats.db`)

Little-endian. Header (112 bytes): magic `PEELCHT1`, u16 schema = 1, u16 flags = 0, u32 title count,
u32 cheat count, 16-byte ASCII DB version (NUL-padded), 40-byte upstream commit, 32-byte
`content_sha256`, u32 index offset = 112. Then the index, sorted by TID, 20 bytes per title:
`u64 tid, u32 offset, u32 clen, u32 ulen`. Then the blocks, each zlib level 9; identical blocks
are stored once.

Uncompressed block (UTF-8, LF):

```text
#tmdmap <tmd>=<M.m>,...                              (optional, first line)
@<id>\t<S>\t<ver>\t<cat>\t<flags>\t<cost>\t<name>
XXXXXXXX XXXXXXXX
```

`S` is `U`, `V` or `R`; `ver` is `-` or `M.m`; `flags` is `-` or any of `b`, `u`, `d` in that order.
Cheats keep upstream order, then additions. `content_sha256` is sha256 over `tid (u64 LE) + block`
in index order, independent of the zlib build. The build uses no timestamps, paths or locale.

## Commands

```text
python3 cheats/tools/cheatdb.py import-upstream --from <Sharkive checkout> --commit <sha>
python3 cheats/tools/cheatdb.py reconcile
python3 cheats/tools/cheatdb.py mint                     # IDs for new additions
python3 cheats/tools/cheatdb.py override <id>            # start an override block
python3 cheats/tools/cheatdb.py rebase <id>              # re-confirm an override/disabled row
python3 cheats/tools/cheatdb.py validate [--suggest-disabled]
python3 cheats/tools/cheatdb.py build [--out <path>]     # to cheats/build/ for inspection
python3 cheats/tools/cheatdb.py stats
python3 cheats/tools/cheatdb.py check --device-db <db> --shipped-license <file> [--notices <file>]...
python3 cheats/tools/cheatdb.py release --date YYYY-MM-DD --device-db <db> --shipped-license <file> [--notices <file>]...
python3 cheats/tools/test_cheatdb.py
```

`--root <dir>` points the tool at another tree (the tests use `tools/fixtures/mini`).

### Refreshing upstream

1. `import-upstream` reads git objects, not the working tree, so `core.autocrlf` cannot change the
   bytes. It replaces `upstream/3ds/`, LICENSE and README.md, regenerates CONTRIBUTORS.txt,
   SOURCE.json and SHA256SUMS, keeps each replaced `3ds/` in `build/prev-upstream/<commit>/` for
   `reconcile` (so a repeated import loses no old code),
   and refuses a LICENSE that differs from `cheats/LICENSE`. `--no-git` copies a plain folder
   (refusing CRLF LICENSE/README) and keeps CONTRIBUTORS.txt.
2. `reconcile` mints, keeps or retires IDs and prints a report. A cheat retired since the last
   release that comes back keeps its ID. A same-name row whose old code is not available is reported
   as `WARN ... old code unavailable` before a new ID is minted.
3. `validate`; add reviewed `--suggest-disabled` rows; `rebase` or remove stale rows (V1/V2).
4. `release --date ... --device-db test-device/vendor/cheats.db --shipped-license
   test-device/vendor/Sharkive-GPL-3.0.txt --notices test-device/vendor/THIRD-PARTY-NOTICES.txt
   --notices THIRD_PARTY.md` is the only command that writes the shipped DB. It bumps `db_version`,
   replaces `pending`, appends the CHANGELOG, refreshes the Peel contributors in CREDITS.md, builds
   the DB, records its hashes in db.json and updates the notice date in both notice files. Then set
   `CHEAT_DB_SHA256` in `test-device/package.py` to db.json's `device_db_sha256`.
5. Commit as "cheats: refresh upstream to Sharkive <short sha>". Never copy upstream commit
   messages.

`check` fails while registry.tsv has `pending` and the shipped DB still has the current version, so
a refresh cannot ship without a release. A shipped DB whose bytes differ but whose content hash
matches (another zlib build) passes with "zlib differs (ok)".

## Maintainer flow for reports

Reports arrive through the issue forms in `.github/ISSUE_TEMPLATE/` (`cheat-new.yml`, `cheat-broken.yml`,
`cheat-crash.yml`, `cheat-works.yml`, label `cheats`). They ask for the Title ID, cheat ID, DB version,
Update value, Peel version and device, never for game names.

* A confirmed report becomes a `status.tsv` row with `ref` = the issue.
* A new cheat becomes an `additions/` block with `*by`, `*license GPL-3.0` (only if the issue's
  licence box is ticked) and the issue number in `*why`; then run `mint`.
* A broken cheat becomes `Reported`, then an override, `Incompatible` or a `disabled.tsv` row.
* `*why`, `note` and CHANGELOG text use IDs and issue numbers only, never text copied from a report.
* A confirmed pair of update TMD version and game version becomes an `attributes.tsv` `tmdmap` row.

## Modifications

Relative to Sharkive, Peel:

* normalises names (NFC, whitespace) and code (uppercase), drops exact duplicates and folds update
  titles into their base title;
* leaves out cheats that the core cannot run safely or at all, listed with reasons and dates in
  `disabled/disabled.tsv` and by ID in `metadata/CHANGELOG.md`;
* applies the corrections in `overrides/` and adds the cheats in `additions/`, each with a `*date`;
* adds IDs, categories, versions and verification state.

The first import was on 2026-12-19. Together with `metadata/CHANGELOG.md`, the `*date` lines and
the `disabled.tsv` dates, this is the GPLv3 §5(a) notice of the changes.
