# SPDX-License-Identifier: AGPL-3.0-only
"""Start the private Linux runtime without vendor probes or other slicers."""
import os
from pathlib import Path


def main():
    runtime = Path(__file__).resolve().parents[1]
    binary = runtime/'bin/orca-slicer'
    if not binary.is_file():
        raise SystemExit('Install into a private runtime first')
    data = Path.home()/'.config/OrcaSlicer-MultiCloud'
    data.mkdir(mode=0o700, exist_ok=True)
    if not (data/'OrcaSlicer.conf').exists():
        os.environ['LANGUAGE'] = 'zh_CN:zh'
        os.environ['LANG'] = 'zh_CN.UTF-8'
        os.environ['LC_MESSAGES'] = 'zh_CN.UTF-8'
    os.environ.setdefault('GDK_SCALE','2')
    # The slicer runs TBB worker threads that each get a glibc malloc arena; the default
    # per-core arenas keep tens to hundreds of MiB mapped after startup (measured peak
    # ~1.7 GiB settling to ~0.57 GiB). Two arenas are plenty for this thread profile.
    os.environ.setdefault('MALLOC_ARENA_MAX', '2')
    os.chdir(runtime)
    os.execv(binary,[str(binary),'--datadir',str(data)])


if __name__ == '__main__':
    main()
