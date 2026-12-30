import json, sys
from pathlib import Path

base, staged = map(Path,sys.argv[1:])
def read(path): return json.loads(path.read_bytes())
manifest = read(base/'Flashforge.json')
assert manifest == read(staged/'Flashforge.json')
for items in manifest.values():
    if isinstance(items,list):
        for entry in items:
            path = Path('Flashforge')/entry['sub_path']
            orig, new = read(base/path), read(staged/path)
            if entry['name']=='Flashforge AD5X 0.4 nozzle':
                assert new['retraction_length']==['0.8'] and new['retraction_speed']==['30']
            if entry['name'].startswith('Flashforge Creator 5 ') and 'nozzle' in entry['name']:
                assert new['z_hop']==['0.6']*4
            if orig.get('instantiation')!='true' or 'printer_model' not in orig or any(s in entry['name'] for s in ('Artemis','Adventurer 4 Series')):
                assert orig==new, path
            for k in orig.keys()|new.keys():
                if 'gcode' in k or k.startswith(('default_', 'printer_', 'nozzle_', 'machine_max','printable_')):
                    assert orig.get(k)==new.get(k), (path,k)
print('Catalog, defaults, mapping, scripts, limits and AD5X/Creator tuning passed')
