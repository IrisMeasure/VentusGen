# examples - example inputs

Every file here is an *input* example. Running an example writes its output
files (`*.bts`, `*.sum`, …) next to the input, so copy the files to a scratch
directory if you want to keep this directory clean.

## Running an example

```pwsh
VentusGen.exe VentusGen.toml            # or any other path
VentusGen.exe legacy_ieckai.inp -g      # convert a TurbSim .inp to TOML
```

With **no argument**, VentusGen looks for the first of these names in the
**current directory**:

```
VentusGen.toml  ->  TurbSim.toml  ->  VentusGen.inp  ->  TurbSim.inp
```

If none exists it prints the list and exits with status 1.

## Files

| File | Purpose |
|---|---|
| `VentusGen.toml` | Quick-start example: `IECKAI` model, 15×15 grid, 120 s. Seconds to run. |
| `VentusGen-minimal.toml` | The defaults-only counterpart: a strict subset of `VentusGen.toml` (same 15×15 / 120 s case) with every default-valued key and all six optional tables removed. Needs the 0.2.0 input contract |
| `legacy_ieckai.inp` | A TurbSim-format input file (v2.00 layout). Use `-g` to convert it to TOML. |
| `legacy_ieckai.toml` | The TOML produced from `legacy_ieckai.inp` by `VentusGen.exe legacy_ieckai.inp -g`. |
| `TurbSim.inp` | A TurbSim v2 (OpenFAST) input file (SMOOTH spectrum, formatted full-field output). Read directly or convert with `-g`. |
| `usrinp.toml` | `USRINP` model with a `USR` (user-defined) mean profile; references `spectrum.csv` and `profile.csv`. |
| `mann.toml` | `MANN` model (EXPERIMENTAL). Reads the grid constraints documented inside the file. |
| `spectrum.csv` | 1,000-row user spectrum for `usrinp.toml`. |
| `profile.csv` | 9-row user mean profile for `usrinp.toml`. |

## Which VentusGen deck to start from

`VentusGen.toml` is the complete deck; `VentusGen-minimal.toml` is its
defaults-only counterpart: the same case with every default-valued key removed,
plus the six optional tables (`["Non-IEC Meteorological Boundary Conditions"]`,
`["Spatial Coherence Parameters"]`, `["User-Defined Spectra"]`,
`["User-Defined Profile"]`, `["VentusGen Options"]`, `["Mann Parameters"]`).
Copy whichever matches
what you are doing; do not regenerate the minimal deck with `-g`, because the
generator writes all keys by design.

The two decks are kept as a strict pair (same grid, seed and duration; only
keys differ), and `tests/run_tests.py` asserts they produce a bit-identical
`.bts` (`defaulted_equivalence`). That test is the executable statement of the
0.2.0 rule "a missing key equals its default".

## `spectrum.csv` - user-defined spectrum (USRINP)

```csv
Frequency,u-component,v-component,w-component
0.001,147.905252,37.525264,3.844797
```

| Column | Unit | Meaning |
|---|---|---|
| `Frequency` | Hz | One-sided frequency. May be negative; the table is sorted by frequency before use. Duplicate frequencies are rejected. |
| `u-component` | (m/s)²/Hz | Power spectral density of the u component |
| `v-component` | (m/s)²/Hz | Power spectral density of the v component |
| `w-component` | (m/s)²/Hz | Power spectral density of the w component |

The first `NumUSRf` **data rows** (header excluded) are used; the table must
contain at least `NumUSRf` rows. Here `NumUSRf = 1000`. Extra rows are ignored
with a warning. `SpecScale1/2/3` multiply the three columns after reading.

## `profile.csv` - user-defined mean profile (USR)

```csv
z,u,wind_dir
5,12.25,0
```

| Column | Unit | Meaning |
|---|---|---|
| `z` | m | Height above ground |
| `u` | m/s | Mean wind speed at that height |
| `wind_dir` | deg | Mean wind direction at that height (normalised to [0, 360)) |

Rows are sorted by `z` internally. The number of **data rows** must equal
`NumUSRz` in the `["User-Defined Profile"]` table - here **9**. The examples
use the same 9 heights as a 9-point grid over 5 m … 295 m, so no extrapolation
is required. `StdScale1/2/3` multiply the resulting standard deviations.

## MANN constraints (v0.1.0)

The Mann model is experimental and only supports the regular grid. It requires:

1. `NumGrid_Y` **odd** (so that `y = 0` is a regular grid column);
2. `HubHt` exactly on a regular grid height (no extra hub point is inserted);
3. no extra tower points: `WrADTWR = true` is accepted only when the grid
   bottom is low enough that no tower point is added below it.

Violating any of them makes the program exit with a fatal error instead of
producing a field that violates the model's assumptions.

**TL;DR:** use an odd × odd square grid whose bottom is at or near ground level (the
grid covers the tower); then `WrADTWR = true` adds no extra tower points.

`NoiseMode` is **not** read by the Mann tensor path, which draws its noise from
the Ziggurat sampler, so either value produces a bit-identical field (verified on
v0.1.0). Decks keep the default `"TurbSim"` for consistency with the other
examples; the key affects only the CPSD path.
