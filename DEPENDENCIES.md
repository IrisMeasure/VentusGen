# Dependencies

VentusGen depends on six header-only libraries: Eigen, toml++, {fmt},
magic_enum, pocketfft and (optionally) ExprTk. No upstream CMake project is
executed: the sources are either taken from `third_party/` or downloaded, and
exposed through the single `ventusgen_deps` interface target.

## Resolution order

`cmake/Dependencies.cmake` resolves every dependency the same way:

1. if a bundled copy exists under `third_party/`, use it (**no network**);
2. otherwise fetch the pinned revision listed below.

```pwsh
-DVENTUSGEN_BUNDLED_DEPS=AUTO   # default: bundled if present, else fetch
-DVENTUSGEN_BUNDLED_DEPS=OFF    # always fetch (reproduces a clean clone)
-DVENTUSGEN_BUNDLED_DEPS=ON     # require bundled copies, fail if missing
```

`third_party/` (except `pocketfft_hdronly.h`) is not tracked by git, so a fresh
clone always takes the fetch path. The bundled copies are a developer
convenience for offline builds.

`VENTUSGEN_BUNDLED_DEPS` applies only to dependencies that have a fetch path
(Eigen, toml++, {fmt}, magic_enum, and ExprTk when enabled). pocketfft has no
fetch path: it is always taken from `third_party/pocketfft_hdronly.h`, whatever
the setting.

## Pinned versions

| Library | Version / tag | Commit (as recorded) | Upstream | License | Include root |
|---|---|---|---|---|---|
| Eigen | `5.0.1` | `bc3b3987` | https://gitlab.com/libeigen/eigen | MPL-2.0 | `<repo>/` (`<Eigen/Core>`) |
| toml++ | `v3.5.1` | `efd80e0` | https://github.com/marzer/tomlplusplus | MIT | `<repo>/include` (`<toml++/toml.hpp>`) |
| {fmt} | `12.2.0` | `1be298e` | https://github.com/fmtlib/fmt | MIT | `<repo>/include` (`<fmt/format.h>`) |
| magic_enum | `v0.9.8` | `1384769` | https://github.com/Neargye/magic_enum | MIT | `<repo>/include` (`<magic_enum/magic_enum.hpp>`) |
| pocketfft | vendored snapshot | see blob below | https://gitlab.mpcdf.mpg.de/mtr/pocketfft (mirror: https://github.com/mreineck/pocketfft) | BSD-3-Clause | `third_party/` (`<pocketfft_hdronly.h>`) |
| ExprTk | opt-in, requires `-DVENTUSGEN_EXPRTK_TAG` | - | https://github.com/ArashPartow/exprtk | MIT | `<repo>/` (`<exprtk.hpp>`) |

The commit column records the abbreviated hashes used when the pins were chosen;
the version/tag column is what the build fetches. The abbreviated hashes are for
provenance only and are not used by the build.

## pocketfft (vendored)

| Field | Value |
|---|---|
| File | `third_party/pocketfft_hdronly.h` |
| Upstream blob SHA-1 | `d28c28b589126574505a660b9c7f624775cf4367` (GitHub API `sha`) |
| Local changes | none: content matches upstream blob `d28c28b…` (Git normalizes line endings) |

File size and SHA-256 are intentionally not recorded: both depend on line endings
(CRLF vs LF) and checkout settings. Use the upstream Git blob hash for provenance.

It is vendored because it is a single header with no upstream CMake
project. Keeping the snapshot in the tree means a source checkout resolves this
dependency without fetching anything, and the content compiled is the content
in the release tag. `POCKETFFT_NO_EXCEPTIONS` is defined globally, so its error
path prints to stderr and calls `std::abort()` instead of throwing.

## ExprTk (optional, `ENABLE_UEXPR=OFF` by default)

ExprTk has no tagged releases and no version header, so it is only downloaded
when `ENABLE_UEXPR=ON`, and an explicit revision must be supplied:

```pwsh
cmake -DENABLE_UEXPR=ON -DVENTUSGEN_EXPRTK_TAG=<commit-sha> ...
```

Its single header lives at the repository root (`exprtk.hpp`); the many `.cpp`
files in that repository are test programs and are not compiled here.

The option is experimental and undocumented: no release preset enables it,
it is not covered by the test suite, and the feature has no reference page.

## Offline / restricted builds

Point any dependency at a local checkout instead of the network:

```pwsh
cmake -DFETCHCONTENT_SOURCE_DIR_EIGEN=D:/deps/eigen -DFETCHCONTENT_SOURCE_DIR_FMT=D:/deps/fmt -DFETCHCONTENT_FULLY_DISCONNECTED=ON ...
```

The `<NAME>` parts are `EIGEN`, `TOMLPLUSPLUS`, `FMT`, `MAGIC_ENUM`, `EXPRTK`.

## Numerics

Switching a dependency to a different revision can change results at the
float32 rounding level. The pins above are the current ones (v0.1.0 shipped
toml++ 3.4.0; the current line uses 3.5.1); after changing any of them, rebuild
and re-run the test suite
(`tests/run_tests.py`, see `tests/README.md`) before publishing.
