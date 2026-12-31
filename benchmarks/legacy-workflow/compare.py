"""Native-stage comparison: real Goose/GCC vs optimized source-linked FTLC."""
from pathlib import Path
import argparse,datetime,hashlib,importlib.util,json,os,platform,re,shutil,statistics,subprocess,time
BASE=Path(__file__).resolve().parent
ROOT=BASE.parent.parent
REPO=Path('/home/toby/dev/gandr')
FIXTURES=ROOT/'benchmarks/native-build/fixtures'
GOOSE=REPO/'.tools/goose-v2026.6-linux-x64/goose'
STD=GOOSE.parent/'stdlib'
WASM_ROOT=REPO/'.tools/goose-to-wasm-v2026.6-10-linux-x64'
WASM=WASM_ROOT/'bin/goosew'
WRAPPER=BASE/'gcc-matched'
spec=importlib.util.spec_from_file_location('previous',ROOT/'benchmarks/native-build/run.py')
previous=importlib.util.module_from_spec(spec);spec.loader.exec_module(previous)

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def pin():os.sched_setaffinity(0,{min(os.sched_getaffinity(0))})
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--quiet-machine',action='store_true');parser.add_argument('--samples',type=int,default=3)
    a=parser.parse_args()
    if not a.quiet_machine:parser.error('requires user-confirmed quiet machine')
    run=BASE/'runs'/datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ');run.mkdir(parents=True)
    report={'status':'running','quietMachineUserConfirmed':True,'samples':a.samples,
      'scope':'native only; not full gandr build: browser Wasm, configuration parsing, assets publication excluded',
      'legacyServerAdapter':'imports actual canonical packages/cli/gandr.goose; reuses input/output cache keys, staging, gzip build, input fences and native compile helpers',
      'legacyFormatter':'official Goose build; runtime/native-package object caches retained; no invented outer whole-output cache',
      'flags':{'generatedChecks':'Goose --debug on both paths; GS_DEBUG retained','nativeOptimization':'-O3 -g0 -march=x86-64 for GCC; -O3 -march=x86-64 for FTLC; no debug symbols on either'},
      'dependencyDifference':'legacy uses system libuv/Brotli shared libraries and cached separate Goose gzip module; combined FTLC builds bundled native C source closure into server',
      'coldDefinition':'fresh private Goose home/CLI outputs or FTLC native/resource caches per sample; OS caches not dropped',
      'platform':platform.platform(),'cpuAffinity':[min(os.sched_getaffinity(0))],'cpuIsolation':False,'osCachesDropped':False,
      'loadBefore':Path('/proc/loadavg').read_text().strip(),
      'tools':{str(p):sha(p) for p in [GOOSE,REPO/'build/gsxc',BASE/'native-stage',BASE/'native_stage.goose',WRAPPER,ROOT/'optimized/ftlc-goose',ROOT/'optimized/gandr-native']},
      'fixtures':json.loads((ROOT/'benchmarks/native-build/fixture-manifest.json').read_text()),'builds':[]}
    def save():(run/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    save();print('REPORT',run/'report.json',flush=True)
    try:
      for sample in range(a.samples):
       for workload in (['formatter','server'] if sample%2==0 else ['server','formatter']):
        for pipeline in (['legacy','combined'] if sample%2==0 else ['combined','legacy']):
          trial=run/f'{sample+1}-{workload}-{pipeline}';project=trial/'project'
          shutil.copytree(FIXTURES/workload,project)
          logs=trial/'logs';logs.mkdir();artifacts=trial/'artifacts';artifacts.mkdir()
          if workload=='server' and pipeline=='legacy':
            (project/'src').mkdir();(project/'App.gsx').rename(project/'src/App.gsx')
          source=project/('tools/format.goose' if workload=='formatter' else ('src/App.gsx' if pipeline=='legacy' else 'App.gsx'))
          target=artifacts/('formatter' if workload=='formatter' else 'server')
          env={'PATH':'/usr/bin:/bin','HOME':str(trial/'home'),'LC_ALL':'C'}
          if pipeline=='combined':
            env.update(PATH='/no-external-tools',XDG_CACHE_HOME=str(trial/'resource-cache'),FTLC_CACHE='1',FTLC_CACHE_DIR=str(trial/'native-cache'),FTLC_CACHE_VERIFY='0',GOOSE_BUILD_TIMINGS='1')
            compiler=ROOT/('optimized/ftlc-goose' if workload=='formatter' else 'optimized/gandr-native')
            command=[str(compiler),'build',str(source),'-o',str(target)]
          else:
            env.update(GOOSE_HOME=str(trial/'goose-home'),GANDR_BENCH_CC_LOG=str(logs/'cc.jsonl'))
            if workload=='formatter':
              command=[str(GOOSE),'build','--offline','--debug','--stdlib',str(STD),'--cc',str(WRAPPER),'-o',str(target),str(source)]
            else:
              target=project/'build/gandr/native'
              env.update(GANDR_BENCH_ROOT=str(project),GANDR_REPO_ROOT=str(REPO),GANDR_GSXC=str(REPO/'build/gsxc'),GANDR_GOOSE=str(GOOSE),GANDR_WASM=str(WASM),GANDR_NATIVE_STDLIB=str(STD),GANDR_WASM_STDLIB=str(WASM_ROOT/'stdlib-web'),GANDR_CC=str(WRAPPER))
              command=[str(BASE/'native-stage')]
          base_hash=None;formatted=None
          for phase in ['cold','unchanged','edit']:
            if phase=='edit':
              text=source.read_text();old,new=('Usage: gsxfmt [','Usage: gsxfmt-bench [') if workload=='formatter' else ('signal count = 2;','signal count = 3;')
              assert text.count(old)==1;source.write_text(text.replace(old,new))
            cc_log=logs/'cc.jsonl';cc_before=len(cc_log.read_text().splitlines()) if cc_log.exists() else 0
            start=time.perf_counter_ns();p=subprocess.run(command,cwd=project,env=env,text=True,capture_output=True,preexec_fn=pin)
            elapsed=(time.perf_counter_ns()-start)/1e9
            (logs/(phase+'.stdout')).write_text(p.stdout);(logs/(phase+'.stderr')).write_text(p.stderr)
            row={'sample':sample+1,'workload':workload,'pipeline':pipeline,'phase':phase,'wallSeconds':elapsed,'returncode':p.returncode,'command':command,'environment':env,'sourceSha256':sha(source),'stages':{}}
            report['builds'].append(row);save()
            assert p.returncode==0,(pipeline,workload,phase,p.stdout[-2000:],p.stderr[-5000:])
            row['artifactSha256']=sha(target);row['artifactBytes']=target.stat().st_size
            if phase=='cold':base_hash=row['artifactSha256']
            elif phase=='unchanged':assert row['artifactSha256']==base_hash
            else:assert row['artifactSha256']!=base_hash
            if pipeline=='legacy':
              cc_all=cc_log.read_text().splitlines() if cc_log.exists() else []
              row['gccInvocations']=len(cc_all)-cc_before
              if workload=='server':
                row['cacheChecks']=[line for line in p.stdout.splitlines() if line.startswith('BENCH ')]
                if phase=='unchanged':assert row['gccInvocations']==0 and row['cacheChecks']==['BENCH gsx cache-hit','BENCH native cache-hit'],row
                elif phase=='edit':assert row['gccInvocations']>0 and 'BENCH gsx inputs-changed' in row['cacheChecks']
            else:
              for line in p.stderr.splitlines():
                if line.startswith('{'):
                  data=json.loads(line)
                  if 'stage' in data:row['stages'][data['stage']]=data['seconds']
              counts=re.search(r'function code cache: (\d+) reused, (\d+) generated',p.stderr)
              if counts:row['functions']={'reused':int(counts[1]),'generated':int(counts[2])}
              if phase=='edit':assert row.get('functions',{}).get('reused',0)>0
              stats=(trial/'native-cache/stats').read_bytes();assert stats=={'cold':b'm','unchanged':b'mh','edit':b'mhm'}[phase],stats
            if workload=='formatter':
              check=subprocess.run([str(target),'--help'],cwd=project,env={'PATH':'/no-external-tools'},capture_output=True)
              assert check.returncode==0 and (b'Usage: gsxfmt-bench [' if phase=='edit' else b'Usage: gsxfmt [') in check.stdout
              check=subprocess.run([str(target),'-'],input=previous.FORMAT_INPUT,cwd=project,env={'PATH':'/no-external-tools'},capture_output=True)
              assert check.returncode==0 and b'signal x = 1;' in check.stdout,check.stderr
              if formatted is None:formatted=check.stdout
              else:assert formatted==check.stdout
              row['runtimeCheck']='help edit and actual formatter output passed'
            elif sample==0 and phase in ['cold','edit']:
              check_dir=trial/('check-'+phase);check_dir.mkdir();previous.server_check(target,6 if phase=='edit' else 4,check_dir)
              row['runtimeCheck']='native health and SSR derived value '+('6' if phase=='edit' else '4')+' passed; owned listener stopped'
              linkage=subprocess.run(['/usr/bin/ldd',str(target)],capture_output=True,text=True)
              (logs/(phase+'.ldd')).write_text(linkage.stdout+linkage.stderr)
            save();print(sample+1,workload,pipeline,phase,f'{elapsed:.4f}s',row.get('cacheChecks',row.get('functions','')),flush=True)
      summaries=[]
      for workload in ['formatter','server']:
       for phase in ['cold','unchanged','edit']:
        values={}
        for pipeline in ['legacy','combined']:
          rows=[x for x in report['builds'] if x['workload']==workload and x['phase']==phase and x['pipeline']==pipeline]
          values[pipeline]={'medianSeconds':statistics.median(x['wallSeconds'] for x in rows),'minSeconds':min(x['wallSeconds'] for x in rows),'maxSeconds':max(x['wallSeconds'] for x in rows)}
        summaries.append({'workload':workload,'phase':phase,**values,'speedupLegacyOverCombined':values['legacy']['medianSeconds']/values['combined']['medianSeconds']})
      report.update(status='passed',summary=summaries,loadAfter=Path('/proc/loadavg').read_text().strip());save()
      print(json.dumps(summaries,indent=2));print('PASS',run/'report.json')
    except BaseException as error:
      report.update(status='failed',failure=repr(error),loadAfter=Path('/proc/loadavg').read_text().strip());save();print('FAILED',run/'report.json',flush=True);raise
if __name__=='__main__':main()
