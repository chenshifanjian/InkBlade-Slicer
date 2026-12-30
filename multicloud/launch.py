# SPDX-License-Identifier: AGPL-3.0-only
"""Start the private Linux runtime without vendor probes or other slicers."""
import os
from pathlib import Path


def main():
    runtime = Path(__file__).resolve().parents[1]
    binary = runtime/'bin/inkblade-slicer'
    if not binary.is_file():
        raise SystemExit('Install into a private runtime first')
    data = Path.home()/'.config/OrcaSlicer-MultiCloud'
    data.mkdir(mode=0o700, exist_ok=True)
    if not (data/'OrcaSlicer.conf').exists():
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
