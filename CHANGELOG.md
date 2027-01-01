# Changelog

All notable changes to VentusGen are documented in this file.

The format follows Keep a Changelog, and the project uses Semantic Versioning.

## [0.2.1] - 2027-01-01

### Fixed

- `WindProfileType = "API"` now uses the TurbSim mean wind profile
  `U(z) = URef * (1 + 0.0573*sqrt(1 + 0.15*URef)*ln(z/RefHt))`. The previous
  expression omitted the leading `1.0 +`, giving `U(RefHt) = 0`; with
  `TurbModel = "API"` it also made `u10 = 0`, so the API u-component spectrum
  and coherence degenerated. Both the scalar and vector profile evaluations
  are fixed.

## [0.2.0] - 2026-12-15

### Added

- `ExtendedMethod` (`"none"` / `"SparseLLT"`, default `"none"`), `SparseTol` and
  `SparseDensity` in `["VentusGen Options"]`: optional sparse Cholesky factorization
  (CPU only); `SparseTol = 0` is bit-identical to the dense path, and a CUDA build
  ignores the three keys and warns. Measured 0.86× dense wall time on 37×37 / 660 s
  `IECKAI` with 8 threads.
- Analytic identity short-circuit of the coherence matrix for every spectral model.
- `tools/bts_report.py` (1.3.0): `--max-ms` / `--max-rms-ms` physical acceptance in m/s.

### Changed

- Input contract: keys with a neutral default and the six optional tables may be omitted;
  `-g` still writes every key. The full default table is in `docs/input_reference.md`.
- Dependency: toml++ 3.4.0 → 3.5.1 (upstream `efd80e0`); malformed table headers are now
  a parse error in every build.

### Fixed

- Non-IEC models no longer require `IECstandard` or `IEC_WindType`; decks that omitted
  either could crash during input handling.
- `API` enforces the three TurbSim 5.0.0 constraints on the IEC keys.
- `WindProfileType = "USR"` requires `RefHt` only for the models that consume the
  profile reference speed.
- Non-IEC models with `WrADHH = true` no longer crash before writing any file when
  `IECstandard` or `IEC_WindType` is absent.
- `tools/bts_report.py`: `--max-lsb N` now really accepts up to `N` LSB; `--strict` keeps that
  strong rule.

## [0.1.0] - 2026-12-11

First public release.

### Added

- Command line program `VentusGen` with a native TOML input format and legacy
  TurbSim `.inp` input; `-g` converts a legacy deck to TOML.
- Turbulence models: `NONE`, `IECKAI`, `IECVKM`, `NWTCUP`, `SMOOTH`, `WF_UPW`,
  `WF_07D`, `WF_14D`, `API`, `USRINP`, and `MANN` (experimental; ported from
  Mann.rs 2.0.0 with substantial modifications, not numerically equivalent).
- IEC 61400-1 turbulence types `NTM`, `ETM`, `EWM` (1-year and 50-year) and wind
  classes A, B, C plus numeric turbulence intensities; IEC standard 1
  (including edition 2), 2 and 3.
- Mean wind profiles: `PL`, `LOG`, `IEC`, `API`, `USR`, `UNIFORM` and `DEFAULT`.
- Spatial coherence (`SCMod1/2/3`, `InCDec`, `CohExp`) and Reynolds stress
  (`PC_UW`, `PC_UV`, `PC_VW`) parameters.
- Outputs: `.bts`, `.wnd`, `.hawc`, `.hh`, `.dat`, `.bin`, `.twr` and
  `.u/.v/.w`, selected by the `Wr*` switches.
- Multi-threaded CPU execution through `Parallelism`; `Parallelism = 0` uses all
  logical cores.
- Optional CUDA backend (cuFFT, cuSOLVER) for the CPSD path, with `PHILOX` on
  the device.
- Random number generators: `RANLUX` (TurbSim-compatible) and `XOSHIRO256PP` on
  the CPU; `RandSeed` accepts the full signed 64-bit range.
- Double precision CPU build (`USE_DOUBLE=ON`, seven `*-double` presets) for
  verification work.
- CMake presets for MSVC, clang-cl, AVX-512, CUDA 12.9, CUDA 13.4, macOS
  AppleClang, GNU/Linux CI builds and an ASan/UBSan build.

### Compatibility

- Reference implementation: TurbSim 5.0.0.
- Known numerical divergences [ND-01 to ND-05](docs/known_divergences/numerical.md) and functional
  divergences [FD-01 to FD-20](docs/known_divergences/functional.md) are documented in
  [`docs/known_divergences/`](docs/known_divergences/).

### Known limitations

- Prebuilt binaries are Windows x64 only. macOS source builds require Xcode 26 /
  AppleClang 21 or newer. Linux is not a release platform: no Linux binaries are
  published, and no long-duration end-to-end validation is performed on Linux.
  The code builds and the test suite runs in CI on Linux with clang and GCC.
- Release binaries are single precision. Double precision is a CPU-only source
  build and cannot be combined with CUDA.
- `MANN` is experimental and only supports the regular grid: `NumGrid_Y` must
  be odd, `HubHt` must coincide with a regular grid height, and extra tower
  points are not supported (the run stops with a fatal error).
