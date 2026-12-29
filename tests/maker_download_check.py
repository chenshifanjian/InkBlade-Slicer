from pathlib import Path
import tempfile, subprocess, sys, zipfile
root = Path(__file__).resolve().parents[1]
build = Path(sys.argv[1])
with tempfile.TemporaryDirectory() as d:
    path = Path(d)
    exe = path / 'check'
    header = root / 'src/slic3r/Cloud/Providers/Bambu/UI/MakerDownload.hpp'
    assert header.exists(), 'missing 3MF validation'
    subprocess.run(['c++','-std=c++17','-I'+str(build/'deps_src/miniz'),'-I'+str(header.parent),'-x','c++','-','-x','none',str(build/'build/deps_src/miniz/Release/libminiz_static.a'),'-o',str(exe)],input=b'#include "MakerDownload.hpp"\nint main(int n,char** v){return maker_file_ok(v[1])?0:1;}',check=True)
    subprocess.run([exe,root/'resources/handy_models/OrcaBadge.3mf'],check=True)
    f = path/'part.3mf'
    def check(ok): assert subprocess.run([exe,f]).returncode == (0 if ok else 1)
    f.write_bytes(b'<html>login</html>'); check(False)
    with zipfile.ZipFile(f,'w') as z: z.writestr('other.txt','test')
    check(False)
    with zipfile.ZipFile(f,'w') as z:
        for name in ['[Content_Types].xml','_rels/.rels','3D/3dmodel.model']: z.writestr(name,'<xml/>')
    check(True)
    data=f.read_bytes(); f.write_bytes(data.replace(b'<xml/>',b'broken')); check(False)
    f.write_bytes(data[:-32]); check(False)
    print('PASS: archive layout, HTML, non-model ZIP, CRC and truncation')
