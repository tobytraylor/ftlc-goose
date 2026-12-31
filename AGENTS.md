# ftlc-goose project workflow

This is a source-integrated Linux native compiler experiment. Do not initialize
Git, commit, publish, install globally or replace Gandr/Goose toolchains until
Toby explicitly requests it. Gandr integration remains an evaluation.

Use README.md, qualification-memory.json, qualification-cache.json and retained
upstream sources.
Goose language checks and runtime debug checks must remain intact. Prefer
adapters to rewriting parser/type/lifetime semantics. The reusable pipeline is compiler_api.cpp; driver.cpp is the thin CLI;
Goose adapter generation is prepare_frontend.py; FTLC changes live in backend/src.
SourceProvider and borrowed generated-C ownership must outlive each stage call.
One private worker contains global state/process exits; do not claim reentrancy.

Use python3 build.py only after relevant source changes. Use python3 check.py for
the focused valid-program/lifetime-error proof. Do not add broad suites, repeated
builds, timing campaigns, package installation hooks or dependency migrations.
Record benchmarks separately and do not infer speedup from removed operations.
Preserve hashes, failure logs and private source changes; keep generated data
and build outputs separate from source decisions. No binary compiler payloads
are embedded; contributor bootstrap dependencies are not consumer requirements.

Native caching is opt-in with FTLC_CACHE=1 and uses the existing FTLC cache.
For a relevant cache change, use check_cache.py once: it includes actual
application-function matches and a non-verifying reuse path, header invalidation
and output-preserving rejection. Verification regenerates matched code; do not
interpret generated counts as cache misses or its duration as warm performance.
Toby subsequently authorized representative cold/unchanged/edit measurement;
that measurement and a subsequent user-authorized -O2 rebuild/comparison are
complete under benchmarks/native-build and optimized/qualification.json.
Do not begin dependency precompilation or runtime/module splitting without the
next instruction. Preserve the baseline binaries and source/resource semantics.

The optimized contributor bootstrap is now incremental. Run
`python3 build_optimized.py` after relevant changes; unchanged objects/links are
content-checked and reused. `--force` is an explicit full rebuild, not a routine
validation step. Keep source/header/tool/flag/output identities and atomic
publication; preserve prior binaries on failure. Focused proof is recorded in
optimized/qualification-incremental.json. Current FTLC -c objects serialize
source units and reparse at link time; do not describe them as cached parsed IR.


Framework-specific adapters are maintained by consuming projects. The generic
bootstrap must work without a Gandr checkout; Gandr's maintained adapter is
in its own packages/cli/ftlc/gandr directory. Preserve historical measurements
and the separately archived old prototype. core_manifest.py exports verified
retained native core objects for explicit consumer builds; it does not fetch
sources, rebuild the core or rewrite its compiler receipts.
