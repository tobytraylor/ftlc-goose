"""Maintainer bootstrap build; not a consumer dependency or package install hook."""
from pathlib import Path
import datetime
import os
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
FRONT = ROOT / 'frontend'
BACK = ROOT / 'backend'
LOCAL_CXX = ROOT / 'bootstrap-gcc14/root/usr/bin/x86_64-linux-gnu-g++-14'

def files(*paths):
    result=[]
    for path in paths:
        result.extend(p for p in path.rglob('*') if p.is_file()) if path.is_dir() else result.append(path)
    return result

def changed(inputs, outputs):
    return any(not p.is_file() for p in outputs) or max(p.stat().st_mtime_ns for p in inputs) > min(p.stat().st_mtime_ns for p in outputs)

def main():
    cxx=os.environ.get('FTLC_GOOSE_BOOTSTRAP_CXX') or (str(LOCAL_CXX) if LOCAL_CXX.is_file() else shutil.which('g++-14'))
    if not cxx:
        raise SystemExit('GCC14+ bootstrap C++ compiler required; set FTLC_GOOSE_BOOTSTRAP_CXX (nothing is installed automatically)')
    logdir=ROOT/'build-logs'/datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
    logdir.mkdir(parents=True)
    def run(label, command, cwd=ROOT):
        print(label,flush=True)
        with (logdir/(label+'.log')).open('w') as log:
            result=subprocess.run(command,cwd=cwd,stdout=log,stderr=subprocess.STDOUT)
        if result.returncode:
            print((logdir/(label+'.log')).read_text()[-6000:]);raise SystemExit(result.returncode)
    frontend_objects=[FRONT/(n+'.o') for n in ['goose_frontend','process','progress','version','stack_init','shaderc']]
    frontend_inputs=files(ROOT/'prepare_frontend.py',ROOT/'upstream/goose-2026.6/src',ROOT/'upstream/goose-2026.6/third_party/subprocess',ROOT/'upstream/goose-2026.6/third_party/cute_spirv')
    if changed(frontend_inputs,frontend_objects):run('frontend',[sys.executable,str(ROOT/'prepare_frontend.py')])
    else:print('frontend: unchanged')
    driver_inputs=files(ROOT/'driver.cpp',ROOT/'compiler_api.cpp',ROOT/'compiler_api.h',ROOT/'prepare_driver.py',ROOT/'upstream/goose-2026.6/stdlib')
    if changed(driver_inputs,[FRONT/'driver.o',FRONT/'compiler_api.o']):run('driver',[sys.executable,str(ROOT/'prepare_driver.py')])
    else:print('driver: unchanged')
    backend_object=BACK/'ftlc_memory.o'
    if changed(files(BACK/'src',BACK/'gen',Path(cxx)),[backend_object]):
        run('backend',[cxx,'-std=c++23','-O0','-g0','-w','-ffunction-sections','-fdata-sections','-Isrc','-Igen','-c','src/unity.cpp','-o',str(backend_object)],BACK)
    else:print('backend: unchanged')
    objects=[FRONT/'driver.o',FRONT/'compiler_api.o',*frontend_objects,backend_object]
    executable=ROOT/'ftlc-goose'
    if changed([*objects,Path(__file__),Path(cxx)],[executable]):
        candidate=ROOT/('ftlc-goose.build-'+str(os.getpid()))
        command=[cxx,'-static','-Wl,--gc-sections','-o',str(candidate),*[str(p) for p in objects],'-pthread','-ldl','-lm']
        try:
            run('link',command)
            candidate.replace(executable)
        finally:
            candidate.unlink(missing_ok=True)
    else:print('link: unchanged')
    print('Built',executable,'; focused verification: python3 check.py')

if __name__=='__main__':main()
