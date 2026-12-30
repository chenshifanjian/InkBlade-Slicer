"""Replay the Snapmaker fix against two vendor directories, never user configs."""
from pathlib import Path
import json
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from stage_snapmaker_ids import stage


def tree(root):
    return {p.relative_to(root): p.read_bytes() for p in root.rglob('*') if p.is_file()}


def check(before, deployed):
    original = tree(before)
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / 'first'
        again = Path(tmp) / 'second'
        count = stage(before, out)
        result = tree(out)
        assert result == tree(deployed) and tree(before) == original
        assert result.keys() == original.keys()
        changes = [k for k in result if original[k] != result[k]]
        assert len(changes) == count > 0
        for key in changes:
            assert key.parts[0] == 'filament'
            row = json.loads(result[key])
            assert row.pop('filament_id') and row == json.loads(original[key])
        assert stage(out, again) == 0 and tree(again) == result
        try:
            stage(before, out)
        except FileExistsError:
            pass
        else:
            raise AssertionError('existing destination accepted')
        print(f'{count} additions, {len(result)} files byte-identical; input unchanged, repeat clean, overwrite refused')


if __name__ == '__main__':
    check(*map(Path, sys.argv[1:]))
