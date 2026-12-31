from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parent
PROJECT=ROOT.parent.parent
REPO=Path('/home/toby/dev/gandr')
entries={}
def add(path,name):
    assert path.is_file() and not path.is_symlink(),path
    data=path.read_bytes();data.decode('utf-8')
    assert not name.startswith('/') and '..' not in Path(name).parts
    entries[name]=data
add(REPO/'packages/server/application.goose','framework/packages/server/application.goose')
add(REPO/'packages/server/development/application_dev.goose','framework/packages/server/development/application_dev.goose')
add(REPO/'packages/server/transport.c','framework/packages/server/transport.c')
add(REPO/'build/config/ports.goose','framework/build/config/ports.goose')
add(REPO/'LICENSE','framework/LICENSE')
for name in (REPO/'packages/server/native-files.txt').read_text().splitlines():
    name=name.strip()
    if name and not name.startswith('#'):add(REPO/name,'framework/'+name)
for p in (REPO/'packages/runtime').rglob('*'):
    if p.is_file() and (p.suffix in ['.goose','.h','.c'] or p.name.startswith(('LICENSE','NOTICE'))):add(p,'framework/'+str(p.relative_to(REPO)))
for directory in ['native/libuv','native/compression']:
    base=ROOT/directory
    for p in base.rglob('*'):
        if p.is_file() and (p.suffix in ['.c','.h','.inc','.txt','.json'] or p.name.startswith(('LICENSE','BROTLI-LICENSE'))):add(p,str(p.relative_to(ROOT)))
add(PROJECT/'upstream/goose-2026.6/src/runtime/goose.h','sdk/goose.h')
digest=hashlib.sha256()
parts=['#pragma once\n#include <cstddef>\nstruct BundledSource {const char* path;const char* bytes;std::size_t size;};\n']
rows=[];manifest=[]
for i,(name,data) in enumerate(sorted(entries.items())):
    digest.update(name.encode()+b'\0'+data+b'\0')
    text=data.decode();delimiter='GB'+str(i);assert ')'+delimiter+'"' not in text
    parts.append(f'static constexpr char resource_{i}[]=R"{delimiter}({text}){delimiter}";\n')
    rows.append('{'+json.dumps(name)+f',resource_{i},sizeof(resource_{i})-1'+'}')
    manifest.append({'path':name,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest()})
bundle=digest.hexdigest();parts.append('static constexpr char bundle_id[]="'+bundle+'";\n')
parts.append('static constexpr BundledSource bundled_sources[]={'+','.join(rows)+'};\n')
(ROOT/'resource_data.h').write_text(''.join(parts))
(ROOT/'resource-manifest.json').write_text(json.dumps({'id':bundle,'files':manifest},indent=2)+'\n')
print('source bundle',bundle,len(rows),'files',sum(len(x) for x in entries.values()),'bytes')
