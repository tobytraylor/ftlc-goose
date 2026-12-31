"""Native compiler-cache build timings; no browser or other-framework campaign."""
from pathlib import Path
import argparse,datetime,hashlib,http.client,json,os,platform,re,shutil,socket,statistics,subprocess,time

BENCH=Path(__file__).resolve().parent
ROOT=BENCH.parent.parent
REPO=Path('/home/toby/dev/gandr')
PORT=json.loads((REPO/'config/ports.json').read_text())['tests']['site']
FORMAT_INPUT=b'fn Example(){signal x=1;return <p>{x}</p>;}\n'

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def pin():os.sched_setaffinity(0,{min(os.sched_getaffinity(0))})

def server_check(binary,expected,where):
    # Prior assets are used only to satisfy native-host startup. No browser
    # execution/resumption compatibility is claimed or benchmarked.
    assets=ROOT/'extensions/gandr/proof-packaged/assets'
    probe=socket.socket();probe.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);probe.bind(('127.0.0.1',PORT));probe.close()
    log=(where/'server-check.log').open('w')
    proc=subprocess.Popen([str(binary),str(PORT)],cwd=assets,
        env={'PATH':'/no-external-tools'},stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
    def get(path):
        c=http.client.HTTPConnection('127.0.0.1',PORT,timeout=2)
        c.request('GET',path);r=c.getresponse();body=r.read();status=r.status;c.close();return status,body
    try:
        for _ in range(100):
            if proc.poll() is not None:raise RuntimeError('native server stopped: '+(where/'server-check.log').read_text())
            try:
                status,body=get('/health')
                if status==200 and body==b'ok':break
            except (OSError,http.client.HTTPException):time.sleep(.03)
        else:raise RuntimeError('native server readiness timeout')
        status,body=get('/')
        assert status==200 and b'Gandr source-linked server' in body and f'>{expected}<'.encode() in body
        (where/'server-response.html').write_bytes(body)
    finally:
        proc.terminate()
        try:proc.wait(timeout=4)
        except subprocess.TimeoutExpired:proc.kill();proc.wait(timeout=2)
        log.close()

def main():
    a=argparse.ArgumentParser();a.add_argument('--quiet-machine',action='store_true')
    a.add_argument('--prepare-only',action='store_true')
    a.add_argument('--compiler-dir',type=Path,help='directory containing ftIc-goose, gandr-native and build.json')
    args=a.parse_args()
    if not args.prepare_only and not args.quiet_machine:a.error('timing requires fresh user-confirmed --quiet-machine')
    compiler_dir=args.compiler_dir.resolve() if args.compiler_dir else None
    goose_compiler=compiler_dir/'ftlc-goose' if compiler_dir else ROOT/'ftlc-goose'
    gandr_compiler=compiler_dir/'gandr-native' if compiler_dir else ROOT/'extensions/gandr/gandr-native'
    compiler_build=json.loads((compiler_dir/'build.json').read_text()) if compiler_dir else None
    if compiler_build:
        assert compiler_build['status']=='passed'
        assert compiler_build['compilerSha256']=={'goose':sha(goose_compiler),'gandr':sha(gandr_compiler)}
    run=BENCH/'runs'/datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
    run.mkdir(parents=True)
    report={'status':'running','quietMachineUserConfirmed':args.quiet_machine,'osCachesDropped':False,
      'coldDefinition':'empty FTLC result/function cache and, for server, empty resource cache; OS caches not cleared',
      'samplesPerWorkload':1 if args.prepare_only else 3,'verificationEnabled':False,
      'compilerObjects':((compiler_build['optimization']+' compiler implementation') if compiler_build else 'bootstrap -O0')+'; target native code -O3 -march=x86-64',
      'platform':platform.platform(),'cpuAffinity':[min(os.sched_getaffinity(0))],'cpuIsolation':False,
      'loadBefore':Path('/proc/loadavg').read_text().strip(),'builds':[],
      'compilerSha256':{'goose':sha(goose_compiler),'gandr':sha(gandr_compiler)},
      'compilerBuildManifest':sha(compiler_dir/'build.json') if compiler_build else None,
      'fixtureManifest':json.loads((BENCH/'fixture-manifest.json').read_text()),
      'browserScope':'excluded; prior assets used only for native HTTP validation outside timed intervals'}
    def save():(run/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    save()
    last_server=None
    try:
        for sample in range(report['samplesPerWorkload']):
            # Alternate workload order without changing cold -> unchanged -> edit.
            workloads=['formatter','server'] if sample%2==0 else ['server','formatter']
            for workload in workloads:
                trial=run/f'{sample+1}-{workload}';project=trial/'project'
                shutil.copytree(BENCH/'fixtures'/workload,project)
                logs=trial/'logs';logs.mkdir();artifacts=trial/'artifacts';artifacts.mkdir()
                compiler=goose_compiler if workload=='formatter' else gandr_compiler
                source=project/'tools/format.goose' if workload=='formatter' else project/'App.gsx'
                target=artifacts/('formatter' if workload=='formatter' else 'server')
                env={'PATH':'/no-external-tools','HOME':str(trial/'home'),
                     'XDG_CACHE_HOME':str(trial/'resource-cache'), 'FTLC_CACHE':'1',
                     'FTLC_CACHE_DIR':str(trial/'native-cache'),'FTLC_CACHE_VERIFY':'0',
                     'GOOSE_BUILD_TIMINGS':'1','LC_ALL':'C'}
                baseline_hash=None;formatted=None
                phases=['cold','unchanged','edit'] if not args.prepare_only else ['cold','unchanged','edit']
                for phase in phases:
                    if phase=='edit':
                        s=source.read_text()
                        old,new=('Usage: gsxfmt [','Usage: gsxfmt-bench [') if workload=='formatter' else ('signal count = 2;','signal count = 3;')
                        assert s.count(old)==1;source.write_text(s.replace(old,new))
                    stats=trial/'native-cache/stats';before=stats.read_bytes() if stats.exists() else b''
                    command=[str(compiler),'build',str(source),'-o',str(target)]
                    start=time.perf_counter_ns()
                    p=subprocess.run(command,cwd=project,env=env,text=True,capture_output=True,preexec_fn=pin)
                    elapsed=(time.perf_counter_ns()-start)/1e9
                    (logs/(phase+'.stdout')).write_text(p.stdout);(logs/(phase+'.stderr')).write_text(p.stderr)
                    row={'sample':sample+1,'workload':workload,'phase':phase,'wallSeconds':elapsed,
                         'command':command,'environment':env,'returncode':p.returncode,
                         'sourceSha256':sha(source),'stages':{},'nativePhases':[]}
                    report['builds'].append(row);save()
                    assert p.returncode==0,(workload,phase,p.stderr[-7000:])
                    event=stats.read_bytes()[len(before):]
                    assert event==({'cold':b'm','unchanged':b'h','edit':b'm'}[phase]),(workload,phase,event)
                    row['nativeCacheEvent']=event.decode()
                    for line in p.stderr.splitlines():
                        if line.startswith('{'):
                            data=json.loads(line)
                            if 'stage' in data:row['stages'][data['stage']]=data['seconds']
                            elif 'lex' in data:row['nativePhases'].append(data)
                    assert 'goose' in row['stages'] and 'native' in row['stages'],p.stderr
                    assert (len(row['nativePhases'])==0)==(phase=='unchanged'),row
                    counts=re.search(r'function code cache: (\d+) reused, (\d+) generated',p.stderr)
                    if counts:row['functions']={'reused':int(counts[1]),'generated':int(counts[2])}
                    if phase=='edit':assert row.get('functions',{}).get('reused',0)>0,row
                    row['artifactSha256']=sha(target);row['artifactBytes']=target.stat().st_size
                    if phase=='cold':baseline_hash=row['artifactSha256']
                    elif phase=='unchanged':assert row['artifactSha256']==baseline_hash
                    else:assert row['artifactSha256']!=baseline_hash
                    assert not list(artifacts.glob('*.candidate-*'))
                    assert not list(project.rglob('*.generated.c'))
                    row['otherSeconds']=elapsed-sum(row['stages'].values())
                    if workload=='formatter':
                        check=subprocess.run([str(target),'--help'],cwd=project,env={'PATH':'/no-external-tools'},capture_output=True)
                        expected=b'Usage: gsxfmt-bench [' if phase=='edit' else b'Usage: gsxfmt ['
                        assert check.returncode==0 and expected in check.stdout
                        check=subprocess.run([str(target),'-'],input=FORMAT_INPUT,cwd=project,env={'PATH':'/no-external-tools'},capture_output=True)
                        assert check.returncode==0 and b'signal x = 1;' in check.stdout,check.stderr
                        if formatted is None:formatted=check.stdout
                        else:assert formatted==check.stdout
                        row['runtimeCheck']='help edit and actual formatter output passed'
                    else:
                        if sample==0 and phase=='cold':
                            server_check(target,4,trial)
                            row['runtimeCheck']='cold native health/SSR derived value=4 passed'
                        last_server=(target,phase,trial)
                    save()
                    print(workload,phase,f'{elapsed:.3f}s',row['stages'],row.get('functions','result hit'),flush=True)
        if last_server:
            target,phase,trial=last_server;server_check(target,6,trial)
            report['finalNativeServerCheck']='health and SSR edited derived value=6 passed; owned listener stopped'
        summaries=[]
        if not args.prepare_only:
            for workload in ['formatter','server']:
                for phase in ['cold','unchanged','edit']:
                    rows=[x for x in report['builds'] if x['workload']==workload and x['phase']==phase]
                    summary={'workload':workload,'phase':phase,'medianWallSeconds':statistics.median(x['wallSeconds'] for x in rows),
                             'minWallSeconds':min(x['wallSeconds'] for x in rows),'maxWallSeconds':max(x['wallSeconds'] for x in rows),
                             'stagesMedianSeconds':{k:statistics.median(x['stages'].get(k,0) for x in rows) for k in sorted({k for x in rows for k in x['stages']})}}
                    summaries.append(summary)
        report.update(status='passed',summary=summaries,loadAfter=Path('/proc/loadavg').read_text().strip())
        save();print('PASS native build benchmark',run/'report.json')
    except BaseException as e:
        report.update(status='failed',failure=repr(e),loadAfter=Path('/proc/loadavg').read_text().strip());save()
        print('FAIL preserved',run/'report.json');raise

if __name__=='__main__':main()
