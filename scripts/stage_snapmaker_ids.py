"""Stage Snapmaker vendor files offline. Never edit the source or user selections."""
import argparse
import json
from pathlib import Path
import shutil
import tempfile

import orca_profile_tool as ids

LIBRARY = Path(__file__).resolve().parents[1] / 'resources/profiles/OrcaFilamentLibrary/filament'


def load(folder):
    rows, files = {}, {}
    for path in folder.rglob('*.json'):
        row = json.loads(path.read_bytes())
        name = row.get('name')
        if not name:
            continue  # unnamed template
        if name in rows:
            raise ValueError(f'Duplicate preset: {name}')
        rows[name], files[name] = row, path
    if not rows:
        raise ValueError(f'No named presets: {folder}')
    return rows, files


def plan(folder):
    rows, files = load(folder / 'filament')
    library, _ = load(LIBRARY)
    changes = {}
    for name, row in rows.items():
        if row.get('instantiation') != 'true':
            continue
        effective, status, _ = ids.resolve_filament_id(name, rows, library)
        if effective:
            continue
        if status != 'missing' or 'filament_id' in row:
            raise ValueError(f'Check inheritance or empty ID: {name} ({status})')
        triple = ids.resolve_triple(name, rows, library)
        if not all(triple):
            raise ValueError(f'Incomplete product identity: {name}')
        changes[files[name].relative_to(folder)] = dict(row, filament_id=ids.generate_filament_id(*triple))
    return changes


def stage(source, output):
    source = source.resolve(strict=True)
    if output.exists() or output.is_symlink():
        raise FileExistsError(output)
    output = output.resolve()
    if source in output.parents or any(p.is_symlink() for p in source.rglob('*')):
        raise ValueError('Use independent directories without links')
    changes = plan(source)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        copy = Path(tmp) / 'Snapmaker'
        shutil.copytree(source, copy)
        for relative, row in changes.items():
            (copy / relative).write_text(json.dumps(row, ensure_ascii=False, indent=4), encoding='utf-8')
        if plan(copy):
            raise ValueError('Staged IDs did not resolve')
        copy.rename(output)
    return len(changes)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--output', type=Path, help='new vendor directory; omit to preview')
    args = parser.parse_args()
    print('Missing IDs:', stage(args.source, args.output) if args.output else len(plan(args.source)))
