import pathlib,subprocess,shutil,hashlib,json,sys

root=pathlib.Path(__file__).resolve().parent
out=root/'proof-memory';out.mkdir(exist_ok=True)
binary=out/'ftlc-goose';shutil.copyfile(root/'ftlc-goose',binary);binary.chmod(0o755)
for name in ['valid.goose','invalid.goose']:shutil.copyfile(root/'fixtures'/name,out/name)
environment={'PATH':'/no-external-tools','HOME':str(out),'LC_ALL':'C','FTLC_GOOSE_TRACE':'1'}
results={}
def run(label,args):
    p=subprocess.run(args,cwd=out,env=environment,text=True,capture_output=True)
    (out/(label+'.stdout')).write_text(p.stdout);(out/(label+'.stderr')).write_text(p.stderr)
    results[label]={'command':[str(x) for x in args],'returncode':p.returncode,'stdout':p.stdout,'stderr':p.stderr}
    return p
p=run('valid-build',[binary,'build','valid.goose','-o','program'])
if p.returncode:
    print(p.stdout,p.stderr);(out/'attempt.json').write_text(json.dumps(results,indent=2)+'\n');sys.exit(p.returncode)
assert 'memory handoff' in p.stderr and 'one worker' in p.stderr,p.stderr
assert not (out/'valid.goose.generated.c').exists()
assert not pathlib.Path('/__ftlc_goose_builtin__/stdlib').exists()
p=run('valid-run',[out/'program'])
assert p.returncode==0 and p.stdout=='total=55 first=1 count=5\n',(p.returncode,p.stdout,p.stderr)
before=hashlib.sha256((out/'program').read_bytes()).hexdigest()
p=run('invalid-build',[binary,'build','invalid.goose','-o','program'])
assert p.returncode!=0,(p.stdout,p.stderr)
assert 'invalid.goose:5:' in p.stderr and 'local' in p.stderr,p.stderr
assert hashlib.sha256((out/'program').read_bytes()).hexdigest()==before
assert not list(out.glob('*.candidate-*'))
results.update({'status':'passed','compilerBytes':binary.stat().st_size,'compilerSha256':hashlib.sha256(binary.read_bytes()).hexdigest(),'programBytes':(out/'program').stat().st_size,'programSha256':before,'environment':environment,'outputPreservedOnRejection':True,'generatedCFile':False,'stdlibExtracted':False,'workersPerRequest':1})
(out/'qualification.json').write_text(json.dumps(results,indent=2)+'\n')
print('PASS memory handoff and builtin source-provider; no external tools on PATH')
print('PASS standalone output; lifetime rejection; prior output preserved; candidates cleaned')
print(results['valid-build']['stderr'].strip())
