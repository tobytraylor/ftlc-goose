# Source and license provenance

This project combines source from Goose, FTLC, and the Gandr extension. The
original notices remain beside their source trees:

- Goose: `upstream/goose-2026.6/LICENSE` and its vendored notices.
- FTLC: `backend/LICENSE` and the notices retained under `backend/`.
- Gandr native dependencies: notices and source hashes under
  `extensions/gandr/native/`.

The top-level scripts and adapters are project-specific integration code. This
repository is an experimental source-integrated build project, not a modified
upstream Goose or FTLC release. Build outputs, local toolchains, caches and
private machine logs are intentionally excluded by `.gitignore`.

The project-specific integration code is licensed under the Apache License,
Version 2.0; see the top-level `LICENSE`. That license does not replace or
modify the licenses of the retained Goose, FTLC, or other third-party sources.
