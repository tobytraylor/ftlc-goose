# Native build-cache measurements

The authorized comparison measures the actual Gandr formatter and a small GSX
app linked to the full 66-source native server. Each gets three cold, unchanged
and small-edit sequences. The formatter edit changes one usage string; the GSX
edit changes count 2 to 3. Source fixtures are copied from canonical files and
recorded in fixture-manifest.json. Canonical sources are unchanged.

```sh
python3 benchmarks/native-build/run.py --quiet-machine
```

Requires fresh user confirmation that the machine is otherwise idle. Do not
repeat without a reason. This is native-only: no website, SDK, browser build or
other-framework benchmark is performed. Cold means empty FTLC/resource caches,
without clearing OS page caches. Compiler implementations still use bootstrap
-O0 objects; target code uses -O3 -march=x86-64. Normal cache reuse is enabled,
verification is off, and consumer PATH has no external tools.

GOOSE_BUILD_TIMINGS=1 reports opt-in stage timings without passing FTLC's normal
--time option, which disables caching. FTLC's JSON `optimize` phase includes
optimization plus machine-code generation; its `codegen` label covers final
executable/output writing. Whole-result hits bypass those compiler phases.
Raw phase values and precise labels are retained in the final report.

The passing report is runs/20261229T070200.207206Z/report-finalized.json. All
18 original timings are retained. The first report ended after timings with an
EADDRINUSE final socket-probe failure. The probe now uses SO_REUSEADDR; only the
final HTTP check was rerun. report.json remains unchanged as failure evidence.
The cold server produced derived value 4, and the edited server produced 6;
health/SSR checks passed and the owned 5589 listener stopped. Prior browser
assets only satisfy native startup; browser resumption was not exercised.

qualification.json pins final report, compiler binaries and instrumentation
sources. Exact compiler copies are retained beside the run for later comparison.
No throughput or release-optimized compiler claims are made. See Gandr's
docs/design/ftlc-evaluation.md for the results and interpretation.

## Optimized compiler comparison

The -O2 compiler variant uses the same runner/cases via:

```sh
python3 benchmarks/native-build/run.py --quiet-machine --compiler-dir optimized
```

Its manifest/compiler hashes must match before running. The passing run is
`runs/20261229T072348.611890Z/report.json`; `comparison.json` in that run links
the baseline report and records the six before/after medians and precise native
phase labels. This comparison is from separate runs, not interleaved samples.
Target optimization flags, cache mode and source fixtures were unchanged.
See `../../optimized/qualification.json` for the selected checks and retained
binaries. No additional timing or optimization sweep was performed.
