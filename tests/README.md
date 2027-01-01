# VentusGen test suite

End-to-end checks for the `VentusGen` executable. Each case runs the real
binary on a small input deck and inspects the files it writes: presence, sizes,
`.bts` header fields and basic statistics. The suite never links against the
project libraries, so a broken simulation shows up as a failed run instead of a
link error.

The tests describe behaviour the executable is expected to preserve. They are
not a specification of the numerical algorithms.

## Requirements

- **Python 3.12 or newer.**  Python 3.9 and 3.10 are end-of-life (3.10's last
  release was 3.10.22, support ended 2026-10); `pyproject.toml` declares the
  same `>=3.12` floor. Development and CI use 3.14.
- **Standard library only.**  No `uv sync`, no `pip install`, no numpy: the
  dependencies in `pyproject.toml` are for local analysis scripts.
- **No automatic interpreter switch.**  The suite runs with whatever Python
  started it. Pass `--venv` to re-run under the repository `.venv`; on
  a too-old interpreter the script prints the exact command to copy.

## Running

```pwsh
# Windows: any Python >= 3.12 on PATH
python tests\run_tests.py --exe cmake-build-win-msvc\VentusGen.exe

# explicit: run under the repository .venv (Python 3.14) instead
python tests\run_tests.py --exe cmake-build-win-msvc\VentusGen.exe --venv

# verbose: print every check instead of only failing cases
python tests\run_tests.py --exe cmake-build-win-msvc\VentusGen.exe -v

# only one case, or point the scratch tree at another location
python tests\run_tests.py --exe <exe> --case none_9x9
python tests\run_tests.py --exe <exe> --tmp-root D:\scratch\ventusgen-tests
```

```sh
# macOS
python3 tests/run_tests.py --exe cmake-build-mac-clang/VentusGen
```

| Option | Meaning |
|---|---|
| `--exe PATH` | `VentusGen` executable to test (required) |
| `--case NAME` | run only this case; repeatable; default: all |
| `--label NAME` | subdirectory under `tests/_tmp`; default: the exe's directory name |
| `--tmp-root PATH` | where generated files are kept; default: `tests/_tmp` |
| `--timeout S` | per-run timeout; default 300 s |
| `-v`, `--verbose` | print every check, not only failing cases |
| `--venv` | re-run under the repository `.venv` interpreter |

Exit status: `0` all selected cases passed, `1` at least one check failed,
`2` bad usage.

## Cases

| Case | Input | What it checks |
|---|---|---|
| `ieckai_9x9` | `cases/ieckai_9x9.toml` (9x9, 120 s, IECKAI, all writers on) | exit 0; all 13 outputs present and non-empty (`.twr` may be 0 bytes); `.bts` header matches grid/time/geometry; per-point temporal std of u/v/w inside broad physical ranges; no NaN/Inf |
| `none_9x9` | `cases/none_9x9.toml` (same grid, `TurbModel="NONE"`) | exit 0; v and w exactly zero; u constant in time but varying with height (mean profile only) |
| `api_profile` | `none_9x9.toml` with `WindProfileType="API"`, `RefHt=10`, `URef=10.59`; plus `ieckai_9x9.toml` with `TurbModel="API"` and the same profile | exit 0; `.bts` header `u_hub` and all 9 grid-height means match `URef*(1 + 0.0573*sqrt(1 + 0.15*URef)*ln(z/RefHt))` within 1 LSB; the API-model run has a non-zero u-component temporal std (the old missing `1.0 +` made `u10=0` and the u PSD zero) |
| `richno_9x9` | `cases/ieckai_9x9.toml` with `TurbModel`/`WindProfileType`/`RefHt`/`RICH_NO` rewritten: API + LOG and IECKAI + PL, each with `RICH_NO = +0.05` and `-0.05`; plus `examples/usrinp.toml` + LOG with the same two values | exit 0; the coercion warning appears for API/IECKAI and their `+0.05`/`-0.05` payloads are identical; USRINP has no coercion warning and its two payloads differ |
| `legacy_inp_compat` | `examples/legacy_ieckai.inp` vs `examples/legacy_ieckai.toml` | both exit 0; `.bts` scale/offset and all 1,620,000 int16 samples identical |
| `defaulted_equivalence` | `examples/VentusGen.toml` (complete deck) vs `examples/VentusGen-minimal.toml` (strict subset: only keys whose value *is* the default are removed, plus the six optional tables); plus the minimal deck with `["Turbine/Model Specifications"]` deleted | both example runs exit 0 with no unknown-key warning; identical geometry, scale/offset and all 1,620,000 int16 samples. The executable proof that an omitted key equals its default. The third deck must still fail: a **required** table stays fatal |
| `richno_default` | `cases/none_9x9.toml` with `WindProfileType="LOG"` and only `WrADFF` on, run three times: `RICH_NO = 0.0`, `RICH_NO` deleted, `RICH_NO = 0.05` | the first two produce identical `.bts` (so a missing `RICH_NO` means 0, i.e. neutral), and 0.05 changes the field. The scale/offset move, while the int16 payload can stay identical because a different `RICH_NO` is an affine change of the log profile and `.bts` quantization is affine-invariant. `NONE` leaves the value uncoerced, unlike `IECKAI` |
| `non_iec_hh_keys` | `cases/none_9x9.toml` variants with only `WrADHH`/`WrADFF` on: control, `IECstandard` deleted, `IEC_WindType` deleted, both deleted, `IEC_WindType="FOO"`; plus the `IECKAI` deck with `IECstandard` deleted and with an illegal `IEC_WindType` | every non-IEC variant exits 0, writes a 2400-row `.hh`, and has the same `.bts` int16 payload and `.hh` data rows as the control (the keys are irrelevant for non-IEC models); the two `IECKAI` variants exit 1 with `Fatal` instead of crashing. The old unconditional `.hh` read is gone, while the IEC family still requires its keys |
| `malformed_input` | `cases/bad_syntax.toml`, `cases/bad_enum.toml` | both exit 1 and mention `Fatal` (parse error / unknown `TurbModel`) |
| `philox_mann` | `cases/philox_mann_9x9.toml` (9x9, 120 s, MANN, `pRNG="PHILOX"`) | **CUDA builds only** (skipped otherwise): exit 0; `.bts` exists; u/v/w temporal std non-degenerate (in `(0.05, 20)` m/s) and finite; scale/offset finite and non-zero |
| `philox_cpu_reject` | `cases/ieckai_9x9.toml` with `pRNG` rewritten to `PHILOX` | **CPU builds only** (skipped otherwise): exit 1 (not a crash), stderr names `PHILOX` and explains that it needs a CUDA build, reported as `Fatal` |

The statistical ranges are deliberately wide: they catch a zeroed field, a
wrong grid, a dead RNG or a NaN producer, not LSB-level drift. Bitwise
equivalence across compilers/backends is out of scope here.

The suite also has a `cli_contract` case that checks `--version`/`--help` and
the error exits; it takes no input deck.

## `pRNG` values and build flavors

`pRNG` has **no default**: every deck must state it.

| Value | CPU build | CUDA build |
|---|---|---|
| `RANLUX` | supported (host, TurbSim-compatible) | supported (host-generated noise, copied to the device) |
| `XOSHIRO256PP` | supported (host) | supported (host-generated noise, copied to the device) |
| `PHILOX` | **rejected at input validation**: exit 1, `Fatal` message containing `CUDA builds only` | supported: cuRAND Philox4_32_10 on the device (Mann tensor path and cpsd path) |

The suite decides the flavor from `exe --version`: a build that prints a `CUDA:`
line is treated as a CUDA build. The two build-dependent cases skip themselves
with a `SKIP:` line instead of failing, so the same command works for every
flavor; the summary reports the number of skipped cases. See
`docs/input_reference.md` for the contract.

## Generated files are kept

Every run writes into `tests/_tmp/<label>/<case>/`:

- the input deck is copied there (the program writes its outputs next to it);
- `stdout.txt` / `stderr.txt` capture the console output;
- all `.bts`/`.wnd`/`.hawc`/... files stay there.

The script **never deletes anything**.  Re-running overwrites the outputs in
place; a stale output cannot masquerade as a fresh one because every expected
file must have an mtime newer than the run start. Delete the tree manually
when you no longer need it.

`tests/_tmp/` is ignored by `.gitignore`, so it is never committed.
One full run of the eight non-PHILOX cases produces roughly 77 MB, most of it
the eight `richno_9x9` decks (about 41 MB); the CUDA-only Philox MANN case adds
about 1.2 MB.

## Adding a case

1. Put the input deck in `cases/` (copy `ieckai_9x9.toml` and adjust it).
2. Add a `case_<name>()` function next to the existing ones and register it in
   `ALL_CASES` and in the `runners` table in `main()`.
3. Keep the gates quantitative: an exit code alone does not tell whether the
   field is still a wind field.
