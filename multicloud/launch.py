# SPDX-License-Identifier: AGPL-3.0-only
"""Start the private Linux runtime without vendor probes or other slicers."""
import os
from pathlib import Path

# The data directory is named after SLIC3R_APP_KEY; the old OrcaSlicer-MultiCloud name is
# migrated in place on first start so printer/machine presets and settings survive the rename.
DATA_DIR = '.config/InkBladeSlicer-MultiCloud'
OLD_DATA_DIR = '.config/OrcaSlicer-MultiCloud'
CONF = 'InkBladeSlicer.conf'
OLD_CONF = 'OrcaSlicer.conf'


def migrate_data(data: Path):
    old = Path.home()/OLD_DATA_DIR
    if old.exists() and not (data/CONF).exists():
        if not data.exists():
            old.rename(data)
        elif not any(data.iterdir()):
            data.rmdir()
            old.rename(data)
        else:
            # a half-created new dir: move the old entries over without overwriting anything new
            for p in old.iterdir():
                dst = data/p.name
                if not dst.exists():
                    p.rename(dst)
    for suffix in ('', '.lock'):
        src, dst = data/(OLD_CONF + suffix), data/(CONF + suffix)
        if src.exists() and not dst.exists():
            src.rename(dst)


def main():
    runtime = Path(__file__).resolve().parents[1]
    binary = runtime/'bin/inkblade-slicer'
    if not binary.is_file():
        raise SystemExit('Install into a private runtime first')
    data = Path.home()/DATA_DIR
    data.mkdir(mode=0o700, exist_ok=True)
    migrate_data(data)
    if not (data/CONF).exists():
        os.environ['LANGUAGE'] = 'zh_CN:zh'
        os.environ['LANG'] = 'zh_CN.UTF-8'
        os.environ['LC_MESSAGES'] = 'zh_CN.UTF-8'
    os.environ.setdefault('GDK_SCALE','2')
    # NOTE: MALLOC_ARENA_MAX=2 was tried here and did not help: the ~1.7 GiB peak at 30 s and
    # the later drop to ~0.57 GiB were unchanged (if anything the cap delayed the drop), so the
    # default arena behaviour is kept.
    os.chdir(runtime)
    os.execv(binary,[str(binary),'--datadir',str(data)])


if __name__ == '__main__':
    main()
