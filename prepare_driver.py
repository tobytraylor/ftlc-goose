import pathlib,json,subprocess,sys
root=pathlib.Path(__file__).resolve().parent
work=root/'frontend'; work.mkdir(exist_ok=True)
sources=root/'upstream/goose-2026.6/stdlib'
parts=['#pragma once\n#include <cstddef>\nstruct EmbeddedFile {const char* name;const char* data;std::size_t size;};\n']
rows=[]
for i,p in enumerate(sorted(sources.glob('*.goose'))):
    data=p.read_text(); delimiter=f'GOOSE{i}'
    assert ')'+delimiter+'"' not in data
    parts.append(f'static constexpr char stdlib_{i}[]=R"{delimiter}({data}){delimiter}";\n')
    rows.append('{'+json.dumps(p.name)+f',stdlib_{i},sizeof(stdlib_{i})-1'+'}')
parts.append('static constexpr EmbeddedFile embedded_stdlib[]={'+','.join(rows)+'};\n')
(work/'stdlib_data.h').write_text(''.join(parts))
(work/'driver.cpp').write_bytes((root / 'driver.cpp').read_bytes())
for name in ['compiler_api','driver']:
    cmd=['g++','-std=c++20','-O0','-g0','-I'+str(work),'-I'+str(root),'-c',str(root/(name+'.cpp')),'-o',str(work/(name+'.o'))]
    with (work/(name+'-build.log')).open('w') as f:p=subprocess.run(cmd,stdout=f,stderr=subprocess.STDOUT)
    if p.returncode:print((work/(name+'-build.log')).read_text());sys.exit(p.returncode)
print('shared compiler API and standalone driver ready; embedded',len(rows),'builtin modules')
