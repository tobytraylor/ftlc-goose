#!/usr/bin/env python3
"""Export the source-verified retained native core for an embedding consumer.

This does not rebuild the compiler or alter its bootstrap receipts. The CLI
orchestrator's bytes are provenance, not an input to already-compiled core
code; all recorded compiler sources, headers, tools, libraries and outputs
remain checked. Consumers may request a fresh build with build_optimized.py.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import tempfile

ROOT = Path(__file__).resolve().parent


def sha(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()


def export_core(output):
    optimized = ROOT / 'optimized'
    binary = optimized / 'ftlc-goose'
    link = json.loads(binary.with_name(binary.name + '.inputs.json').read_text())
    if sha(binary) != link['outputSha256']:
        raise ValueError('retained native compiler output changed; rebuild the core')
    command = link['command']
    objects = [Path(x) for x in command if x.endswith('.o')]
    if not objects:
        raise ValueError('retained compiler link has no object inputs')
    sources = {}; orchestrators = set(); core = []

    def collect(record):
        for name, value in record['inputs'].items():
            if Path(name) == ROOT / 'build_optimized.py':
                orchestrators.add(value)
                continue
            if name in sources and sources[name] != value:
                raise ValueError('retained objects disagree about input: ' + name)
            sources[name] = value

    collect(link)
    for obj in objects:
        receipt = json.loads(obj.with_name(obj.name + '.inputs.json').read_text())
        if sha(obj) != receipt['outputSha256']:
            raise ValueError('retained core object changed: ' + str(obj))
        collect(receipt)
        # The standalone CLI entry is the only object consumers replace.
        if str(ROOT / 'driver.cpp') not in receipt['command']:
            core.append({'path': str(obj), 'sha256': receipt['outputSha256']})
    if not any(Path(item['path']).name == 'compiler_api.o' for item in core):
        raise ValueError('retained compiler has no embedding API object')
    directories = sorted((name for name, value in sources.items() if value == 'directory'), key=len)
    roots = []
    for directory in directories:
        if not any(directory.startswith(parent) for parent in roots):
            roots.append(directory)
    for directory in roots:
        path = Path(directory)
        present = {str(path) + '/'}
        for child in path.rglob('*'):
            present.add(str(child) + ('/' if child.is_dir() else ''))
        recorded = {name for name in sources if name.startswith(directory)}
        if present != recorded:
            raise ValueError('retained core source membership changed: ' + directory)
    for name, value in sources.items():
        path = Path(name)
        if value == 'directory':
            if not path.is_dir():
                raise ValueError('missing retained core source directory: ' + name)
        elif not path.is_file() or sha(path) != value:
            raise ValueError('retained core input changed: ' + name)
    flags = [x for i, x in enumerate(command[1:])
             if x != '-o' and (i == 0 or command[i] != '-o') and not x.endswith('.o')]
    result = {
        'format': 1, 'kind': 'source-verified-retained-native-core',
        'root': str(ROOT), 'apiHeader': str(ROOT / 'compiler_api.h'),
        'apiHeaderSha256': sha(ROOT / 'compiler_api.h'),
        'linker': command[0], 'linkFlags': flags, 'objects': core,
        'verifiedInputs': sources,
        'bootstrapOrchestrator': {'path': str(ROOT / 'build_optimized.py'),
            'recordedSha256': sorted(orchestrators),
            'currentSha256': sha(ROOT / 'build_optimized.py'),
            'note': 'Historical build recipe retained; executable code inputs verified independently.'},
    }
    output.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix='.' + output.name, dir=output.parent)
    try:
        with os.fdopen(fd, 'w') as stream:
            json.dump(result, stream, indent=2); stream.write('\n')
        Path(temporary).replace(output)
    finally:
        Path(temporary).unlink(missing_ok=True)
    print('Verified retained native core:', len(core), 'link objects ->', output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    try:
        export_core(args.output.resolve())
    except (OSError, ValueError, KeyError, TypeError) as error:
        raise SystemExit(str(error) + '; run the generic core bootstrap if inputs changed')
