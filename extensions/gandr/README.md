# Gandr native extension

Source-linked experiment in the parent ftlc-goose project. No separate project
copy, Git repository, production toolchain switch or release is implied.

## Use the qualified native path

```sh
./extensions/gandr/gandr-native build path/to/App.gsx -o path/to/server
./extensions/gandr/gandr-native check path/to/App.gsx
```

The extension compiles canonical Gandr Goose source into its frontend. Generated
Goose modules and application C stay in memory, then the parent's shared Goose
and FTLC compiler core builds the actual native application host. The selected
core closure contains 66 C source inputs: libuv, Brotli encoder, standalone
Goose gzip/zlib runtime, its CRC/DEFLATE shims and Gandr transport/pico.
There is no external C compiler requirement for this qualified consumer path.

`FTLC_GANDR_CLIENT_OUT=DIR` explicitly exports generated client/model sources
for the separate pinned browser Wasm backend. It does not embed that backend.
`FTLC_GANDR_RESOURCE_CACHE=DIR` selects the versioned source cache; otherwise
XDG/HOME defaults apply. Bundled dependency source files are materialized and
validated; generated application C and builtin Goose library sources are not.
`FTLC_GOOSE_TRACE=1` reports the handoff and source counts.

## Maintainer inputs and evidence

The canonical framework/compiler source is `/home/toby/dev/gandr`.
`compiler/entry.goose` is the small embedding entry; compiler modules otherwise
come directly from that canonical source. `bundle_sources.py` packages the
explicit framework/runtime/native source closure. `resource-manifest.json`
records paths/hashes, and `bundled-link-command.json` records the successful
compiler link. The bootstrap uses the parent's `frontend/compiler_api.o`, Goose
frontend objects and FTLC backend object, plus this extension's frontend and
resource objects. Keep generated C/header/object files as bootstrap outputs.

The existing focused check is:

```sh
python3 extensions/gandr/check.py
```

This is contributor orchestration, not a delivered compiler dependency. Run it
only after relevant changes. It uses reserved port 5589, stops its owned server,
and prepares browser assets with the existing separate Goose-to-Wasm tool.
It does not execute a browser or rebuild the website.

`proof-packaged/qualification.json` records a relocated compiler building with
`PATH=/no-external-tools`, original source-located rejection/output preservation,
real SSR/health and independently decoded gzip, Brotli and HTTP deflate replies.
`base-check.log` records the unchanged standalone Goose proof after extraction
of the shared core. Failed earlier attempts remain in their original logs.

## Bounds

This proves one synchronous GSX application/core host, not all GSX profiles,
site routing, the complete website or an SDK release. Browser compilation is
separate. Optional SQLite passes a direct source-only compatibility control in
`native/sqlite/`, but is not bundled into this compiler path. Optional libsodium
auth remains unqualified. Baseline binaries retain bootstrap `-O0`; the
`optimized/` tools use `-O2` compiler implementations. Opt-in FTLC result and
function caching is qualified for the selected native fixtures below; browser
and full-site build performance remain unmeasured.

The compiler stages and selected native dependencies come from source; the
compiler bootstrap still links system C/C++ support archives. Do not claim
every byte is rebuilt from source or arbitrary binary libraries are supported.
Preserve upstream licenses and source pins under the native subdirectories.

The parent compiler's later input-identity/function-cache checkpoint is qualified
for standalone Goose only. The later native-build measurement relinked this extension to the same shared
cache-enabled core and now qualifies cold/unchanged/edited native server builds.
See ../../benchmarks/native-build/README.md. That remains a selected native
fixture, with no browser or full-site cache claim.

An optimized build is now available at ../../optimized/gandr-native, with the
same source bundle and application compilation flags. See the parent optimized
qualification for the measured three-case comparison and safety checks.

The parent optimized bootstrap now reuses unchanged objects/links by content
and compiler dependency identity, so extension-only edits do not rebuild the
FTLC backend. The original Goose/GCC native-stage comparison is documented in
../../benchmarks/legacy-workflow/README.md. FTLC's current -c objects retain
source rather than parsed IR; stable dependency parse reuse is still deferred.
