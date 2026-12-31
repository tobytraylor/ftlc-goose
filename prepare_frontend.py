import pathlib, subprocess, json, sys

root = pathlib.Path(__file__).resolve().parent
up = root / 'upstream/goose-2026.6'
work = root / 'frontend'
work.mkdir(exist_ok=True)
src = (up / 'src/main.cpp').read_text()
assert src.count('#include "jit.h"') == 1
assert src.count('int main(int argc, char **argv)') == 1
src = '// Research modification: renamed entry; JIT is unavailable in this native-only prototype.\n' + src.replace('#include "jit.h"', '#include "prototype_jit.h"').replace('int main(int argc, char **argv)', 'int goose_entry(int argc, char **argv)')

# Native embedding adapters: upstream checker/generator semantics stay intact.
hook = """namespace goose {
static SourceProvider embedded_source_provider;
static string *embedded_c_output = nullptr;
void ConfigureEmbedded(SourceProvider provider,string *output) {
    embedded_source_provider=std::move(provider); embedded_c_output=output;
}
}
"""
anchor='namespace goose {\n'
assert src.count(anchor) >= 1
src=src.replace(anchor,hook+anchor,1)
parse='ParseProgram(ast, filename, stdlibdirs, DirOf(exe));'
assert src.count(parse)==1
src=src.replace(parse,'ParseProgram(ast, filename, stdlibdirs, DirOf(exe), embedded_source_provider);')
write='if (!WriteFileMakingDirs(outfile, out))'
assert src.count(write)==1
src=src.replace(write,'if (embedded_c_output) embedded_c_output->swap(out);\n            else '+write)
stats='outfile.c_str(), (int)out.size());'
assert src.count(stats)==1
src=src.replace(stats,'outfile.c_str(), (int)(embedded_c_output ? embedded_c_output->size() : out.size()));')

(work / 'goose_frontend.cpp').write_text(src)
(work / 'prototype_jit.h').write_text('''#pragma once
namespace goose {
struct TCCState {};
inline string JitLibPath(const string&) { return ""; }
inline TCCState *CompileJit(const string&,const string&,const vector<pair<string,const void*>>&,bool) {
    throw CompileError{"in-process run is outside this native-output prototype"};
}
inline int RunJit(TCCState*,const string&,const vector<string>&) {
    throw CompileError{"in-process run is outside this native-output prototype"};
}
}
''')
(work / 'build_paths.h').write_text('#pragma once\n#define GOOSE_TCC_LIB_PATH ""\n#define GOOSE_STDLIB_PATH ""\n')
(work / 'goose_version.h').write_text('#define GOOSE_VERSION "v2026.6-goose-ftlc-research"\n')
blessed = (up / 'src/blessed.txt').read_text()
(work / 'builtin_packages.h').write_text('#pragma once\nnamespace goose {\ninline const char *blessed_table = R"GSBL('+blessed+')GSBL";\ninline const BuiltinPackage builtin_packages[] = {{nullptr,nullptr,nullptr,nullptr}};\n}\n')
(work / 'stack_init.cpp').write_text('''#include <sys/resource.h>
extern "C" void gs_raise_main_stack(void) {
    rlimit r{}; if(getrlimit(RLIMIT_STACK,&r)) return;
    const rlim_t wanted = 64ULL*1024*1024;
    if(r.rlim_cur < wanted) { r.rlim_cur = r.rlim_max == RLIM_INFINITY ? wanted : (r.rlim_max < wanted ? r.rlim_max : wanted); setrlimit(RLIMIT_STACK,&r); }
}
''')
inc = ['-I'+str(work), '-I'+str(up/'src'), '-I'+str(up/'third_party/subprocess')]
commands = [
    ['g++','-std=c++20','-O0','-g0','-w','-ffunction-sections','-fdata-sections',*inc,'-c',str(work/'goose_frontend.cpp'),'-o',str(work/'goose_frontend.o')],
    ['g++','-std=c++20','-O0','-g0','-w',*inc,'-c',str(up/'src/process.cpp'),'-o',str(work/'process.o')],
    ['g++','-std=c++20','-O0','-g0','-w',*inc,'-c',str(up/'src/progress.cpp'),'-o',str(work/'progress.o')],
    ['g++','-std=c++20','-O0','-g0','-w',*inc,'-c',str(up/'src/version.cpp'),'-o',str(work/'version.o')],
    ['g++','-std=c++20','-O0','-g0','-c',str(work/'stack_init.cpp'),'-o',str(work/'stack_init.o')],
    ['gcc','-std=gnu11','-O0','-w','-I'+str(up/'third_party/cute_spirv'),'-c',str(up/'src/shaderc.c'),'-o',str(work/'shaderc.o')],
]
(work/'commands.json').write_text(json.dumps(commands,indent=2)+'\n')
for i,c in enumerate(commands):
    print('compile',i+1,len(commands),c[-1],flush=True)
    with (work/f'build-{i+1}.log').open('w') as f:
        p=subprocess.run(c,stdout=f,stderr=subprocess.STDOUT)
    if p.returncode:
        print((work/f'build-{i+1}.log').read_text()[-6000:]);sys.exit(p.returncode)
print('frontend objects ready',flush=True)
