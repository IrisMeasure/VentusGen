# VentusGen input reference (v0.1.0)

> Every key of the TOML input format, with its accepted values, the conditions
> under which it is required, and what it does.
> **Simple geometric and numeric parameters are specified here; the physics-heavy
> ones (coherence models, Reynolds stresses, IEC turbulence formulas, output file
> layouts) point to the TurbSim User's Guide instead of being restated.**

## 0. Scope and format

- A deck is a TOML file with **nine tables**, and all nine must be present:

  `["Runtime Options"]`, `["Turbine/Model Specifications"]`, `["Meteorological Boundary Conditions"]`,
  `["Non-IEC Meteorological Boundary Conditions"]`, `["Spatial Coherence Parameters"]`,
  `["User-Defined Spectra"]`, `["User-Defined Profile"]`, `["VentusGen Options"]`, `["Mann Parameters"]`.

  A missing table is fatal and all missing ones are listed at once:

  ```
  Fatal:
      Missing [Mann Parameters] table in the input file.
      Missing [Meteorological Boundary Conditions] table in the input file.
      ...
  ```

  Two tables may be **empty** (`["User-Defined Spectra"]`, `["User-Defined Profile"]`); they only
  carry keys when `USRINP` / `USR` is used.

- **Generate a complete deck instead of writing one by hand**:

  ```pwsh
  VentusGen.exe input.inp -g        # convert a TurbSim .inp to TOML (writes input.toml)
  VentusGen.exe --help              # usage
  ```

  `examples/VentusGen.toml` is the output of that command for the shipped example and is the
  recommended starting point. With no argument, `VentusGen` looks for the first of
  `VentusGen.toml`, `TurbSim.toml`, `VentusGen.inp`, `TurbSim.inp` in the **current directory**.

- **Values**: an integer, a real number, a boolean, a string, or an array of reals
  (`[42.0, 0.42]`). Strings that name an enumeration are matched **case-insensitively**
  (`"IECKAI"`, `"ieckai"` are equivalent);
  the literal `"DEFAULT"` (any case) is a distinct value, not a number.

- **A missing key is an error**, not a default: every key that a validator inspects rejects the
  empty value, e.g. deleting `CohExp` gives

  ```
  [CohExp] == <invalid/empty>; must be a non-negative number; or "DEFAULT"
  ```

  The exception is `WrACT`, which defaults to `false`.
  Keys that are *not* validated for the selected model may be omitted; §10 lists when each key
  becomes required.

- **Unknown keys** inside a known table are reported and ignored:

  ```
  Warning: unknown key in [Runtime Options]: "RandSeed2" is ignored.
  ```

- **Exit codes**: `0` success; `1` any fatal input/validation error. Fatal messages are printed
  after a `Fatal:` banner; recoverable ones as `Warning:` / coerced values are reported too.

> **How to read the tables**: *Required* = the key must be present, given the model/profile in
> §10. *Allowed* is the complete accepted set; anything else is a fatal error.

## 1. `["Runtime Options"]`

| Key | Type | Allowed | Meaning / notes |
|---|---|---|---|
| `RandSeed` | integer | −2⁶³ … 2⁶³−1 | Random seed. TurbSim accepts 32-bit only; VentusGen accepts 64-bit and stores the high word in a reserved `.wnd` header field ([FD-20](known_divergences/functional.md#fd-20-64-bit-randseed)). `-2147483648` is remapped to RANLUX seed 0 ([ND-02](known_divergences/numerical.md#nd-02-seed-value-int32_min-with-ranlux)). |
| `pRNG` | string | `"RANLUX"`, `"XOSHIRO256PP"`, `"PHILOX"` | Pseudo-random number engine. **No default, it must be given.** `"PHILOX"` is CUDA-only: a CPU build rejects it at validation. `RANLUX` is the TurbSim-compatible stream. |
| `WrBHHTP` | bool | `true` / `false` | Write `.bin`: binary hub-height turbulence parameters |
| `WrFHHTP` | bool | `true` / `false` | Write `.dat`: formatted hub-height turbulence parameters |
| `WrADHH` | bool | `true` / `false` | Write `.hh`: AeroDyn hub-height time series |
| `WrADFF` | bool | `true` / `false` | Write `.bts`: AeroDyn/TurbSim full-field time series |
| `WrBLFF` | bool | `true` / `false` | Write `.wnd`: Bladed full-field time series |
| `WrADTWR` | bool | `true` / `false` | Write tower time series. Two conditions apply, verified against TurbSim 5.0.0 and VentusGen v0.1.0: the separate `.twr` file is produced only when `WrBLFF` is also `true`; and when there are no extra tower points below the grid, for example when the grid bottom sits at ground level, tower output is switched off and the pre-created `.twr` stays at 0 bytes. TurbSim prints `There are no extra tower data points below the grid. Tower output will be turned off.` |
| `WrHAWCFF` | bool | `true` / `false` | Write `.hawc` + `-u.bin/-v.bin/-w.bin`: HAWC2 full field |
| `WrFMTFF` | bool | `true` / `false` | Write `.u/.v/.w`: formatted full field (SNLWIND-3D style) |
| `WrACT` | bool | `false` only | `.cts` coherent-turbulence output is **not implemented**. **Optional, defaults to `false`.** `true` is rejected for the coherent models and warned about otherwise. |
| `ScaleIEC` | integer | `0`, `1`, `2` | Rescale IEC fields to the exact target standard deviation: `0` = none, `1` = one hub-height scale, `2` = per-point scales. Formula: TurbSim User's Guide. |

At least one output writer must be `true`, otherwise the run stops with `You have requested no output.`
If `WrADTWR = true` while neither full-field writer is enabled, `WrADFF` is silently forced to `true`
(reported as a coercion warning).

## 2. `["Turbine/Model Specifications"]`

| Key | Type | Allowed | Meaning / notes |
|---|---|---|---|
| `NumGrid_Z` | integer | ≥ 2 | Number of vertical grid points |
| `NumGrid_Y` | integer | ≥ 2 | Number of horizontal grid points. The Mann model additionally requires an odd value (see §9) |
| `TimeStep` | real | > 0 | Time step [s] |
| `AnalysisTime` | real | > 0 | Length of the simulated series [s]. The program extends it when needed: `max(AnalysisTime, UsableTime + GridWidth/mean hub wind speed)` |
| `UsableTime` | real or string | > 0, or `"ALL"` | Length of the *output* series [s]. `"ALL"` outputs the whole `AnalysisTime` |
| `HubHt` | real | > 0 | Hub height [m]; also must satisfy `HubHt ≥ 0.5 · GridHeight` |
| `GridHeight` | real | > 0 | Grid height [m] |
| `GridWidth` | real | > 0 | Grid width [m] |
| `VFlowAng` | real | −45 … 45 | Vertical mean-flow (up-tilt) angle [deg] |
| `HFlowAng` | real | any real | Horizontal mean-flow (skew) angle [deg]; validated as a real number only, no range check |

**Grid geometry and odd square grids.** Spacings are `dy = GridWidth/(NumGrid_Y-1)` and
`dz = GridHeight/(NumGrid_Z-1)`. The vertical grid starts from `HubHt + 0.5·min(GridWidth, GridHeight)`
and extends `GridHeight` downwards. If that would go below ground, the bottom is clamped to ground
level and the actual top becomes `bottom + GridHeight`, which is higher than the nominal top;
for non power-law profiles the `.hh` shear exponent is then evaluated at the nominal top. Two
consequences:

- when `GridWidth != GridHeight` the rotor-driven half-extent uses `min(GridWidth, GridHeight)`, so
  the grid is not symmetric about the hub and a grid that does not reach the ground shifts its top;
- an **odd square grid** (`NumGrid_Y = NumGrid_Z` odd, `GridWidth = GridHeight`) avoids both effects,
  keeps `y = 0` and the hub on grid columns, and is what the shipped examples use. It is the
  recommended shape for any new deck.

## 3. `["Meteorological Boundary Conditions"]`
| Key | Type | Allowed | Meaning / notes |
|---|---|---|---|
| `TurbModel` | string | `"NONE"`, `"IECKAI"`, `"IECVKM"`, `"NWTCUP"`, `"SMOOTH"`, `"WF_UPW"`, `"WF_07D"`, `"WF_14D"`, `"API"`, `"USRINP"`, `"MANN"` | Turbulence model. Removed vs TurbSim: `GP_LLJ`, `TIDAL`, `RIVER`, `TIMESR`, `USRVKM` ([FD-01…FD-05](known_divergences/functional.md)) |
| `UserFile` | string | non-empty | Spectra file. **Required only when `TurbModel` is `"USRINP"`**; other decks conventionally write `"unused"` |
| `IECstandard` | integer or string | `1`, `2`, `3`, `"1"`, `"2"`, `"3"`, `"1-ED2"`, `"1-ED3"`, `"1-ED4"` | Edition of IEC 61400-x. `IECKAI`: 1/2/3 and the three `1-ED*` forms. `IECVKM`: **only `2` or `"1-ED2"`** (the von Karman model was dropped after Ed.3) |
| `IECturbc` | string or real | `"A+"`, `"A"`, `"B"`, `"C"`, or a number ≥ 0 | Turbulence class, or turbulence intensity in percent. `0` gives a steady field (warned). Accepted set depends on the standard and wind type, see the matrix below |
| `IEC_WindType` | string | `"NTM"`, `"1ETM"`, `"2ETM"`, `"3ETM"`, `"EWM"`, `"1EWM1"`, `"2EWM1"`, `"3EWM1"`, `"1EWM50"`, `"2EWM50"`, `"3EWM50"` | IEC turbulence type. **There is no literal `"xETM"`/`"xEWM1"`**: `x` is the wind-turbine class digit (`1`/`2`/`3`). `"EWM"` (unclassed) is a VentusGen extension that uses `URef` ([FD-15](known_divergences/functional.md#fd-15-unclassed-ewm)) |
| `ETMc` | real or `"DEFAULT"` | > 0, or `"DEFAULT"` (= 2.0 m/s) | `c` parameter of the extreme turbulence model. **Required only for the `xETM` types** (formula: IEC 61400-1; the TurbSim User's Guide shows how the key is used) |
| `WindProfileType` | string | `"UNIFORM"`, `"PL"`, `"LOG"`, `"IEC"`, `"API"`, `"USR"`, `"DEFAULT"` | Mean wind profile. `"IEC"` = power law on the rotor disk, log law elsewhere; `"UNIFORM"` is a VentusGen extension ([FD-19](known_divergences/functional.md#fd-19-uniform)) |
| `ProfileFile` | string | non-empty | Table of `z, u, wind_dir`. **Required only when `WindProfileType = "USR"`**; other decks write `"unused"` |
| `RefHt` | real | > 0 | Height of `URef` [m]. **Must be `10` for `"API"`** (validated) |
| `URef` | real | > 0 | Mean wind speed at `RefHt` [m/s]. Ignored (with a coercion warning) for the classed EWM types, which use fixed velocities; ignored for the `USR` profile |
| `PLExp` | real or `"DEFAULT"` | any real, or `"DEFAULT"` | Power-law exponent. **Required for `"PL"` and `"IEC"`**. The default is model-dependent, see §11 |
| `Z0` | real or `"DEFAULT"` | > 0, or `"DEFAULT"` | Surface roughness length [m]. **Required for `"LOG"`/`"IEC"` profiles, and for all NWTC-family models** (where the `"DEFAULT"` value is model-specific, see §11) |

`IECturbc` by standard and wind type:

| `IECstandard` | `IEC_WindType` | `IECturbc` accepted |
|---|---|---|
| `1`, `3`, `"1-ED3"`, `"1-ED4"` | `"NTM"` | `"A+"`, `"A"`, `"B"`, `"C"`, or number ≥ 0 |
| `1`, `3`, `"1-ED3"`, `"1-ED4"` | `"1ETM"`/`"2ETM"`/`"3ETM"` | `"A+"`, `"A"`, `"B"`, `"C"` (no numeric TI) |
| `"1-ED2"` | `"NTM"` only | `"A"`, `"B"`, or number ≥ 0 |
| `"1-ED3"` | `"NTM"` | `"A"`, `"B"`, `"C"`, or number ≥ 0 |
| `"1-ED3"` | `"xETM"` | `"A"`, `"B"`, `"C"` (no `"A+"`) |
| `2` | `"NTM"` only | `"A"` or number ≥ 0 |

The classed EWM templates (`1EWM1` … `3EWM50`) are still accepted but deprecated: use `"EWM"` with a
positive `URef` instead (warning, [FD-15](known_divergences/functional.md#fd-15-unclassed-ewm)).

## 4. `["Non-IEC Meteorological Boundary Conditions"]`

| Key | Type | Allowed | Meaning / notes |
|---|---|---|---|
| `Latitude` | real or `"DEFAULT"` | −90…−5, 5…90, or `"DEFAULT"` (= 45°) | Site latitude [deg]. **Required by the NWTC-family models when `ZI = "DEFAULT"`**, because the mixing-layer depth is derived from the Coriolis parameter |
| `RICH_NO` | real | any real | Gradient Richardson number. **Coerced**: forced to `0` for `IECKAI`/`IECVKM`/`API` (warned when non-zero), clamped to [−1, 1] for `NWTCUP` (warned outside) |
| `UStar` | real or `"DEFAULT"` | > 0, or `"DEFAULT"` | Friction velocity [m/s]. The default is **computed** from the mean profile (diabatic `u*`, then the model-specific adjustment) |
| `ZI` | real or `"DEFAULT"` | > 0, or `"DEFAULT"` | Mixing-layer depth [m]. The default is **computed** (Coriolis parameter from `Latitude`, surface-layer scales). Required by the NWTC-family models |
| `PC_UW` | real, `"DEFAULT"`, or `"NONE"` | as stated | Hub-height `u'w'` Reynolds stress [m²/s²]. **Validated for the NWTC-family models** (the validation message also names `USRINP`). `"NONE"` zeroes it; the sign convention and the scaling algorithm are those of the TurbSim User's Guide |
| `PC_UV` | real, `"DEFAULT"`, or `"NONE"` | as stated | Hub-height `u'v'` |
| `PC_VW` | real, `"DEFAULT"`, or `"NONE"` | as stated | Hub-height `v'w'` |

## 5. `["Spatial Coherence Parameters"]`

| Key | Type | Allowed | Meaning / notes |
|---|---|---|---|
| `SCMod1` | string | `"GENERAL"`, `"IEC"`, `"API"`, `"NONE"`, `"DEFAULT"` | Coherence model for the u component. `"API"` is valid **only here** (not for v/w) |
| `SCMod2` | string | `"GENERAL"`, `"IEC"`, `"NONE"`, `"DEFAULT"` | v component. `"API"` is rejected with an explanatory message |
| `SCMod3` | string | `"GENERAL"`, `"IEC"`, `"NONE"`, `"DEFAULT"` | w component |
| `InCDec1` | array of 2 reals, or `"DEFAULT"` | `[decrement > 0, offset]`, e.g. `[42.0, 0.42]` | Coherence parameters for the general/IEC models, u component. The meaning of the two numbers and the `GENERAL` model formula: TurbSim User's Guide |
| `InCDec2` | array of 2 reals, or `"DEFAULT"` | as above | v component |
| `InCDec3` | array of 2 reals, or `"DEFAULT"` | as above | w component |
| `CohExp` | real or `"DEFAULT"` | ≥ 0, or `"DEFAULT"` | Coherence exponent for the `GENERAL` model |

Note for IEC models: `SCMod* = "IEC"` with the default `InCDec2/3 = "DEFAULT"` gives `v`/`w`
coherence exactly zero; explicit `InCDec2/3` makes it effective.

**The `GENERAL` model does not follow the manual literally.** The TurbSim User's Guide writes it as
`Coh = exp(-a·(r/z_m)^CohExp · sqrt((f·r/ū_m)² + (b·r)²))`, where `z_m` is the mean height of the pair
and `ū_m` is the mean of the two points' wind speeds. The code computes
`exp(-a·(r/z_m)^CohExp · r · sqrt((f/u_hub)² + b²))` (`coh_matrix_builder.h`, `cal_decay_rate`):
`z_m` is still the mean height of the pair, but the wind speed is always the **hub-height mean**, not
the pair average. For a uniform profile the two agree; with shear they do not. This is the de-facto
TurbSim behaviour, so it is not a divergence from TurbSim, only from the manual: trust the code here.

## 6. `["User-Defined Spectra"]`

Only used by `TurbModel = "USRINP"`; the table itself must exist but may be empty otherwise.

| Key | Type | Allowed | Meaning / notes |
|---|---|---|---|
| `NumUSRf` | integer | ≥ 3 | Number of **data rows** read from the spectra CSV referenced by `UserFile` (header excluded); extra rows are ignored with a warning |
| `SpecScale1` | real | > 0 | Multiplier applied to the u-component PSD column after reading |
| `SpecScale2` | real | > 0 | v component |
| `SpecScale3` | real | > 0 | w component |

The CSV layout (`Frequency,u-component,v-component,w-component`, units Hz and (m/s)²/Hz) is
documented in `examples/README.md`.

The CSV is read in file order, sorted by frequency (ascending) before use, and only the first
`NumUSRf` data rows are used. Negative frequencies are accepted as interpolation anchors for
TurbSim compatibility. Duplicate frequencies are rejected and extra rows are ignored with a warning.

## 7. `["User-Defined Profile"]`

Only used by `WindProfileType = "USR"`.

| Key | Type | Allowed | Meaning / notes |
|---|---|---|---|
| `NumUSRz` | integer | > 0 | Number of **data rows** in the profile CSV referenced by `ProfileFile` |
| `StdScale1` | real | any real | Multiplier on the resulting u standard deviation |
| `StdScale2` | real | any real | v |
| `StdScale3` | real | any real | w |

`USRVKM` (the TurbSim model that would consume `StdScale*` for a user-specified von Karman
scaling) is **not implemented**. These keys are parsed and, for the models that do not use them,
ignored ([FD-05](known_divergences/functional.md#fd-05-usrvkm)). CSV layout: `examples/README.md`.

## 8. `["VentusGen Options"]` (extension, no TurbSim equivalent)

| Key | Type | Allowed | Meaning / notes |
|---|---|---|---|
| `NoiseMode` | string | `"TurbSim"` or `"ExactGaussian"` | Noise construction of the CPSD (spectral) models. `"TurbSim"`: unit-modulus random phases consumed in TurbSim's point-major order. `"ExactGaussian"`: exact complex-Gaussian noise (two normals per sample). No effect on the Mann tensor path (see §9) |
| `Parallelism` | integer | ≥ 0 | CPU: worker threads. CUDA: streams. `0` = auto (CPU: all logical cores; CUDA: 4). Results are thread-invariant ([FD-17](known_divergences/functional.md#fd-17-parallelism)) |

## 9. `["Mann Parameters"]` (IEC 61400-1 Mann model, no TurbSim equivalent)

Only used by `TurbModel = "MANN"`; the table must exist but its keys are not validated for other models.

| Key | Type | Allowed | Meaning / notes |
|---|---|---|---|
| `ae` | real | > 0 | Spectral scaling factor (αε^{2/3}) |
| `LScale` | real | > 0 | Length scale [m]; for the IEC Mann model `LScale = 0.8 · min(42.0, 0.7 · HubHt)` (= 33.6 for `HubHt ≥ 60 m`) |
| `Gamma` | real | ≥ 0 | Sheared-tensor parameter; `3.9` for the IEC Mann model |
| `SincThres` | real | ≥ 0 | Low-frequency threshold selecting the exact sinc quadrature instead of the closed form. Internal criterion is `k² < SincThres / LScale` |
| `Aperiodic_X` | bool | `true` / `false` | Doubles the number of points along x (removes the periodic wrap of the sampling axis) |
| `Aperiodic_Y` | bool | `true` / `false` | Doubles y; without it the two ends of the field are identical |
| `Aperiodic_Z` | bool | `true` / `false` | Doubles z |

Additional constraints enforced when `TurbModel = "MANN"` (each is a fatal error, not a warning):

1. `NumGrid_Y` **odd**, so that `y = 0` is a regular grid column;
2. `HubHt` exactly on a regular grid height, so that no extra hub point is inserted. The message
   (`grid_topology.h`) names `HubHt`, `GridHeight` and `NumGrid_Z`; it does not name `NumGrid_Y`,
   which is the usual cause when `NumGrid_Y` is even;
3. only the regular grid is simulated: extra tower points (`WrADTWR = true` with points below
   the grid bottom) are rejected. Set `WrADTWR = false`, or choose `HubHt`/`GridHeight` so
   that the grid bottom is low enough to add no tower point.

**TL;DR:** use an odd × odd square grid (`NumGrid_Y = NumGrid_Z` odd) with `HubHt` on a grid
height and the grid bottom at or near ground level (`ground_tol = 1e-4 m`), so the grid covers
the tower; then `WrADTWR = true` adds no extra tower points.

`NoiseMode` is **not** read by MANN and has no effect on the tensor path: the Mann noise
comes from the Ziggurat sampler, so either value produces a bit-identical field.

MANN is an IEC 61400-1 model that TurbSim does not implement ([FD-14](known_divergences/functional.md#fd-14-mann)); this implementation is experimental.

## 10. When each key is required

`✓` = must be present; `—` = may be omitted (ignored, or its default applies).
Every table itself is always required.

| Key | IECKAI | IECVKM | NWTCUP | SMOOTH / WF_* | API | USRINP | NONE | MANN |
|---|---|---|---|---|---|---|---|---|
| `RandSeed`, `pRNG`, `Wr*`, `ScaleIEC` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| `NumGrid_*`, `TimeStep`, `AnalysisTime`, `UsableTime`, `HubHt`, `Grid*`, `*FlowAng` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| `TurbModel` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| `UserFile` | — | — | — | — | — | ✓ | — | — |
| `IECstandard`, `IECturbc`, `IEC_WindType` | ✓ | ✓ | — | — | — | — | — | — |
| `ETMc` | xETM only | — | — | — | — | — | — | — |
| `WindProfileType`, `RefHt` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| `URef` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| `ProfileFile` | USR only | USR only | USR only | USR only | USR only | USR only | USR only | USR only |
| `PLExp` | PL/IEC only | PL/IEC only | PL/IEC only | PL/IEC only | PL/IEC only | PL/IEC only | PL/IEC only | PL/IEC only |
| `Z0` | LOG/IEC only | LOG/IEC only | ✓ | ✓ | LOG/IEC only | LOG/IEC only | LOG/IEC only | LOG/IEC only |
| `Latitude`, `UStar`, `ZI`, `PC_*` | — | — | ✓ | ✓ | — | — | — | — |
| `RICH_NO` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| `SCMod1/2/3`, `InCDec1/2/3`, `CohExp` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| `NoiseMode`, `Parallelism` | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| `NumUSRf`, `SpecScale1/2/3` | — | — | — | — | — | ✓ | — | — |
| `NumUSRz`, `StdScale1/2/3` | USR only | USR only | USR only | USR only | USR only | USR only | USR only | USR only |
| `ae`, `LScale`, `Gamma`, `SincThres`, `Aperiodic_*` | —| — | — | — | — | — | — | ✓ |

## 11. Defaults that are not simply "zero"

Used when the key is present with the string `"DEFAULT"` (the numeric fields below are the
resolved values; `PLExp`/`Z0`/`UStar`/`ZI` are computed per case).

| Parameter | Default |
|---|---|
| `Z0` | `SMOOTH` 0.010 m · `WF_UPW` 0.018 · `NWTCUP` 0.021 · `WF_07D` 0.233 · `WF_14D` 0.064 · otherwise 0.030 m |
| `PLExp` | `NWTCUP`/`WF_UPW`: 0.14733 for `RICH_NO > 0`, else `0.087687698 + 0.059641545·exp(RICH_NO/0.04717783)` · `WF_07D`/`WF_14D`: 0.17903 for `RICH_NO > 0.04`, else `0.127704032 + 0.031228952·exp(RICH_NO/0.0805173)` · `SMOOTH` 0.143 · other models: `0.11` for the EWM family, `0.14` for `IECstandard = 3` (all other wind types, including `xETM`), otherwise `0.20` |
| `ETMc` | 2.0 m/s |
| `Latitude` | 45° |
| `UStar` | computed from the mean profile (diabatic `u*`, then the model-specific adjustment) |
| `ZI` | computed from `Latitude` (Coriolis parameter) and the surface-layer scales |
| `WrACT` | `false` |

`RICH_NO` is **not** in this table on purpose: it has no `"DEFAULT"` value, the key must always
be present. The value 0 is what the model actually uses for `IECKAI`, `IECVKM` and `USRINP`
(input overwritten, warning when non-zero) and is not a fallback for a missing key.

## 12. Deferred to the TurbSim User's Guide

These are specified here only by *reference*, because restating them would duplicate the
standard (and would age badly):

| Topic | Keys | Where to look |
|---|---|---|
| Coherence models and their parameters | `SCMod*`, `InCDec*`, `CohExp` | TurbSim User's Guide. The one place where the implementation departs from the manual is called out in §5 |
| IEC turbulence formulas (`σ₁` per wind type, `ETMc`) | `IECturbc`, `IEC_WindType`, `ETMc` | IEC 61400-1 for the formulas; the TurbSim User's Guide for how these keys map onto them |
| Reynolds-stress conditioning | `PC_UW/UV/VW` | TurbSim User's Guide |
| NWTC-family meteorological parameters | `UStar`, `ZI`, `Latitude`, `RICH_NO` | TurbSim User's Guide |
| Binary output layouts (`.bts`, `.wnd`, `.hawc`, `.bin`, `.twr`) | `Wr*` | TurbSim User's Guide for `.bts` and `.wnd`; the AeroDyn and HAWC2 format descriptions for the rest |
| User spectra / profile file formats | `UserFile`, `ProfileFile` | `examples/README.md` (column layout is documented there) |

Section titles and clause numbers are deliberately not quoted: the guide and the IEC standard are the
authoritative sources, and a stale cross-reference is worse than none.

## 13. Not covered here

The following points are intentionally not specified in detail here; each was verified on v0.1.0.

- `.inp` (TurbSim-format) input is accepted as well; the key names are the same, the layout is the
  TurbSim v2.00 one. `-g` converts it. The exact `-g` comment text is not part of the contract.
- For `USRINP` and `USR`, fewer data rows than `NumUSRf` / `NumUSRz` are fatal and extra rows are
  ignored with a warning. Other CSV error recovery paths are not documented here.
- `IECstandard` for the `API` model is not validated ([FD-13](known_divergences/functional.md#fd-13-api-with-iecstandard--3): TurbSim rejects `3`, VentusGen accepts).
- Exact numeric tolerances of the `"DEFAULT"` interpolation are internal and may change between
  minor versions; the values in §11 match the v0.1.0 source.
