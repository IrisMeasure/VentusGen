# Known Numerical Divergences

This document lists the numerical differences between VentusGen and the reference implementation
TurbSim. They are intentional and documented. They are not defects, and they are not pass or fail
criteria for validation.

The baseline is TurbSim 5.0.0, and the comparisons use single-precision builds.

Each entry describes the trigger, the mechanism on both sides, the practical impact, and a way to
compare or align the two implementations. Numeric differences use ND identifiers and functional or
input-output differences use FD identifiers; the latter are listed in [functional.md](functional.md).
This document focuses on the mechanisms; the quantified case studies are not reproduced here.

| ID | Area | TurbSim behavior | VentusGen behavior |
|---|---|---|---|
| [ND-01](#nd-01-iec-and-log-profiles-below-the-roughness-length) | IEC and LOG profiles below `Z0` | Negative log-law values | Floored at 0 |
| [ND-02](#nd-02-seed-value-int32_min-with-ranlux) | Seed value INT32_MIN (RANLUX) | Build dependent | Mapped to RANLUX seed 0 |
| [ND-03](#nd-03-coherence-scaling-for-height-varying-spectra) | Height-varying spectra | Off-diagonal `(s_i s_j)^(1/4)` scaling | Row scaling by `sqrt(s_i)` |
| [ND-04](#nd-04-hawc-factor_scaling-for-components-constant-in-time) | HAWC `factor_scaling` | `1/sigma` with five decimals | `1.0` and physical values |
| [ND-05](#nd-05-wndtwr-ti-and-hawc-factor_scaling-follow-the-output-frame) | WND/TWR `TI` and HAWC `factor_scaling` at non-zero flow angles | Streamline-frame sigma (pre-rotation) | Output-frame sigma (post-rotation) |

## ND-01 IEC and LOG profiles below the roughness length

**Trigger.** `WindProfileType = "IEC"` or `"LOG"` with a grid bottom below `Z0`. For the LOG profile
a non-zero stability correction can move the affected layer above `Z0`; in neutral conditions it is
the layer below `Z0`. A neutral grid whose bottom is at or above `Z0` does not trigger this entry.

**Mechanism.**

- TurbSim: extrapolates the log law below `Z0` for both profiles, and the formula can return negative
  wind speeds.
- VentusGen: floors both profiles at 0.

**Impact.** When the layer contains negative values, the full-field scale and offset are computed from
a different range on the two sides, so a pointwise int16 comparison of the whole field can be
misleading. The difference is confined to the layer where the log-law value is non-positive: below
`Z0` for the IEC profile and for the LOG profile in neutral conditions. With a stability correction
the LOG floor can start above `Z0`. Above that layer both sides follow the same log law.

**Alignment.** Compare only points at or above `Z0`, or avoid grids whose bottom is below `Z0`.
VentusGen keeps the floor at 0.

## ND-02 Seed value INT32_MIN with RANLUX

**Trigger.** `RandSeed1 = -2147483648` (INT32_MIN) with RANLUX.

**Mechanism.**

- TurbSim: `ABS(INT32_MIN)` wraps to INT32_MIN, and the `Int < 0` branch in `RLuxGo` does not assign
  `JSeed`, so its value is not defined. The resulting field is therefore not determined by the input
  alone, and the two reference builds tested here do not agree.
- VentusGen: maps the value to `abs(seed) & 0x7FFFFFFF`, which is RANLUX seed 0.

**Impact.** There is no stable TurbSim reference field for this seed, so it is not a suitable
baseline for comparison or regression. Other 32-bit seeds do not take this path.

**Alignment.** Use any other 32-bit seed.

## ND-03 Coherence scaling for height-varying spectra

**Trigger.** Models whose spectral values vary with height, for example NWTCUP, SMOOTH, WF_UPW,
WF_07D, WF_14D and API, or any user spectrum that varies with height. Models with uniform spectra
(IECKAI, IECVKM and NONE) are not affected.

**Mechanism.**

- TurbSim: multiplies the off-diagonal terms of the coherence Cholesky factor by `(s_i s_j)^(1/4)`.
- VentusGen: applies row scaling by `sqrt(s_i)`, which is the Veers and SRM formulation,
  `H = diag(sqrt(S)) * L`.
- For an off-diagonal term the two forms differ by the factor `(s_j / s_i)^(1/4)`. When `s_i = s_j`
  the two forms are identical.

**Impact.** For height-varying spectra the resulting coherence differs, so these models should not be
compared pointwise against an unpatched TurbSim binary. The difference is confined to the coherence
scaling; the rest of the generation path is the same.

**Alignment.** Apply a patch on the source code of TurbSim

```diff
--- TSsubs.f90
+++ TSsubs.f90
@@ -811,2 +811,2 @@
-!         TRH(Indx) = TRH(Indx) * SQRT( ABS( S(IFreq,I,IVec) ) )
-         TRH(Indx) = TRH(Indx) * SQRT( SQRT( ABS( S(IFreq,I,IVec) * S(IFreq,J,IVec) ) ) )
+         TRH(Indx) = TRH(Indx) * SQRT( ABS( S(IFreq,I,IVec) ) )
+!         TRH(Indx) = TRH(Indx) * SQRT( SQRT( ABS( S(IFreq,I,IVec) * S(IFreq,J,IVec) ) ) )
```

and compile it yourself, or compare with physical and statistical 
criteria such as PSD, coherence, RMS and variance ratios only.

**Upstream reference.** The scaling is discussed in OpenFAST issue 3375:
https://github.com/OpenFAST/openfast/issues/3375.

## ND-04 HAWC `factor_scaling` for components constant in time

**Trigger.** A velocity component whose temporal standard deviation is at or near zero, for example u
for `TurbModel = "NONE"`.

**Mechanism.**

- TurbSim: writes `ScaleFactors = FileSigmas / sigma` and falls back to 1.0 only when sigma is
  exactly zero. The factor is printed with five decimals.
- VentusGen: applies a tolerance, writes `1.0` when sigma is below it, and stores physical values in
  the bins.

**Impact.** For this near-zero-sigma trigger only the `.hawc` files and the related `-u`, `-v` and
`-w` binary files are affected; the `.bts` and `.wnd` writers are unaffected. When sigma is close to
zero the factor is large, so a reader that does not apply `factor_scaling` can reconstruct values far
from the physical ones. The five-decimal print also limits the precision that can be recovered from
the factor.

**Alignment.** When comparing `.hawc` files, apply each file's `factor_scaling` first and ignore the
factor line itself. For absolute values, use `.bts` or `.wnd`. The frame choice at non-zero flow
angles is covered by [ND-05](#nd-05-wndtwr-ti-and-hawc-factor_scaling-follow-the-output-frame).

## ND-05 WND/TWR TI and HAWC `factor_scaling` follow the output frame

**Trigger.** `HFlowAng` or `VFlowAng` is non-zero, for models that write `.wnd`, `.twr` or `.hawc`
output. At zero flow angles the streamline and output frames coincide and the values match.

**Mechanism.**

- TurbSim: computes `USig`, `VSig` and `WSig` at the hub from `V` before `AddMeanAndRotate` (the
  streamline frame) and uses them for the WND/TWR `TI` and the HAWC `ScaleFactors`. The data are
  written after the rotation.
- VentusGen: computes the hub sigma from the rotated field in the output writers, so the header and
  the stored data use the same (output) frame.
- Both formats use a reversible normalization: WND/TWR store `round(1000/TI * (u/UHub - 1))` and
  the `TI` header, while HAWC stores `(u - UHub) * FileSigma/sigma` and `sigma/FileSigma` in
  `factor_scaling`. The reconstructed field does not depend on which sigma was used; only the scale
  and the quantization do.

**Impact.** With non-zero flow angles the WND/TWR `TI` header, the HAWC `factor_scaling` line and
the raw bins differ, while the reconstructed fields agree. In a 9x9, 120 s, 10 deg check (IECKAI,
seed 42):

- at `HFlowAng = 10` the TurbSim `TI` header was unchanged from 0 deg and was 5.2% high for u and
  7.1% low for v relative to the stored field; the VentusGen header matched the stored field;
- WND raw values differed by up to 422 LSB but reconstructed values by at most 0.0028 m/s; HAWC
  reconstructed values differed by about 2e-5 m/s; BTS differed by at most 1 LSB and is not affected
  by this entry.

`.bts` is not affected because its scale and offset come from the field minimum and maximum, not
from sigma.

**Alignment.** Unscale each file with its own `TI` or `factor_scaling` before comparing; do not
compare the header values directly. Use `.bts` for absolute fields. Strict header and raw-value
compatibility with TurbSim would require the pre-rotation sigma, which VentusGen does not currently
provide.

**Scope.** This is a metadata and quantization difference, not a difference in the reconstructed
field. It is separate from [ND-04](#nd-04-hawc-factor_scaling-for-components-constant-in-time), which covers the near-zero-sigma fallback.

These entries apply to VentusGen 0.1.0 through 0.2.1.
