"""Incremental -O2 contributor bootstrap; baseline objects/binaries remain intact."""
from pathlib import Path
import argparse,datetime,fcntl,hashlib,json,os,shlex,shutil,signal,subprocess,tempfile,time

ROOT=Path(__file__).resolve().parent
OUT=ROOT/'optimized'
CXX=ROOT/'bootstrap-gcc14/root/usr/bin/x86_64-linux-gnu-g++-14'
CC=ROOT/'bootstrap-gcc14/root/usr/bin/x86_64-linux-gnu-gcc-14'

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

FORMAT=1
ENVIRONMENT=('CPATH','C_INCLUDE_PATH','CPLUS_INCLUDE_PATH','COMPILER_PATH',
             'GCC_EXEC_PREFIX','LIBRARY_PATH','CFLAGS','CXXFLAGS','LDFLAGS')

def snapshot(roots):
    result={}
    for raw in roots:
        path=Path(raw).absolute()
        if path.is_dir():
            result[str(path)+'/']='directory'
            for child in sorted(path.rglob('*')):
                result[str(child)+('/' if child.is_dir() else '')]='directory' if child.is_dir() else sha(child)
        else:result[str(path)]=sha(path)
    return result

def atomic_json(path,data):
    with tempfile.NamedTemporaryFile(mode='w',dir=path.parent,prefix='.'+path.name+'-',delete=False) as out:
        temporary=Path(out.name)
        try:
            json.dump(data,out,indent=2);out.write('\n');out.flush();os.fsync(out.fileno())
        except BaseException:temporary.unlink(missing_ok=True);raise
    try:temporary.replace(path)
    finally:temporary.unlink(missing_ok=True)

def dependencies(path,cwd):
    text=path.read_text().replace('\\\n',' ')
    target,separator,body=text.partition(':')
    if not separator:raise ValueError('invalid compiler dependency output')
    paths=sorted({str((cwd/part).resolve(strict=True)) for part in shlex.split(body.replace('$$','$'))})
    if not paths:raise ValueError('compiler reported no source/header dependencies')
    return paths

def execute(command,cwd,log):
    process=subprocess.Popen([str(x) for x in command],cwd=cwd,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
    try:return process.wait()
    finally:
        if process.poll() is None:
            os.killpg(process.pid,signal.SIGTERM)
            try:process.wait(timeout=2)
            except subprocess.TimeoutExpired:os.killpg(process.pid,signal.SIGKILL);process.wait()

def native_link_inputs():
    # Link recipes must notice updates to the static bootstrap support files.
    paths=[]
    for name in ['libstdc++.a','libgcc.a','libgcc_eh.a','libc.a','libm.a','libmvec.a',
                 'libpthread.a','libdl.a','crt1.o','crti.o','crtbeginT.o','crtend.o','crtn.o']:
        result=subprocess.run([str(CXX),'-print-file-name='+name],check=True,capture_output=True,text=True)
        path=Path(result.stdout.strip())
        if not path.is_file():raise ValueError('cannot identify static bootstrap input: '+name)
        paths.append(path.resolve())
    return paths

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--force',action='store_true',help='explicitly rebuild every object and link')
    args=parser.parse_args()
    objects=OUT/'objects';objects.mkdir(parents=True,exist_ok=True)
    # One maintainer owns these outputs; receipts and candidates stay local.
    lock=(OUT/'.build.lock').open('a+')
    fcntl.flock(lock,fcntl.LOCK_EX)
    logs=OUT/'logs'/datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
    logs.mkdir(parents=True)
    report={'status':'building','optimization':'-O2','targetApplicationFlagsUnchanged':'-O3 -march=x86-64',
            'checksRemoved':False,'LTO':False,'fastMath':False,'commands':[],'incremental':True,'force':args.force,
            'baselineBinaries':{'goose':sha(ROOT/'ftlc-goose'),'gandr':sha(ROOT/'extensions/gandr/gandr-native')}}
    def save():atomic_json(logs/'build.json',report)
    def run(label,command,inputs,cwd=ROOT):
        command=[str(x) for x in command];cwd=Path(cwd).resolve()
        output=Path(command[command.index('-o')+1]);receipt=output.with_name(output.name+'.inputs.json')
        if output.is_symlink() or receipt.is_symlink():raise ValueError('bootstrap output must not be a symlink')
        tool=Path(shutil.which(command[0]) or command[0]).resolve(strict=True)
        roots=[*inputs,Path(__file__),tool]
        context={name:os.environ.get(name,'') for name in ENVIRONMENT}
        recipe={'format':FORMAT,'command':command,'cwd':str(cwd),'environment':context}
        row={'stage':label,'command':command,'cwd':str(cwd)};report['commands'].append(row)
        try:record=json.loads(receipt.read_text()) if receipt.stat().st_size<=4*1024*1024 else {}
        except (OSError,ValueError):record={}
        if not isinstance(record,dict):record={}
        start=time.perf_counter();save()
        try:
            try:before=snapshot([*roots,*record.get('dependencies',[])])
            except (OSError,TypeError):before=None
            if not args.force and all(record.get(k)==v for k,v in recipe.items()) and before is not None and record.get('inputs')==before and output.is_file() and record.get('outputSha256')==sha(output):
                row.update(action='reused',returncode=0,seconds=time.perf_counter()-start,outputSha256=record['outputSha256'])
                print(label+': unchanged',flush=True);save();return
            print(label+': build',flush=True)
            with tempfile.TemporaryDirectory(prefix='.'+output.name+'-',dir=output.parent) as directory:
                candidate=Path(directory)/output.name;depfile=Path(directory)/'headers.d';deps=[]
                actual=command.copy();actual[actual.index('-o')+1]=str(candidate)
                with (logs/(label+'.log')).open('w') as log:
                    if '-c' in command:
                        # Ask the actual compiler for system/user header inputs before
                        # compilation. Directory roots also catch newly shadowing files.
                        probe=command.copy();i=probe.index('-o');del probe[i:i+2]
                        probe += ['-M','-MF',str(depfile),'-MT','bootstrap']
                        status=execute(probe,cwd,log)
                        if status:raise RuntimeError('dependency discovery failed: '+str(status))
                        deps=dependencies(depfile,cwd)
                        actual += ['-MD','-MF',str(depfile),'-MT','bootstrap']
                    before=snapshot([*roots,*deps])
                    status=execute(actual,cwd,log)
                    if status:raise RuntimeError('compiler failed: '+str(status))
                if '-c' in command and dependencies(depfile,cwd)!=deps:raise ValueError('header selection changed during compilation')
                after=snapshot([*roots,*deps])
                if after!=before:raise ValueError('bootstrap inputs changed during build')
                if not candidate.is_file() or candidate.stat().st_size==0:raise ValueError('compiler produced no output')
                digest=sha(candidate)
                if '-c' not in command and not os.access(candidate,os.X_OK):raise ValueError('link produced no executable')
                candidate.replace(output)
                atomic_json(receipt,{**recipe,'inputs':after,'dependencies':deps,'outputSha256':digest})
                row.update(action='built',returncode=0,seconds=time.perf_counter()-start,outputSha256=digest)
            save()
        except BaseException as error:
            row.update(action='failed',error=str(error),seconds=time.perf_counter()-start)
            report['status']='failed';save()
            log=logs/(label+'.log')
            if log.exists():print(log.read_text()[-7000:])
            raise

    # Same host compilers/includes as the retained baseline, changing -O0 only.
    front=[]
    for original in json.loads((ROOT/'frontend/commands.json').read_text()):
        cmd=['-O2' if x=='-O0' else x for x in original]
        dest=objects/Path(cmd[-1]).name;cmd[-1]=str(dest)
        run('frontend-'+dest.stem,cmd,[ROOT/'upstream/goose-2026.6/src',ROOT/'upstream/goose-2026.6/third_party/subprocess',ROOT/'upstream/goose-2026.6/third_party/cute_spirv',ROOT/'frontend/goose_frontend.cpp',*[p for p in (ROOT/'frontend').glob('*.h')]]);front.append(dest)
    for name in ['compiler_api','driver']:
        run(name,['g++','-std=c++20','-O2','-g0','-I'+str(ROOT/'frontend'),'-I'+str(ROOT),
                  '-c',ROOT/(name+'.cpp'),'-o',objects/(name+'.o')],
            [ROOT/(name+'.cpp'),ROOT/'compiler_api.h',ROOT/'frontend/stdlib_data.h'])
    run('ftlc-backend',[CXX,'-std=c++23','-O2','-g0','-w','-ffunction-sections','-fdata-sections',
                        '-Isrc','-Igen','-c','src/unity.cpp','-o',objects/'ftlc_memory.o'],[ROOT/'backend/src',ROOT/'backend/gen'],ROOT/'backend')
    shared=[objects/'compiler_api.o',*front,objects/'ftlc_memory.o']
    support=native_link_inputs()
    def link(name,inputs):
        run('link-'+name,[CXX,'-static','-Wl,--gc-sections','-o',OUT/name,*inputs,'-pthread','-ldl','-lm'],[*inputs,*support])
    link('ftlc-goose',[objects/'driver.o',*shared])

    ext=ROOT/'extensions/gandr'
    run('gandr-frontend',[CC,'-O2','-g0','-ffunction-sections','-fdata-sections',
        '-Dgoose_init=ftlc_gandr_init','-Dgoose_exit=ftlc_gandr_exit','-c',ext/'compiler/gandr_frontend.c',
        '-o',objects/'gandr_frontend.o'],[ext/'compiler/gandr_frontend.c'])
    for name in ['lsp_native','service_native']:
        run(name,[CC,'-O2','-g0','-c',Path('/home/toby/dev/gandr/packages/compiler')/(name+'.c'),'-o',objects/(name+'.o')],
            [Path('/home/toby/dev/gandr/packages/compiler')/(name+'.c')])
    for name in ['extension','resources']:
        run('gandr-'+name,[CXX,'-std=c++20','-O2','-g0','-I'+str(ROOT),'-c',ext/(name+'.cpp'),'-o',objects/(name+'.o')],
            [ext/(name+'.cpp'),ROOT/'compiler_api.h',ext/'resources.h',*([ext/'resource_data.h'] if name=='resources' else [])])
    link('gandr-native',[*shared,*[objects/(n+'.o') for n in ['extension','gandr_frontend','lsp_native','service_native','resources']]])
    report.update(status='passed',compilerSha256={'goose':sha(OUT/'ftlc-goose'),'gandr':sha(OUT/'gandr-native')},
                  compilerBytes={n:(OUT/f).stat().st_size for n,f in [('goose','ftlc-goose'),('gandr','gandr-native')]})
    report['counts']={action:sum(row['action']==action for row in report['commands']) for action in ['built','reused']}
    save();atomic_json(OUT/'build.json',report)
    print('Optimized compilers ready; baseline unchanged:',OUT,report['counts'])
    print('Build record:',logs/'build.json')

if __name__=='__main__':main()
