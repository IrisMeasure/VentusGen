# Known Functional Divergences

This document lists the functional, input and output differences between VentusGen and TurbSim.
Numerical and statistical differences are listed in [numerical.md](numerical.md) under ND
identifiers.

The baseline is TurbSim 5.0.0. The entries below describe what each
implementation supports. They are not defect reports. Removed means that VentusGen does not implement
a feature of TurbSim. Extension means that VentusGen provides a feature that TurbSim does not have.
The validation entries describe inputs that one side accepts and the other rejects. Acceptance is a
rule difference only; it does not by itself establish a validation baseline for the combination.

Entries are grouped by type.

| ID | Type | TurbSim | VentusGen |
|---|---|---|---|
| [FD-01](#fd-01-gp_llj) | Model | `GP_LLJ` | Not implemented |
| [FD-02](#fd-02-tidal) | Model | `TIDAL` | Not implemented |
| [FD-03](#fd-03-river) | Model | `RIVER` | Not implemented |
| [FD-04](#fd-04-timesr) | Model | `TIMESR` | Not implemented |
| [FD-05](#fd-05-usrvkm) | Model | `USRVKM` | Not implemented |
| [FD-06](#fd-06-cts) | Output | `.cts` | Not implemented |
| [FD-07](#fd-07-sum) | Output | `.sum` | Not implemented |
| [FD-08](#fd-08-ech) | Output | `.ech` | Not implemented |
| [FD-09](#fd-09-sidecar-lock-files-and-staging-files) | Output | Writes each target in place; creates no extra files | Dot-prefixed `.lock` sidecars and `*.temp_*` staging files |
| [FD-10](#fd-10-api-with-scaleiec) | Validation | `API` with `ScaleIEC` | Accepted |
| [FD-11](#fd-11-unbalanced-quotes-in-inp-string-and-path-fields) | Validation | Unbalanced quotes | Normalized |
| [FD-12](#fd-12-randseed2-replaced-by-prng) | Validation | `RandSeed2` | `pRNG` key |
| ~~[FD-13](#fd-13-api-with-iecstandard--3)~~ | Validation | `API` with `IECstandard = 3` | Accepted in 0.1.0; rejected since 0.2.0 (resolved) |
| [FD-14](#fd-14-mann) | Extension | No `MANN` | `MANN` |
| [FD-15](#fd-15-unclassed-ewm) | Extension | No unclassed `EWM` | `EWM` with `URef` |
| [FD-16](#fd-16-xoshiro256pp) | Extension | No `XOSHIRO256pp` | `XOSHIRO256pp` |
| [FD-17](#fd-17-parallelism) | Extension | No `Parallelism` key | `Parallelism` |
| [FD-18](#fd-18-toml-input) | Extension | `.inp` only | TOML and `.inp` |
| [FD-19](#fd-19-uniform) | Extension | No `UNIFORM` | `UNIFORM` |
| [FD-20](#fd-20-64-bit-randseed) | Extension | 32-bit `RandSeed1` | Signed 64-bit `RandSeed` |
| [FD-21](#fd-21-extendedmethod) | Extension | No sparse option | `ExtendedMethod` with `SparseTol` / `SparseDensity` |
| [FD-22](#fd-22-noisemode) | Extension | No such key | `NoiseMode` (`"TurbSim"` / `"ExactGaussian"`) |

FD-13 is struck through because it was resolved in 0.2.0 (`API` now rejects `IECstandard` 3 at input
validation, like TurbSim). Resolved entries keep their number so that the later identifiers do not move.

## Models

### FD-01 `GP_LLJ`

**TurbSim.** Supports the `GP_LLJ` turbulence model.

**VentusGen.** Does not implement `GP_LLJ`.

**Impact.** Input decks that use `GP_LLJ` must be rebuilt with a supported model.

**Release note.** `GP_LLJ` is not implemented in VentusGen.

### FD-02 `TIDAL`

**TurbSim.** Supports the `TIDAL` turbulence model.

**VentusGen.** Does not implement `TIDAL`.

**Impact.** Input decks that use `TIDAL` must be rebuilt with a supported model.

**Release note.** `TIDAL` is not implemented in VentusGen.

### FD-03 `RIVER`

**TurbSim.** Supports the `RIVER` turbulence model.

**VentusGen.** Does not implement `RIVER`.

**Impact.** Input decks that use `RIVER` must be rebuilt with a supported model.

**Release note.** `RIVER` is not implemented in VentusGen.

### FD-04 `TIMESR`

**TurbSim.** Supports `TIMESR`, which takes a user supplied time series as input.

**VentusGen.** Does not implement `TIMESR`.

**Impact.** Input decks that use `TIMESR` must be rebuilt or driven from a different input path.

**Release note.** `TIMESR` is not implemented in VentusGen.

### FD-05 `USRVKM`

**TurbSim.** Supports `TurbModel = "USRVKM"`, a user defined von Karman model with per-height
standard deviations and length scales. Its profile rows have five columns: `Z`, `U`, `WindDir`,
`Sigma`, `L`.

**VentusGen.** Does not implement `USRVKM`. With `WindProfileType = "USR"` and a supported model, only
the first three columns are used. `StdScale1/2/3` and the per-height `Sigma` and `L` values are parsed
but have no effect.

**Impact.** Decks that use `USRVKM` cannot be migrated directly. In `USR` profiles, `StdScale` and the
per-height turbulence parameters do not influence the generated field.

**Release note.** `USRVKM` is not implemented by VentusGen. `StdScale1/2/3` and the per-height
turbulence parameters of the `USR` profile are parsed but unused.

## Outputs

### FD-06 `.cts`

**TurbSim.** Writes `<RootName>.cts` when `WrACT = true`.

**VentusGen.** Does not implement `.cts`. `WrACT = true` is rejected for coherent models and produces
a warning for other models.

**Impact.** Post-processing chains that need `.cts` cannot use VentusGen output. Other outputs are
unaffected.

**Release note.** `.cts` output is not implemented. `WrACT = true` is rejected for coherent models and
warns otherwise.

### FD-07 `.sum`

**TurbSim.** Writes `<RootName>.sum` with target standard deviations, `PLExp`, IEC parameters and hub
statistics.

**VentusGen.** Does not write `.sum`.

**Impact.** Scripts that read `.sum` must be adapted.

**Release note.** `.sum` output is not written by VentusGen.

### FD-08 `.ech`

**TurbSim.** Writes `<RootName>.ech` with the input echo when `Echo = true`.

**VentusGen.** Ignores `Echo` and does not write `.ech`.

**Impact.** Input auditing through `.ech` is not available. Field outputs are unaffected.

**Release note.** `Echo = true` and `.ech` output are not implemented.

### FD-09 Sidecar lock files and staging files

**TurbSim.** Writes each output directly into its target file. No extra files are created in the
output directory.

**VentusGen.** Creates a dot-prefixed lock file next to every requested output before the
simulation starts, named `.<name>.<ext>.lock` (for example `.case.bts.lock`); the leading dot
hides it on Unix and the file is marked Hidden on Windows. Each output is written to a staging
file `<name>.<ext>.temp_<suffix>` in the same directory and renamed onto the target when the
writer finishes. Lock files are removed on a normal exit. Staging files are renamed onto the
target, or removed when a write error is reported; a failed final rename keeps the staging file
and prints a warning that names it. After a crash, staging files can remain on both platforms and
lock files can remain on Unix; they hold no lock, can be deleted, and a leftover lock file does
not block a later run.

**Impact.** Directory listings, recursive copies and sync jobs can see these files while a run is
active or after a crash. Only `<name>.<ext>` are outputs, and a target is not modified until its
staging file is renamed. A second VentusGen instance writing the same targets is rejected with
`Locked by another instance`. If an existing target cannot be opened for writing because another
program holds it, the run is rejected at startup with `File is in use by another process`.
TurbSim writes directly to the target; VentusGen stages and renames, so the previous target
content remains until the rename.

**Release note.** Outputs are written through `*.temp_*` staging files with hidden `.lock`
sidecars next to them. Both are removed on a clean exit; only the `<name>.<ext>` files are outputs.

## Input and validation

### FD-10 `API` with `ScaleIEC`

**TurbSim.** Rejects `API` with a non-zero `ScaleIEC` at input validation.

**VentusGen.** Accepts the combination and runs.

**Impact.** VentusGen accepts this combination, whereas TurbSim rejects it during input validation.
Acceptance does not by itself establish equivalence with the corresponding API methodology. Results
for this combination therefore have no direct TurbSim validation baseline.

**Release note.** `API` with `ScaleIEC != 0` is rejected by TurbSim but accepted by VentusGen. There
is no direct TurbSim validation baseline for this combination.

### FD-11 Unbalanced quotes in `.inp` string and path fields

**TurbSim.** Rejects malformed quoted fields. A leading quote without a matching closing quote, or a
mismatch between quote characters, causes a fatal input error. Path fields such as `UserFile` are also
strict.

**VentusGen.** Removes leading and trailing quotes from string and path fields and normalizes the
value, so the same malformed forms are accepted. Valid quoted and unquoted forms are equivalent on
both sides.

**Impact.** Only malformed `.inp` input differs. Valid input has no numerical effect.

**Release note.** Unbalanced quotes in `.inp` string or path fields are accepted by VentusGen but
rejected by TurbSim. Valid forms are equivalent.

### FD-12 `RandSeed2` replaced by `pRNG`

**TurbSim.** `RandSeed2` can be either an integer second seed or the name of a pseudo random number
generator, such as `RanLux` or `RNSNLW`.

**VentusGen.** Replaces `RandSeed2` with a dedicated `pRNG` key. `RANLUX` and `XOSHIRO256PP` are
accepted on all builds. `PHILOX` is accepted on CUDA builds and rejected on CPU builds. Integer second
seeds and `RNSNLW` are rejected.

VentusGen keeps a separate stream for the PC signs, seeded with the same seed as the field. With
`pRNG=RANLUX` that stream is `Ranlux(seed)`, so its first three uniforms reproduce TurbSim's default
`PC_UW`/`PC_UV`/`PC_VW` sign draws. With `XOSHIRO256PP` there is no TurbSim counterpart, so the signs
are deterministic in VentusGen but do not match a TurbSim deck. With `PHILOX` on CUDA the sign stream is
still RANLUX with the same seed.

**Impact.** Decks that use an integer second seed or `RNSNLW` cannot be migrated directly; select `pRNG`
explicitly. Matching the PC signs requires a RANLUX sign stream: `pRNG=RANLUX`, or `pRNG=PHILOX` on CUDA
builds (whose sign stream is still RANLUX). `XOSHIRO256PP` is the only choice that changes the sign
stream.

**Release note.** VentusGen uses a dedicated `pRNG` key instead of `RandSeed2`. `RANLUX` and
`XOSHIRO256PP` are always available and `PHILOX` is available on CUDA builds. Integer second seeds and
`RNSNLW` are rejected; with a RANLUX sign stream (`RANLUX`, or `PHILOX` on CUDA) the default PC signs
follow TurbSim.

### ~~FD-13~~ `API` with `IECstandard = 3`

**Status.** Resolved in 0.2.0: `API` now rejects `IECstandard` 3 at input validation, like TurbSim.

**TurbSim.** Rejects `API` with `IECstandard = 3` at input validation. Only `IECKAI` is accepted for
the 61400-3 standard.

**VentusGen.** Accepted in 0.1.0 and ran the combination; rejected since 0.2.0 by the same input
validation rule as TurbSim.

## Extensions

### FD-14 `MANN`

**TurbSim.** Does not implement the IEC 61400-1 Mann model.

**VentusGen.** Provides `MANN` as an experimental model. The implementation is ported from
Mann.rs 2.0.0 (MIT) with substantial modifications to the grid, RNG seeding, FFT scaling and
low-wavenumber quadrature. It is not numerically equivalent to Mann.rs and no equivalence is
claimed.

**Impact.** Extension. There is no TurbSim baseline for `MANN`. The implementation is not intended
to reproduce Mann.rs output.

**Release note.** `MANN` is an experimental IEC 61400-1 implementation. TurbSim does not implement
it. It is ported from Mann.rs 2.0.0 with substantial modifications and is not numerically
equivalent to Mann.rs.

### FD-15 Unclassed `EWM`

**TurbSim.** Accepts only classed wind types such as `NTM`, `xETM`, `xEWM1` and `xEWM50`. Unclassed
`EWM` is rejected. For the classed EWM forms the hub mean wind speed is the class reference value
(`V_ref`, or `0.8 V_ref` for `xEWM1`), and the longitudinal standard deviation is `0.11 U_hub`, where
`U_hub` is the hub mean wind speed.

**VentusGen.** Accepts `EWM` as an extension. `URef` is the mean wind speed at `RefHt`. The hub mean
wind speed `U_hub` is derived from `URef` and `RefHt`, and the longitudinal standard deviation is
`0.11 U_hub`, following the IEC 61400-1 extreme wind model. When `RefHt` equals `HubHt`, `U_hub` is
`URef` and `sigma_1` is `0.11 URef`. The EWM profile uses the 0.11 exponent by default; an explicit
`PLExp` overrides it. The classed forms remain accepted. When a classed `xEWMn` template is used,
VentusGen prints a compatibility warning that recommends `EWM` with a positive `URef`, and a coercion
notice that `URef` is ignored and overwritten because the classed form uses the fixed class wind
speed.

**Impact.** Extension. The classed forms keep their IEC reference wind speeds, and `URef` is ignored
for them. The unclassed form is defined by the user supplied `URef` and is not validated against a
TurbSim baseline.

**Release note.** Unclassed `EWM` is a VentusGen extension. `URef` sets the mean wind speed at
`RefHt`; the hub mean is derived from it, and the longitudinal standard deviation is 0.11 times the
hub mean. TurbSim rejects the unclassed form. VentusGen prints a compatibility warning when a classed
`xEWMn` template is used, and reports that `URef` is ignored and overwritten for that form.

### FD-16 `XOSHIRO256pp`

**TurbSim.** Has no `XOSHIRO256pp` option.

**VentusGen.** Adds `XOSHIRO256pp` as a pseudo random number generator. There is no same-stream
TurbSim baseline, so results can only be checked for self consistency.

**Impact.** Extension.

**Release note.** `XOSHIRO256pp` is a VentusGen extension. There is no TurbSim same-stream baseline.

### FD-17 `Parallelism`

**TurbSim.** Has no `Parallelism` input key. Parallel execution is determined by the build and the
environment.

**VentusGen.** Adds `Parallelism` as a TOML key. A value of 0 selects the default: all logical cores
on CPU builds and four streams on CUDA builds. Results are thread invariant.

**Impact.** Extension.

**Release note.** `Parallelism` is a VentusGen TOML option. A value of 0 selects the default: all
logical cores on CPU builds and four streams on CUDA builds. Results are thread invariant.

### FD-18 TOML input

**TurbSim.** Reads `.inp` input files only.

**VentusGen.** Accepts TOML and can generate a TOML file from an `.inp` file. An `.inp` file and the
generated TOML produce identical results.

**Impact.** Extension.

**Release note.** VentusGen accepts TOML and can generate TOML from `.inp`. TurbSim accepts `.inp`
only.

### FD-19 `UNIFORM`

**TurbSim.** The wind profile list does not include `UNIFORM`.

**VentusGen.** Adds a `UNIFORM` wind profile.

**Impact.** Extension. Results can only be checked for self consistency.

**Release note.** `UNIFORM` is a VentusGen extension. TurbSim has no such profile.

### FD-20 64-bit `RandSeed`

**TurbSim.** Accepts 32-bit `RandSeed1` values. For RANLUX it initializes with `ABS(seed)`.

**VentusGen.** Uses the key `RandSeed`; the `.inp` compatibility path maps `RandSeed1` to `RandSeed`.
It accepts signed 64-bit values. For RANLUX it uses `abs(seed) & 0x7FFFFFFF`, which matches TurbSim
for every int32 seed except `INT32_MIN`, as described in
[ND-02](numerical.md#nd-02-seed-value-int32_min-with-ranlux). The upper 32 bits are stored in a
previously unused `.wnd` header field. The effective RANLUX seed space remains 31 bits. The upper bits
only affect the `.wnd` header and `XOSHIRO256pp`.

**Impact.** Extension. Negative seeds match TurbSim except `INT32_MIN`.

**Release note.** VentusGen uses the `RandSeed` key and accepts signed 64-bit values. The high 32 bits
are stored in the unused `.wnd` header field. TurbSim uses `RandSeed1`, accepts Int32 only and applies
`ABS` for RANLUX, so negative seeds match except `INT32_MIN`.

### FD-21 `ExtendedMethod`

**TurbSim.** Has no `ExtendedMethod`, `SparseTol` or `SparseDensity` keys and always factorizes the
coherence matrix dense.

**VentusGen.** Adds the three keys under `["VentusGen Options"]`. `ExtendedMethod = "none"` (the
default) is the dense path. `"SparseLLT"` factorizes the coherence matrix with a sparse Cholesky;
with `SparseTol = 0` the result is bit-identical to the dense path, while a positive `SparseTol`
drops entries below the threshold and is an approximation. `SparseDensity` gates the sparse path by
the lower-triangle density (0.05 by default, inert below 256 grid points). CPU only: a CUDA build
factorizes with cuSolverDn, ignores the three keys and warns.

**Impact.** Extension. `SparseTol = 0` has the dense TurbSim baseline; a positive `SparseTol` does
not.

**Release note.** `ExtendedMethod`, `SparseTol` and `SparseDensity` are VentusGen options for an
optional sparse factorization of the coherence matrix. The default and `SparseTol = 0` match the
dense path bit for bit; a positive `SparseTol` is an approximation. CUDA builds ignore the keys and
warn.

### FD-22 `NoiseMode`

**TurbSim.** Has no `NoiseMode` key. The CPSD noise is built from unit-modulus random phases in the
fixed TurbSim order.

**VentusGen.** Adds `NoiseMode` under `["VentusGen Options"]`. `"TurbSim"` (the default) consumes
unit-modulus random phases in TurbSim's point-major order; `"ExactGaussian"` uses exact
complex-Gaussian noise (two normals per sample). The key has no effect on the Mann tensor path.

**Impact.** Extension. `"TurbSim"` follows the TurbSim phase construction; `"ExactGaussian"` has no
TurbSim baseline.

**Release note.** `NoiseMode` is a VentusGen option. `"TurbSim"` reproduces the TurbSim phase
construction; `"ExactGaussian"` uses exact complex-Gaussian noise. TurbSim has no such key, and the
Mann model is unaffected.
