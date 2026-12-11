# Third-Party Notices

Product: **VentusGen**
Version: 0.1.0
License of this product: Apache License 2.0 (see [LICENSE](LICENSE.md))

This file lists the third-party components that are compiled into, or whose
algorithms are translated into, this product. Full license texts live in
`LICENSES/`.

## 1. Compiled-in libraries

| Component | Version (target pin) | License | Upstream |
|---|---|---|---|
| Eigen | 5.0.1 | MPL-2.0 | https://gitlab.com/libeigen/eigen |
| {fmt} | 12.2.0 | MIT | https://github.com/fmtlib/fmt |
| toml++ | 3.4.0 | MIT | https://github.com/marzer/tomlplusplus |
| magic_enum | 0.9.8 | MIT | https://github.com/Neargye/magic_enum |
| pocketfft | vendored snapshot (commit `4d865cb`) | BSD-3-Clause | https://gitlab.mpcdf.mpg.de/mtr/pocketfft (mirror: https://github.com/mreineck/pocketfft) |
| ExprTk (optional, `ENABLE_UEXPR=OFF` by default) | 2024 snapshot | MIT | https://github.com/ArashPartow/exprtk |

License texts (all under `LICENSES/`):

| File | Applies to |
|---|---|
| `Apache2.0.txt` | this product (identical to `LICENSE` at the repository root) |
| `MPL2.txt` | Eigen (MPL-2.0) |
| `MIT.txt` | generic MIT text, used by the per-component MIT files below |
| `MIT-fmt.txt` | {fmt} (MIT + optional exception) |
| `MIT-magic_enum.txt` | magic_enum |
| `MIT-toml++.txt` | toml++ |
| `MIT-exprtk.txt` | ExprTk (only when built with `ENABLE_UEXPR=ON`) |
| `MIT-Mann.rs.txt` | Mann.rs (MANN model) |
| `MIT-rand_distr.txt` | rand_distr (ziggurat implementation) |
| `BSD-3-Clause-pocketfft.txt` | pocketfft |

## 2. Reference implementation and translated algorithms

| Source | Version / scope | License | Notes |
|---|---|---|---|
| TurbSim (NREL / NLR, distributed within [OpenFAST](https://github.com/OpenFAST/openfast)) | Fortran reference sources used for behavioral equivalence | Apache-2.0 | Parts of the implementation were translated or adapted from the TurbSim Fortran sources, including the RANLUX generator, the output writers, the grid construction, and parts of the spectral, coherence and profile computations; the empirical coefficients used by the spectrum models are taken from TurbSim. Copyright (c) NLR (formerly NREL). See `NOTICE`. |
| [Mann.rs](https://github.com/jaimeliew1/Mann.rs) (PyPI package `mannrs` 2.0.0) | MANN model, ported with modifications | MIT | The C++ MANN implementation is a port of Mann.rs with modifications; no mannrs output files are redistributed with this product. See `LICENSES/MIT-Mann.rs.txt`. |
| rand_distr (Rust crate) | 0.4.3 (ziggurat tables and sampling structure) | MIT | `src/rng/ziggurat.h` transcribes the ziggurat tables. See `LICENSES/MIT-rand_distr.txt`. |
