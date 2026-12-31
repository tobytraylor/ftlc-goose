# ftlc-goose — native compiler prototype

One Linux x86-64 executable contains the source-built Goose frontend/C generator
and FTLC native backend. No separate C compiler, Goose installation, Python or
Node is needed to use this executable for the qualified standalone path.
This repository is a source-readiness checkpoint for the standalone pipeline.
The reusable pipeline is framework-neutral. Gandr's native-server adapter is
maintained in the Gandr repository and consumes this project as its compiler
core; this repository does not own a Gandr implementation.

FTLC-Goose was developed as part of building [Gandr](https://github.com/tobytraylor/gandr),
specifically its experimental Gandr → Goose → C → FTLC native compiler pipeline.
The reusable Goose/FTLC stages live here, while the
[Gandr FTLC adapter](https://github.com/tobytraylor/gandr/tree/main/packages/cli/ftlc/gandr) builds on them.

## Use

    ./optimized/ftlc-goose build fixtures/valid.goose -o /tmp/ftlc-goose-example
    /tmp/ftlc-goose-example
    ./optimized/ftlc-goose check fixtures/invalid.goose

The first program prints `total=55 first=1 count=5`. The second command rejects
a local-slice escape with its original source location.

## Pipeline

    source.goose -> Goose checks/optimization -> C in memory -> FTLC -> native executable

The driver calls both source-linked stages in one private worker. This avoids
sharing dirty global compiler state between requests while removing the old
second fork and generated-C write/read. Goose moves its assembled C string to
the adapter; FTLC consumes it through a borrowed-memory input entry (its existing
preprocessor still creates its own working string, so this is not fully zero-copy).

Seventeen standard-library modules are carried as source resources. Goose's
existing SourceProvider resolves only the modules actually requested directly
from memory; none are extracted. User source/modules are still read normally.
The final machine-code file is staged beside its destination and renamed only
on success, removing the prior cross-directory executable copy. Candidate files
are cleaned on failure. An existing executable survives a compile rejection.

`FTLC_GOOSE_TRACE=1` reports handoff size and builtin module count. The old
`GOOSE_FTLC_KEEP_TEMP` option is obsolete: there is no C/stdlib scratch tree.
The explicit build remains the code-execution boundary; installation hooks and
network dependency fetching were not introduced. Native result/function caching
is now available explicitly with `FTLC_CACHE=1`; see the checkpoint below.
It remains off by default, and `FTLC_NOCACHE=1` overrides it.

## Source and build

Goose v2026.6 source is under upstream/goose-2026.6; FTLC 0.5.3 source is under
backend/src. The Goose archive hash and private source changes are recorded in
qualification-memory.json and backend/source-changes-memory.json.

Goose's compiler is C++, its runtime is mostly C, and its library is Goose.
prepare_frontend.py retains the upstream parser/type/lifetime checker, optimizer
and C generator; private adapters rename the entry, provide memory source/output
hooks, and explicitly reject the unsupported JIT path. backend/src retains the
small builtin-detection correction, renamed entry and memory-input adapter.

Maintainers need a C/C++ bootstrap toolchain. GCC14 is needed to build FTLC's
C++23 source. The existing bootstrap-gcc14 folder was unpacked locally without
package install scripts; it is not embedded in the delivered executable.
Python here is contributor orchestration only. To rebuild from the retained
source and generated resource assets:

    python3 build.py

Verification is separate and intentionally small:

    python3 check.py

The focused proof relocates the compiler, sets PATH=/no-external-tools, builds
and runs the record/array fixture, and rejects a lifetime error while preserving
prior output. It checks that no generated-C/builtin extraction paths or stale
candidate files appear. Raw logs and hashes are in proof-memory/. The earlier
file-based proof remains in proof/ as historical evidence.

## Limits and useful next steps

Optimized compiler binaries and selected native-build measurements are now
available below; the original -O0 binaries remain retained. Goose frontend
caching, reusable native parsed units and resident/watch reuse remain candidates.
FTLC -c objects currently serialize source units and reparse them at link time;
they are not a shortcut around stable dependency parsing.

The standalone entry does not provide browser Wasm, arbitrary native-package
builds or JIT. The separate Gandr repository now qualifies one synchronous GSX
application and its source-built core server
(libuv, Brotli, gzip/HTTP deflate); SQLite has a separate compatibility control,
not bundled database integration. FTLC cannot consume conventional
GCC/Clang objects/shared libraries; C dependency source and FTLC compatibility
remain necessary. Its own intermediate-object format can support future caching.
The static link uses prebuilt system C/C++ support archives and retains a glibc
warning about general Goose dlopen code; that path is outside this proof.
Concurrent builds to the same destination are not coordinated.

Upstream licenses are retained: Goose Apache-2.0, FTLC MIT with its runtime
exception and third-party notices, plus Goose's vendored notices. This local
project is not an upstream release or published modified FTLC distribution.

## Extension API

`compiler_api.h` / `compiler_api.cpp` contain the reusable pipeline. `driver.cpp`
is the original thin standalone CLI; extensions link the same compiler objects.
`EmitGoose` accepts source overlays and returns generated C in memory; `CompileC`
accepts that C plus explicit native C source inputs/flags; `RunWithOutput` owns
the isolated worker and publish-on-success output. See the header for ownership
and signatures. Neither source overlays nor memory handoff imply a sandbox.

Gandr adds its source-built frontend adapter and versioned framework/C source
resources in its own repository; it does not duplicate the Goose/FTLC
implementation.

## Checkpoint: native input identity and cache reuse

```sh
FTLC_CACHE=1 FTLC_CACHE_DIR=/tmp/my-ftlc-cache ./ftlc-goose build app.goose -o app
```

The existing FTLC cache now identifies the in-memory C by content, preserving
compiler/target/flag identity and normal physical header/source/probe tracking.
The generated C stays in memory. A successful cached executable replays into
the current private candidate before the usual atomic rename; random candidate
names do not invalidate the cache or redirect replay to an old path. This
normalized path is limited to a single executable, without plugin/dependency
sidecar outputs. Other modes retain conservative caching restrictions.

The one focused proof is `python3 check_cache.py`. It checks cold compilation,
an unchanged result hit, a small imported Goose-function edit, matching and
byte-verifying unchanged application code, ordinary reuse with verification
off, and header invalidation while generated C stays identical. A disabled-cache
control matches the output; a source-located invalid edit preserves the prior
executable. No external tools are available on its consumer PATH.

Evidence is in `qualification-cache.json` and its dated `proof-cache/` report.
The qualified edit recorded 119 verified cache matches, including `stable_g`.
FTLC verification regenerates matched code for comparison: its generated counter
includes verification work and is not a count of cache misses. The separate
ordinary-mode check observes real reuse without regeneration. This is correctness
and reuse evidence, not a speed benchmark. Earlier failed fixture/build attempts
remain in their original logs.

Goose validation and C generation still run for each request. Runtime separation,
per-module C output and reusable native-dependency intermediate builds were not
implemented. At this earlier checkpoint the Gandr server compiler had not yet been relinked
or cache-qualified. The later measurement below now covers a selected native
server build.

## Representative build measurement checkpoint

The requested three-case measurements are complete; see
[benchmarks/native-build](benchmarks/native-build/README.md). Medians in seconds:

| Workload | Cold cache | Unchanged | Small edit |
| --- | ---: | ---: | ---: |
| Actual Gandr formatter | 0.826 | 0.225 | 0.469 |
| Small GSX app + full native host | 5.256 | 0.255 | 2.852 |

The server edit reuses 699 functions and generates 60. Its remaining native
preprocessing/parsing takes about 1.65s; optimization/machine-code generation
takes about 0.89s. Unchanged native server replay takes about 8ms, with source
bundle validation (~148ms) and Goose work (~88ms) dominating the full invocation.
Formatter edits divide time roughly evenly between Goose and FTLC (~231ms each).

These use unoptimized -O0 compiler objects, OS caches were not cleared, and the
server UI is small. This does not measure a full website/browser build or compare
against GCC/Clang. Compiler optimization and stable dependency parsing/reuse are
measured follow-up candidates; no runtime/module split was started.

## Optimized compiler build

The -O2 experiment is complete. Use `optimized/ftlc-goose` for Goose. The
Gandr repository's adapter links against this optimized core for GSX/native
server compilation. Baseline binaries
and objects remain at their original paths for comparison. To explicitly
rebuild all optimized compiler objects and links:

```sh
python3 build_optimized.py
```

This is a one-time compiler bootstrap, not an application-build step. The
reusable backend is `optimized/objects/ftlc_memory.o`: a frontend-only bundle
can relink it without rebuilding FTLC. This experimental full-build script
does not yet automate incremental bootstrap selection; exact stage commands
are in `optimized/build.json`. Normal Gandr/Goose installations are unchanged.

No LTO, fast-math or assertion-removal flags were added. Target applications
continue to use -O3 -march=x86-64 with Goose runtime checks. The existing cache
proof passed using GOOSE_TEST_COMPILER=.../optimized/ftlc-goose; the optimized
Gandr frontend still rejects a derived-signal write and preserves prior output.

| Workload | Cold | Unchanged | Small edit |
| --- | ---: | ---: | ---: |
| Formatter, baseline -O0 compiler | 0.826s | 0.225s | 0.469s |
| Formatter, -O2 compiler | 0.166s | 0.039s | 0.095s |
| Native server, baseline -O0 compiler | 5.256s | 0.255s | 2.852s |
| Native server, -O2 compiler | 1.201s | 0.039s | 0.822s |

These are three-sample medians in separate runs of the same fixtures/cache
cases, with user-confirmed idle time and no CPU isolation or OS cache clearing.
The compiler itself is optimized; emitted-program flags and library source
closure are unchanged. Native health/SSR and formatter behavior passed.
The server UI is small, and no browser/full-site build or GCC comparison is
claimed. Evidence: optimized/qualification.json and the linked comparison.

Server libraries are source resources in the compiler payload, not active
server-library implementations linked into the compiler. Application builds
materialize their versioned source cache and compile them with the generated C.
They are statically linked into the output server. Whole-result/function cache
reuse works; separately precompiled dependency IR is not implemented.

## Comparison with the original native workflow

The actual Goose/GCC native-stage comparison is now complete:
[method and results](benchmarks/legacy-workflow/README.md). Three-sample server
cold/unchanged/edit medians are 5.027/0.383/1.368s for the original path versus
1.348/0.040/0.777s for combined FTLC. The original baseline retains actual CLI
output caches and runtime/native object reuse. Shared versus bundled-source
native dependencies differ; browser/full-site and generated-program runtime
performance are not measured. This comparison is separate from the earlier
-O0/-O2 compiler rebuild.

The incremental bootstrap focused proof passed: unchanged builds reuse all 16
stages; a driver content edit with restored mtime rebuilds only its object and
link; failure preserves working outputs. Restored source reproduces the exact
previous qualified compiler hashes. Evidence: optimized/qualification-incremental.json.
This is contributor reuse, not a newly measured application-build speedup.


## Reuse the native core from another project

Build the generic core with `python3 build_optimized.py`. An embedding consumer
can export its checked retained link inputs with:

```sh
python3 core_manifest.py --output /path/to/consumer/build/core.json
```

The manifest identifies the embedding API header, shared objects, linker and
flags, and verifies recorded compiler sources, headers, tools, support
libraries and outputs. It excludes the standalone CLI entry object. Exporting
retained inputs does not rebuild the compiler or rewrite bootstrap receipts;
the historical orchestration script identity is recorded separately from
compiled code inputs. A source/input mismatch requires a fresh core bootstrap.
Framework-specific frontend adapters, resource bundles and build/check recipes
belong to the consuming project.

The former Gandr extension working directory and its research/evidence are
archived outside this repository at
`/home/toby/dev/gandr-research/ftlc-integration-history/dec31-original-extension`.
Historical reports retain their original paths; normal core builds do not
read the archived extension or require a Gandr checkout.
