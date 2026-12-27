#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Bind the launchers to their build target. Never source a writable SD card profile."""
import argparse
import json
from pathlib import Path
import re
import shlex


def configure(header, app, check=False):
    # Only single literal strings and integers belong in the shared runtime profile.
    values = dict(re.findall(r'^#define PEEL_(\w+) (.+)$', header.read_text(), re.M))

    def value(key):
        return json.loads(values[key])

    root, legacy = value('DATA_ROOT'), value('LEGACY_ROOT')
    paths = dict(state=root, legacy=legacy)
    launcher = dict(paths, system_gpu=value('SYSTEM_GPU'), max_scale=value('MAX_SCALE'),
                    trim_board=value('TRIM_BOARD'), gpu_key=value('GPU_KEY'))
    blocks = {
        'play.sh': paths,
        'run-peel': launcher,
        'manage.py': dict(ROOT=f'Path({root!r})', LEGACY=f'Path({legacy + "/save"!r})',
                          USE_MII_SD2=str(bool(value('MII_SD2'))), BOARD_PATTERN=repr(value('REPORT_BOARD'))),
    }
    for name, assignments in blocks.items():
        path = app / name
        text = path.read_text()
        start, end = '# Begin platform defaults\n', '# End platform defaults\n'
        if text.count(start) != 1 or text.count(end) != 1:
            raise ValueError(f'Expected one platform block in {path}')
        before, rest = text.split(start)
        old, after = rest.split(end)
        block = ''.join(f'{key} = {val}\n' if name.endswith('.py') else
                        f'{key}={shlex.quote(str(val))}\n' for key, val in assignments.items())
        if check:
            if old != block:
                raise ValueError(f'{path} is out of sync with {header}')
        else:
            path.write_text(before + start + block + end + after, newline="\n")


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='verify the checked-in default scripts')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    configure(root / 'platforms/rgds/platform.h', root / 'src/runtime', check=args.check)
