# VentusGen

VentusGen is a C++20 reimplementation of the [TurbSim](https://github.com/OpenFAST/openfast)
stochastic wind turbulence simulator (TurbSim is part of OpenFAST). It generates
three-component turbulent wind fields for wind turbine
and wind farm load simulations and writes TurbSim-compatible full-field files
(`.bts`), together with the usual AeroDyn, BLADED, HAWC2 and hub-height outputs.

VentusGen is developed by IrisMeasure. It is an independent reimplementation,
not an NREL product; see [NOTICE](NOTICE) for the attribution to NREL/NLR
TurbSim.

## Features

- **TurbSim compatibility as the primary goal.** The IEC 61400-1 turbulence
  models, the same input semantics and the same output file formats, with every
  known difference documented
  ([docs/known_divergences/numerical.md](docs/known_divergences/numerical.md)).
- **The IEC 61400-1 Mann model**, which TurbSim does not provide (experimental).
- **Native TOML and legacy input.** Readable TOML decks for new work, plus direct
  reading of TurbSim `.inp` files and `-g` conversion to TOML.
- **Self-contained Windows binaries.** The C/C++ runtime is linked statically,
  so the CPU zips need no installer. AVX2 and AVX-512 builds are provided.
- **Deterministic parallel execution.** `Parallelism` sets CPU threads or CUDA
  streams, and the tested thread and stream counts produce bit-identical fields
  for the same deck and seed.
- **Optional GPU acceleration.** CUDA 12.9 and CUDA 13.4 source builds use cuFFT
  and cuSOLVER; the CPU builds have no GPU dependency.
- **Double precision when needed.** CPU-only `*-double` presets for verification
  work, with the same command line and input format.
- **Verification tooling included.** A standard-library-only test suite and
  `tools/bts_report.py` for comparing two `.bts` files component by component.

## Performance

On a Windows development machine (AMD Zen 5, 32 logical cores; RTX 4090), the
measurements compared VentusGen v0.1.0 with the official TurbSim 4.1.2 and 5.0.0
Windows builds and with a self-built OpenMP TurbSim 5.0.0 build (Intel oneAPI 2025.0.4).
For a 49x49 / 120 s IECKAI NTM-B case, three runs per point, averaged:

| Build | wall time |
|---|---:|
| TurbSim 4.1.2 | 65.2 s |
| TurbSim 5.0.0 | 100.2 s |
| TurbSim 5.0.0-6e10343a (1 thread) | 66.5 s |
| TurbSim 5.0.0-6e10343a (8 threads) | 15.5 s |
| TurbSim 5.0.0-6e10343a (16 threads) | 14.0 s |
| VentusGen v0.1.0 (1 thread) | 59.3 s |
| VentusGen v0.1.0 (8 threads) | 11.2 s |
| VentusGen v0.1.0 (16 threads) | 9.6 s |
| VentusGen v0.1.0 (CUDA 13.4, one stream) | 2.1 s |
| VentusGen v0.1.0 (CUDA 13.4, four streams) | 1.6 s |

In this case, with 16 threads (the physical core count), VentusGen was 1.45x
faster than the 16-thread TurbSim build; with 8 threads it was 1.38x faster. The
CUDA builds were faster still: 4 streams took 1.6 s and 1 stream 2.1 s at
49x49, or 5.8x and 4.5x faster than VentusGen's 16-thread CPU build.
Single-threaded, VentusGen was 1.12x faster than the self-built 2025.0.4 build,
1.10x faster than TurbSim 4.1.2, and 1.69x faster than TurbSim 5.0.0. The
self-built build uses oneAPI 2025.0.4, before the slow `exp()` path observed in
2025.3 and later; the full page also lists a 2026.0.0 build and the compiler
details. These are three-run averages on one machine, not a specification. The
full matrix from 9x9 to 49x49, build details, measurement method and caveats are
in [docs/benchmarks.md](docs/benchmarks.md).

## Compatibility with TurbSim

VentusGen is an independent reimplementation of [TurbSim](https://github.com/OpenFAST/openfast).
The project respects TurbSim and its developers at NREL/NLR, and for the models that TurbSim
implements, numerical equivalence with TurbSim is a primary goal. The
differences that remain at 0.2.0 are documented in the
[divergence index](#divergence-index) below, with their impact and workarounds.

**For models with height-varying spectra (NWTCUP, SMOOTH, WF_UPW, WF_07D,
WF_14D, API), pay attention to
[ND-03](docs/known_divergences/numerical.md#nd-03-coherence-scaling-for-height-varying-spectra).**

Numerical equivalence is measured the same way, on the quantized int16 values
in `.bts`, where 1 LSB is one step of the integer scale. For models whose
spectra do not vary with height (IECKAI, IECVKM, NONE), the differences against
stock TurbSim 5.0.0 in the 0.1.0 checks are generally within 1 LSB. Models with
height-varying spectra differ (ND-03) and are not pointwise
equivalents of unpatched TurbSim; compare them with the ND-03 alignment or with
physical and statistical criteria. This is an empirical result for the tested
cases, not a guarantee: a small number of values, or a few configurations, may
exceed 1 LSB.

The reference implementation is TurbSim 5.0.0. The complete lists are in the
[divergence index](#divergence-index) below, with the sources in
[docs/known_divergences/numerical.md](docs/known_divergences/numerical.md) and
[docs/known_divergences/functional.md](docs/known_divergences/functional.md).

## Status

Version **0.2.0** is the current release.

| Item | 0.2.0 |
|---|---|
| Prebuilt binaries | Windows x64 only |
| Release precision | single precision (float32) |
| macOS | supported as a source build (Xcode 26 / AppleClang 21 or newer) |
| Linux | not a release platform: no binaries; CI builds/tests with clang/GCC; no long end-to-end validation |
| CUDA | optional; CUDA 12.9 and 13.4 source builds (no prebuilt asset) |
| Input formats | native TOML and legacy TurbSim `.inp` |

## Quick start (Windows)

Download the zip that matches your machine:

| Zip | When to use it |
|---|---|
| `VentusGen-0.2.0-win64-clang-cl-avx2.zip` | Recommended default |
| `VentusGen-0.2.0-win64-clang-cl-avx512.zip` | AVX-512 CPUs only (Zen 4/5, Ice Lake or newer, Sapphire Rapids) |
| `VentusGen-0.2.0-win64-msvc-avx2.zip` | Conservative fallback |

CUDA 12.9 and 13.4 builds are source-only: build them with the `win-msvc-cuda12` or
`win-msvc-cuda134` preset.

Unzip anywhere and run (the zip contains `VentusGen.exe`, the legal files and
`docs/input_reference.md`; input decks are in `examples/` in the source
repository):

```pwsh
.\VentusGen.exe input.toml
```

Input decks are in `examples/` in the source repository; copy one next to the
exe or pass its path. Output files are written next to the input deck, with the
deck's base name. The GitHub release page shows a SHA-256 digest next to every
asset; compare it with the downloaded zip:

```pwsh
certutil -hashfile .\VentusGen-0.2.0-win64-clang-cl-avx2.zip sha256
```

`certutil` prints lower-case hex and some Windows versions insert spaces between
bytes; compare ignoring case and spaces.

## Command line

```
VentusGen.exe [options] [input-file]

  input-file             Input deck: .toml (native) or .inp (legacy TurbSim).
                         When omitted, the first of VentusGen.toml, TurbSim.toml,
                         VentusGen.inp, TurbSim.inp in the current directory is used.

  -g, --generate-toml    Write the converted .toml next to the input file, then run.
  -h, --help             Print help and exit.
  -V, --version          Print version and build information and exit.
```

Exit status: `0` on success, `1` on usage error, invalid input or runtime failure.
Errors are printed to stderr as a `Fatal:` block.

To convert a legacy deck to TOML, add `-g`. The converted file is written next
to the input, and the run then continues as usual:

```pwsh
.\VentusGen.exe examples\legacy_ieckai.inp -g
```

## Input decks

A deck is a TOML file with up to nine tables: three are required and the six
optional ones may be omitted. Every key is described in
[docs/input_reference.md](docs/input_reference.md). `examples/VentusGen.toml` is
the complete starting point, `examples/VentusGen-minimal.toml` is the same case
with every default-valued key removed, and `examples/README.md` documents the
user spectrum, user profile and Mann examples.

Three semantics are worth knowing before editing a deck:

- `pRNG` has no default and must be `RANLUX` or `XOSHIRO256PP` (case-insensitive).
  `PHILOX` is accepted only by CUDA builds; CPU builds reject it with a `Fatal:`
  message.
- `Parallelism = 0` means automatic: all logical cores on the CPU path, four
  streams on the CUDA path. A positive value sets the thread or stream count;
  omitting the key means `1`.
- A missing key takes its documented default; a key without a default is an
  error. Unknown keys inside a known table are reported and ignored.

## Outputs

Output files are controlled by the `Wr*` switches in `["Runtime Options"]`. In
the table, `<name>` is the input deck's base name:

| File | Switch | Content |
|---|---|---|
| `<name>.bts` | `WrADFF` | TurbSim/AeroDyn full-field time series (int16, scaled) |
| `<name>.wnd` | `WrBLFF` | BLADED full-field time series |
| `<name>.hawc` | `WrHAWCFF` | HAWC2 full-field time series |
| `<name>.hh` | `WrADHH` | AeroDyn hub-height time series |
| `<name>.dat` | `WrFHHTP` | Formatted hub-height turbulence parameters |
| `<name>.bin` | `WrBHHTP` | Binary hub-height turbulence parameters |
| `<name>.twr` | `WrADTWR` | Tower time series (0 bytes when no tower point is visible) |
| `<name>.u/.v/.w` | `WrFMTFF` | Formatted full-field components |

## Precision

Release binaries are **single precision only** (`float32`).

Double precision is available as a **CPU-only source build** for verification
work: configure with `USE_DOUBLE=ON` or use one of the seven `*-double` presets
(`win-msvc-double`, `win-clang-cl-double`, `win-clang-cl-avx512-double`,
`gnu-linux-clang-double`, `gnu-linux-gcc-double`, `mac-clang-double`,
`mac-appleclang-double`). No double precision binary is published, and
`USE_DOUBLE=ON` together with `ENABLE_CUDA=ON` is rejected at configure time,
because the CUDA backend is single precision throughout in this release.

## CUDA builds

CUDA builds are optional source builds of the same program. Each requires:

- an NVIDIA GPU and a driver matching the CUDA version;
- the **CUDA Runtime + cuFFT + cuSOLVER** components of that CUDA version
  (CUDA 12.9 for the 12.9 zip, CUDA 13.4 for the 13.4 zip).

The full CUDA Toolkit is not required, but the DLLs must match the zip: do not
mix CUDA 12.9 and CUDA 13.4 components. **No NVIDIA binaries are bundled** with
VentusGen. If a required DLL is missing, Windows reports a loader error at
startup; install the matching CUDA components or use a CPU build. The CPU builds
have no CUDA dependency.

## Building from source

### Requirements

- 64-bit toolchain (32-bit builds are rejected at configure time).
- CMake **3.25** or newer, Ninja.
- A C++20 compiler and a C++20 standard library. The sources use C++20 language
  and library features such as `std::jthread`, `std::span` and floating-point
  `std::from_chars`; older language modes are not supported.
- Network access at configure time for the pinned dependencies, unless you use
  bundled or pre-fetched sources (see below).

The release binaries and CI jobs are built with the compilers below. Other C++20
toolchains may work, but these are the tested ones:

| Compiler | Used for |
|---|---|
| MSVC 19.44 (Visual Studio 2022) | Windows CUDA 12.9 release build, Windows CI |
| MSVC 19.52 (Visual Studio 2026) | Windows release builds, Windows CI |
| clang-cl 22.1.3 (LLVM 22) | Windows release builds, Windows CI |
| clang 20.1.8 | Linux CI |
| GCC 13 (Ubuntu 24.04) | Linux CI |
| AppleClang 21 (Xcode 26) | macOS CI |
| clang 22 and 23 | macOS source builds |
| GCC 16 | macOS source builds |

Two notes on Windows: the clang-cl builds take the MSVC toolchain and Windows SDK
from an x64 developer environment, and the MSVC standard library requires Clang
22 or newer when driven through clang-cl (older versions fail with the STL1000
static assertion). On macOS the source builds and checks use AppleClang 21
(Xcode 26), LLVM/clang 22 and 23, and GCC 16; older `macos-15` toolchains lack
the C++20 library features the code uses.

### Dependencies

Eigen 5.0.1, toml++ 3.5.1, {fmt} 12.2.0, magic_enum 0.9.8 and a vendored
pocketfft snapshot. They are resolved by `cmake/Dependencies.cmake`; no upstream
CMake project is executed. See [DEPENDENCIES.md](DEPENDENCIES.md) for the pins.

A fresh clone fetches the dependencies. For an offline or restricted build,
point CMake at local checkouts and disable fetching:

```pwsh
cmake -DFETCHCONTENT_SOURCE_DIR_EIGEN=D:/deps/eigen -DFETCHCONTENT_SOURCE_DIR_FMT=D:/deps/fmt -DFETCHCONTENT_FULLY_DISCONNECTED=ON ...
```

### Windows

Run the build from an x64 developer environment. The MSVC presets need the
Visual Studio environment (`vcvars64`); the clang-cl presets need `clang-cl` on
`PATH`, which normally means the same developer environment.

```pwsh
cmake --preset win-msvc
cmake --build cmake-build-win-msvc -j
```

Other presets:

| Preset | Build directory | Notes |
|---|---|---|
| `win-msvc` | `cmake-build-win-msvc` | MSVC, AVX2 |
| `win-clang-cl` | `cmake-build-win-clang-cl` | clang-cl, AVX2 (recommended) |
| `win-clang-cl-avx512` | `cmake-build-win-clang-cl-avx512` | AVX-512 F/DQ/BW/VL CPU required |
| `win-msvc-cuda12` | `cmake-build-cuda12` | CUDA 12.9 in `CUDA_PATH_V12_9`, VS 2022 |
| `win-msvc-cuda134` | `cmake-build-cuda134` | CUDA 13.4 in `CUDA_PATH_V13_4`, VS 2026 |

The CUDA presets compile a fixed SM list
(`75;80;86;89;90;100;120`) and do not need a GPU to build.

### macOS

```pwsh
cmake --preset mac-appleclang
cmake --build cmake-build-mac-appleclang -j
```

The macOS presets use Apple Accelerate for BLAS. `mac-clang` uses the `clang++`
on `PATH` instead. LLVM/clang 22 and 23 and GCC 16 were also built and checked on
macOS; GCC 16 needs a manual configure that points CMake at the GCC binaries,
because there is no GCC preset for macOS.

## Tests

The test suite drives the real executable on small decks and checks exit codes,
output presence, `.bts` headers and basic statistics:

```pwsh
python tests\run_tests.py --exe cmake-build-win-msvc\VentusGen.exe
```

It needs Python 3.12 or newer and the standard library only. A CPU build runs 106
checks; a CUDA build runs 111, because the Philox case is CUDA-only and the
CPU-rejection case is skipped there. See [tests/README.md](tests/README.md).

## Comparing two builds

`tools/bts_report.py` compares two `.bts` fields and writes a self-contained HTML
report with per-component bit-identical counts, 1 LSB counts and physical
differences. It needs Python 3.12 or newer and the standard library only, and it
streams both files in chunks of time steps, so large fields are not loaded into
memory.

```pwsh
python tools\bts_report.py build-a.bts build-b.bts --label-a "clang-cl AVX2" --label-b "clang-cl AVX-512" -o report.html --gate
```

`--gate` applies the acceptance rule used for the 0.1.0 release checks:
`max|delta| <= 1 LSB` and no sample with `|delta| > 1 LSB`, where 1 LSB is one
step of the int16 quantization used by the `.bts` format. It exits with status
`2` when the rule is violated. The rule describes those release checks; it is
not a guarantee that any pair of builds differs by at most 1 LSB on every
input.

## Divergence index

Known numerical divergences are listed in
[docs/known_divergences/numerical.md](docs/known_divergences/numerical.md):

| ID | Subject |
|---|---|
| [ND-01](docs/known_divergences/numerical.md#nd-01-iec-and-log-profiles-below-the-roughness-length) | IEC and LOG profiles below the roughness length |
| [ND-02](docs/known_divergences/numerical.md#nd-02-seed-value-int32_min-with-ranlux) | Seed value INT32_MIN with RANLUX |
| [ND-03](docs/known_divergences/numerical.md#nd-03-coherence-scaling-for-height-varying-spectra) | Coherence scaling for height-varying spectra |
| [ND-04](docs/known_divergences/numerical.md#nd-04-hawc-factor_scaling-for-components-constant-in-time) | `.hawc` `factor_scaling` for components constant in time |
| [ND-05](docs/known_divergences/numerical.md#nd-05-wndtwr-ti-and-hawc-factor_scaling-follow-the-output-frame) | WND/TWR `TI` and HAWC `factor_scaling` at non-zero flow angles |

Known functional divergences are listed in
[docs/known_divergences/functional.md](docs/known_divergences/functional.md):

| ID | Subject |
|---|---|
| [FD-01](docs/known_divergences/functional.md#fd-01-gp_llj) | `GP_LLJ` model |
| [FD-02](docs/known_divergences/functional.md#fd-02-tidal) | `TIDAL` model |
| [FD-03](docs/known_divergences/functional.md#fd-03-river) | `RIVER` model |
| [FD-04](docs/known_divergences/functional.md#fd-04-timesr) | `TIMESR` model |
| [FD-05](docs/known_divergences/functional.md#fd-05-usrvkm) | `USRVKM` model |
| [FD-06](docs/known_divergences/functional.md#fd-06-cts) | `.cts` output |
| [FD-07](docs/known_divergences/functional.md#fd-07-sum) | `.sum` output |
| [FD-08](docs/known_divergences/functional.md#fd-08-ech) | `.ech` output |
| [FD-09](docs/known_divergences/functional.md#fd-09-sidecar-lock-files-and-staging-files) | Sidecar `.lock` and staging files |
| [FD-10](docs/known_divergences/functional.md#fd-10-api-with-scaleiec) | `API` with `ScaleIEC` |
| [FD-11](docs/known_divergences/functional.md#fd-11-unbalanced-quotes-in-inp-string-and-path-fields) | Unbalanced quotes in `.inp` string and path fields |
| [FD-12](docs/known_divergences/functional.md#fd-12-randseed2-replaced-by-prng) | `RandSeed2` replaced by `pRNG` |
| ~~[FD-13](docs/known_divergences/functional.md#fd-13-api-with-iecstandard--3)~~ | `API` with `IECstandard = 3`; rejected since 0.2.0 |
| [FD-14](docs/known_divergences/functional.md#fd-14-mann) | `MANN` model |
| [FD-15](docs/known_divergences/functional.md#fd-15-unclassed-ewm) | Unclassed `EWM` |
| [FD-16](docs/known_divergences/functional.md#fd-16-xoshiro256pp) | `XOSHIRO256pp` |
| [FD-17](docs/known_divergences/functional.md#fd-17-parallelism) | `Parallelism` |
| [FD-18](docs/known_divergences/functional.md#fd-18-toml-input) | TOML input |
| [FD-19](docs/known_divergences/functional.md#fd-19-uniform) | `UNIFORM` profile |
| [FD-20](docs/known_divergences/functional.md#fd-20-64-bit-randseed) | 64-bit `RandSeed` |
| [FD-21](docs/known_divergences/functional.md#fd-21-extendedmethod) | `ExtendedMethod` (factorization options) |
| [FD-22](docs/known_divergences/functional.md#fd-22-noisemode) | `NoiseMode` |

`MANN` implements the IEC 61400-1 Mann model, which TurbSim does not provide
([FD-14](docs/known_divergences/functional.md#fd-14-mann)). The implementation is ported from
[Mann.rs 2.0.0](https://github.com/jaimeliew1/Mann.rs) (MIT) with substantial
modifications to the grid, RNG seeding, FFT scaling and low-wavenumber
quadrature. It is not numerically equivalent to Mann.rs and no equivalence is
claimed. `MANN` is experimental and only supports the regular grid:
it requires an odd `NumGrid_Y` with `HubHt` on a regular grid height and does
not support extra tower points (the run stops with a fatal error). Attribution
is recorded in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Documentation

- [docs/input_reference.md](docs/input_reference.md): every input key.
- [docs/benchmarks.md](docs/benchmarks.md): measured performance.
- [examples/README.md](examples/README.md): runnable examples.
- [tests/README.md](tests/README.md): test suite.
- [DEPENDENCIES.md](DEPENDENCIES.md): dependency pins and offline builds.
- [CHANGELOG.md](CHANGELOG.md): changes in this release.

## Feedback

If you find a functional or numerical problem, or have a suggestion, please
open an issue or a pull request in the
[VentusGen repository](https://github.com/IrisMeasure/VentusGen). For a
numerical report, please include the input deck, the output of
`VentusGen.exe --version`, and the observed and expected values.

## License

VentusGen is licensed under the Apache License, Version 2.0; see
[LICENSE](LICENSE). Copyright 2026 IrisMeasure.

Parts of VentusGen are derived from the NREL/NLR
[TurbSim](https://github.com/OpenFAST/openfast) codebase, which is distributed
under the Apache License, Version 2.0; see [NOTICE](NOTICE). The Mann turbulence
model is ported from [Mann.rs](https://github.com/jaimeliew1/Mann.rs) (MIT) with
modifications. Third-party
components and their licenses are listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), with the full texts in
[LICENSES/](LICENSES/).
