"""Focused memory-input identity and changed-function cache qualification."""
from pathlib import Path
import hashlib, json, os, re, shutil, subprocess

ROOT = Path(__file__).resolve().parent
OUT = ROOT / 'proof-cache'

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    # Each invocation keeps its own evidence/cache, without deleting earlier runs.
    import datetime
    out = OUT / datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
    out.mkdir(parents=True)
    for source in (ROOT / 'fixtures/cache-inputs').rglob('*'):
        if source.is_file():
            dest = out / source.relative_to(ROOT / 'fixtures/cache-inputs')
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, dest)
    binary = Path(os.environ.get('GOOSE_TEST_COMPILER', str(ROOT / 'ftlc-goose'))).resolve()
    program = out / 'program'
    env = {'PATH':'/no-external-tools', 'HOME':str(out), 'LC_ALL':'C',
           'FTLC_GOOSE_TRACE':'1', 'FTLC_CACHE':'1', 'FTLC_CACHE_VERIFY':'1',
           'FTLC_CACHE_DIR':str(out / 'native-cache')}
    report = {'scope':'Goose native, memory identities and function cache; no speed benchmark',
              'compilerSha256':sha(binary), 'environment':env, 'steps':{}, 'status':'running'}

    def write_report():
        (out / 'qualification.json').write_text(json.dumps(report, indent=2)+'\n')

    def invoke(label, command, environment=env):
        p = subprocess.run([str(x) for x in command], cwd=out, env=environment,
                           text=True, capture_output=True)
        (out / (label+'.stdout')).write_text(p.stdout)
        (out / (label+'.stderr')).write_text(p.stderr)
        report['steps'][label] = {'command':[str(x) for x in command],
                                 'returncode':p.returncode, 'stdout':p.stdout, 'stderr':p.stderr}
        write_report()
        return p

    def build(label, expected, event, environment=env):
        before = (out/'native-cache/stats').read_bytes() if (out/'native-cache/stats').exists() else b''
        p = invoke(label, [binary, 'build', 'app.goose', '-o', 'program'], environment)
        assert p.returncode == 0, (label, p.stderr)
        after = (out/'native-cache/stats').read_bytes()
        assert after == before + event, (label, before, after)
        assert ('native result cache hit' in p.stderr) == (event == b'h'), (label, p.stderr)
        assert not list(out.glob('*.candidate-*')), label
        assert not list(out.rglob('*.generated.c')), label
        run = invoke(label+'-run', [program, '7'])
        assert run.returncode == 0 and run.stdout == expected, (label, run.stdout, run.stderr)
        ids = re.findall(r'memory source id ([0-9a-f]{32})', p.stderr)
        assert len(ids) == 1, p.stderr
        report['steps'][label]['memoryContentId'] = ids[0]
        report['steps'][label]['artifactSha256'] = sha(program)
        counts = re.search(r'function code cache: (\d+) reused \(verified\), (\d+) generated', p.stderr)
        if counts:
            report['steps'][label]['functionCache'] = dict(zip(['matchedAndVerified','generated'], map(int, counts.groups())))
        write_report()
        return p, ids[0]

    try:
        _, first = build('cold', 'stable=13 adjusted=42 native=10\n', b'm')
        _, second = build('unchanged', 'stable=13 adjusted=42 native=10\n', b'h')
        assert first == second

        helper = out/'tuning/tuning.goose'
        old = helper.read_text(); assert old.count('n * 5 + 7') == 1
        helper.write_text(old.replace('n * 5 + 7', 'n * 5 + 8'))
        changed, third = build('one-function-edit', 'stable=13 adjusted=43 native=10\n', b'm')
        assert third != second
        counts = report['steps']['one-function-edit'].get('functionCache', {})
        assert counts.get('matchedAndVerified',0) > 0 and counts.get('generated',0) > 0, changed.stderr
        assert re.search(r'function cache matched (?:\S*stable_g\S*|stable)(?:\s|$)', changed.stderr), changed.stderr

        # Verification regenerates matching code for comparison. Also observe
        # the ordinary reuse path with verification off and one more tiny edit.
        helper.write_text(helper.read_text().replace('n * 5 + 8', 'n * 5 + 9'))
        normal, third = build('normal-reuse-edit', 'stable=13 adjusted=44 native=10\n', b'm',
                              dict(env, FTLC_CACHE_VERIFY='0'))
        assert re.search(r'function cache matched (?:\S*stable_g\S*|stable)(?:\s|$)', normal.stderr), normal.stderr
        assert 'reused (verified)' not in normal.stderr

        # An on-disk header is not folded into generated C. Change equal-length
        # bytes and restore mtime to exercise actual dependency validation.
        header = out/'dependency.h'; before = header.stat()
        text = header.read_text(); assert text.count('return 10;') == 1
        header.write_text(text.replace('return 10;', 'return 20;'))
        os.utime(header, ns=(before.st_atime_ns, before.st_mtime_ns))
        _, fourth = build('header-edit', 'stable=13 adjusted=44 native=20\n', b'm')
        assert third == fourth, 'header test must keep generated C unchanged'
        build('header-unchanged', 'stable=13 adjusted=44 native=20\n', b'h')

        control_env = dict(env, FTLC_CACHE='0')
        p = invoke('uncached-control', [binary,'build','app.goose','-o','control'], control_env)
        assert p.returncode == 0, p.stderr
        run = invoke('uncached-control-run', [out/'control','7'])
        assert run.returncode == 0 and run.stdout == 'stable=13 adjusted=44 native=20\n'

        before = sha(program)
        shutil.copyfile(ROOT/'fixtures/invalid.goose',out/'app.goose')
        p = invoke('invalid-source', [binary,'build','app.goose','-o','program'])
        assert p.returncode != 0 and 'app.goose:5:' in p.stderr, p.stderr
        assert sha(program) == before
        assert not list(out.glob('*.candidate-*'))
        report.update(status='passed', generatedCWritten=False,
                      gooseFrontendStillRuns=True, nativeResultHits=2,
                      nativeCacheMisses=4, priorOutputPreservedOnRejection=True,
                      unchangedApplicationFunctionMatchedAndVerified=True,
                      ordinaryReuseObservedWithoutVerification=True,
                      physicalHeaderInvalidatesWithSameGeneratedC=True)
        write_report()
        print('PASS cold/unchanged/edit memory identities and native cache replay')
        print('PASS unchanged Goose application function cache match and byte verification')
        print('PASS physical header invalidation, uncached control, rejection/output preservation')
        print(out/'qualification.json')
    except BaseException as e:
        report.update(status='failed', failure=str(e)); write_report()
        print('FAIL',out/'qualification.json')
        raise

if __name__ == '__main__':
    main()
