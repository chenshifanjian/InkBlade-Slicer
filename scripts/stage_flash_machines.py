"""Offline machine-only overlay for Flash Studio Desktop 1.7.26."""
import json, shutil, sys
from pathlib import Path

FIELDS = set('retraction_length retraction_speed deretraction_speed retract_before_wipe retract_restart_extra retract_length_toolchange retract_restart_extra_toolchange retraction_minimum_travel z_hop wipe_distance machine_load_filament_time machine_unload_filament_time min_layer_height max_layer_height'.split())


def machines(root):
    records, paths, out = {}, {}, {}
    for row in json.loads((root/'Flashforge.json').read_bytes())['machine_list']:
        path = Path(row['sub_path'])
        if path.parent != Path('machine'):
            raise ValueError(path)
        data = json.loads((root/'Flashforge'/path).read_bytes())
        name = data['name']
        if name != row['name'] or name in records:
            raise ValueError(name)
        records[name], paths[name] = data, path
    for name, data in records.items():
        if data.get('instantiation') != 'true':
            continue
        seen = set()
        chain = []
        while name:
            if name in seen:
                raise ValueError(name)
            seen.add(name)
            chain.append(records[name])
            name = records[name].get('inherits')
        values = {}
        for part in reversed(chain):
            values.update(part)
        key = values['printer_model'], values['printer_variant']
        if key in out:
            raise ValueError(key)
        out[key] = paths[data['name']], data, values
    return out


def stage(base, source, output):
    dst, src = machines(base), machines(source)
    if not src.keys() <= dst.keys() or len(src)!=42 or len(dst)!=47:
        raise ValueError('Unexpected model coverage')
    output.mkdir()
    shutil.copytree(base/'Flashforge', output/'Flashforge')
    shutil.copy2(base/'Flashforge.json', output/'Flashforge.json')
    changed = {}
    for key, (path, raw, original) in dst.items():
        if key not in src:
            continue
        incoming = src[key][2]
        updates = {}
        for field in sorted(FIELDS & incoming.keys()):
            val = incoming[field]
            if field in original and original[field] == val:
                continue
            seq = val if isinstance(val,list) else [val]
            if isinstance(val,list) and (original.get('nozzle_diameter')!=incoming.get('nozzle_diameter') or len(seq)!=len(original['nozzle_diameter'])):
                continue
            if not all(-10 <= float(str(n).rstrip('%')) <= 500 for n in seq):
                raise ValueError((key,field,val))
            updates[field] = val
        if updates:
            changed[key] = updates
            (output/'Flashforge'/path).write_text(json.dumps(raw|updates,indent=4,ensure_ascii=False)+'\n')
    actual = machines(output)
    for key, (_, _, original) in dst.items():
        if actual[key][2] != original | changed.get(key,{}):
            raise ValueError(('Unexpected inherited change',key))
    print(len(changed), 'variants',len({k[0] for k in changed}), 'models', sum(map(len,changed.values())), 'fields')
    print(sorted(set().union(*changed.values())))


if __name__ == '__main__':
    stage(*map(Path,sys.argv[1:]))
