# Original Goose/GCC versus combined FTLC

Three user-confirmed-idle samples per native workload/case. This is a native-stage comparison, not complete `gandr build` or website timing.

| Case | Goose/GCC seconds | FTLC seconds | Ratio |
| --- | ---: | ---: | ---: |
| formatter cold | 2.412 | 0.182 | 13.3x |
| formatter unchanged | 1.327 | 0.044 | 30.4x |
| formatter edit | 1.311 | 0.094 | 13.9x |
| server cold | 5.027 | 1.348 | 3.7x |
| server unchanged | 0.383 | 0.040 | 9.5x |
| server edit | 1.368 | 0.777 | 1.8x |

The server adapter imports the actual canonical CLI and reuses its cache/staging/input-fence and gzip helpers. It omits browser compilation, CLI configuration parsing and asset publication. Unchanged original server builds have GSX/native cache hits and zero GCC calls; edited builds reuse runtime, transport and gzip, invoking GCC once.

The formatter uses ordinary upstream Goose build with its runtime object cache. It still compiles the program on unchanged invocation; FTLC also has a whole-result cache. Therefore the unchanged formatter ratio includes different caching policies.

Generated checks remain enabled on both sides. GCC wrapper appends -O3 -g0 -march=x86-64 after Goose debug flags; FTLC uses -O3 -march=x86-64. Wrapper process/logging overhead is included. Compiler/bootstrap costs are excluded. OS caches are not dropped; one CPU affinity is used without isolation.

Original native host uses shared system libuv, dynamic Brotli and a cached separate Goose gzip module. FTLC builds its bundled dependency sources into the static server. This measures current usable workflows, not identical C/link inputs or generated-program runtime performance.

Functional checks outside timed intervals: formatter output/help edits, both pipelines cold/edited HTTP health and SSR values 4/6, unchanged artifact hashes, changed edit hashes, actual cache/invocation counts. The owned 5589 listener is stopped. No browser, full suite, SDK replacement or website rebuild.

Report: `/home/toby/dev/ftlc-goose/benchmarks/legacy-workflow/runs/20261229T075036.190158Z/report.json`
SHA-256: `b7a9f268fccd5a01ba296bf5a661e4ee159b276c751ef7619079fe0f6c31a60d`

`qualification.json` records tool/source/runner hashes. Run logs retain exact compiler commands, flags, environments, GCC invocation logs and linkage checks. Failed import-probe preparation logs are retained separately; the timed run passed without retries.

Reproduce only with a fresh quiet-machine confirmation:

    python3 compare.py --quiet-machine
