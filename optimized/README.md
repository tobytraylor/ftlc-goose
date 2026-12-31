# Optimized experimental compilers

`ftlc-goose` performs Goose -> C -> native; `gandr-native` adds the source-linked
GSX frontend and real native application host. Both compiler implementations
were built with -O2, without LTO, fast-math or assertion-removal flags. Emitted
application flags remain -O3 -march=x86-64. No external C compiler is needed for
the qualified consumer builds; the maintainer bootstrap still requires one.

`build.json` pins all build commands and compiler hashes. `qualification.json`
links the passing measurements and focused checks. Baseline binaries/objects
are retained outside this folder; normal SDK/toolchain selection is unchanged.
`objects/ftlc_memory.o` can be reused for frontend-only relinks. Rebuilding the
compiler is distinct from ordinary application compilation.
