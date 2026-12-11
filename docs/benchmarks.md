# Performance

This page compares VentusGen v0.1.0 with TurbSim on one Windows machine. It is
not a specification: every point is the **arithmetic mean of three runs** of a
120 s case, and the numbers depend on the CPU, GPU, compiler, runtime and
background load.

## Test setup

| Item | Value |
|---|---|
| CPU | AMD Zen 5 9950X, 16 physical cores, 32 logical cores |
| GPU | NVIDIA GeForce RTX 4090, 24 GB, driver 610.88 |
| OS | Windows 11 26H2 |
| Case | `IECKAI`, NTM, class B, `URef = 10.59 m/s`, `HubHt = 150 m`, `AnalysisTime = 120 s`, `RandSeed = 42`, `WrADFF` only |
| Grids | 9x9, 17x17, 25x25, 33x33, 41x41, 49x49 (square) |
| Repetitions | three runs per point, arithmetic mean, no warm-up |

Both programs read the same `.inp` deck. VentusGen generated its TOML deck from
that file with `-g` and only changed `Parallelism`; TurbSim used
`OMP_NUM_THREADS` for the OpenMP build.

## Builds

| Build | Details |
|---|---|
| TurbSim v4.1.2 (official) | Windows binary from OpenFAST v4.1.2; Intel Fortran compiler 2021.12; serial |
| TurbSim v5.0.0 (official) | Windows binary from OpenFAST v5.0.0; Intel Fortran Essentials 2025.3.0.333; serial |
| TurbSim v5.0.0-6e10343a (self-built) | development build of the TurbSim v5.0.0 branch at commit `6e10343a` with the upstream OpenMP fix (OpenFAST [PR #3526](https://github.com/OpenFAST/openfast/pull/3526) / [issue #3273](https://github.com/OpenFAST/openfast/issues/3273); the fix predates this build); built by the VentusGen maintainer with Intel oneAPI 2025.0.4; 1, 8 and 16 threads |
| VentusGen v0.1.0 (CPU) | LLVM Clang 22.1.3, 64-bit release, single precision, BLAS `NONE` (Eigen internal) |
| VentusGen v0.1.0 (CUDA) | MSVC 19.52.37029, CUDA 13.4.92, 64-bit release, single precision, BLAS `NONE`; 1 and 4 streams |

The two official TurbSim binaries use different Intel Fortran compilers (v4.1.2:
2021.12; v5.0.0: Intel Fortran Essentials 2025.3.0.333). The self-built OpenMP
build uses oneAPI 2025.0.4, which predates the slow `exp()` path observed in
2025.3 and later; it is the primary baseline for the 8 and 16 thread comparison.
TurbSim v4.1.2 is slightly faster single-threaded at 33x33 (8.64 s vs 8.91 s) and
at 49x49 (65.21 s vs 66.47 s).

A second self-built build with oneAPI 2026.0.0 was slower at the same commit in
an earlier session (single runs): 49x49 single-thread 100.9 s, 8 threads 18.8 s,
16 threads 14.6 s. It is not plotted. The official v5.0.0 build, which uses the
2025.3 runtime, is affected by the same slow `exp()` path.

## How the numbers were measured

- **wall time** is the time between process start and exit, including process
  startup.
- **averaging** is the arithmetic mean of the three measured runs per point;
  the individual runs are listed at the end of this page.
- 1T runs use one thread. 8T and 16T runs use `OMP_NUM_THREADS=8`/`16` and
  `MKL_NUM_THREADS=1` for TurbSim, and `Parallelism = 8`/`16` for VentusGen.
  The machine has 16 physical cores and 32 logical processors, so 16T is the
  physical-core limit.
- VentusGen CUDA runs use `Parallelism = 1` for the 1-stream row and `Parallelism = 0`
  for the 4-stream row; the CUDA build maps 0 to four streams.

`MKL_NUM_THREADS=1` is there so that an "8T" TurbSim run uses exactly eight
worker threads instead of eight OpenMP threads plus an unknown number of MKL
threads. A control run at 41x41 with `MKL_NUM_THREADS=8` and with MKL left at
its default gave 9.41 s and 9.25 s against 9.49 s with `MKL=1` (single runs in
the same session). The difference is within the run-to-run noise of this
machine, and the CPU time was about 56 s in all three cases: at this size the
TurbSim time is dominated by its own OpenMP loops, not by MKL threading.

## Wall time [s]

| Build | 9x9 | 17x17 | 25x25 | 33x33 | 41x41 | 49x49 |
|---|---:|---:|---:|---:|---:|---:|
| TurbSim v4.1.2 | 0.086 | 0.540 | 2.432 | 8.644 | 26.023 | 65.212 |
| TurbSim v5.0.0 | 0.127 | 0.919 | 4.614 | 15.885 | 42.733 | 100.167 |
| TurbSim v5.0.0-6e10343a (1T) | 0.093 | 0.480 | 2.267 | 8.909 | 26.482 | 66.465 |
| TurbSim v5.0.0-6e10343a (8T) | 0.066 | 0.222 | 0.723 | 2.385 | 7.010 | 15.480 |
| TurbSim v5.0.0-6e10343a (16T) | 0.066 | 0.201 | 0.656 | 2.128 | 6.384 | 13.959 |
| VentusGen v0.1.0 (1T) | 0.066 | 0.269 | 1.347 | 6.315 | 20.153 | 59.341 |
| VentusGen v0.1.0 (8T) | 0.046 | 0.127 | 0.384 | 1.444 | 4.084 | 11.183 |
| VentusGen v0.1.0 (16T) | 0.045 | 0.127 | 0.317 | 1.330 | 3.575 | 9.601 |
| VentusGen v0.1.0 (CUDA, 1 stream) | 0.325 | 0.440 | 0.636 | 0.955 | 1.369 | 2.129 |
| VentusGen v0.1.0 (CUDA, 4 streams) | 0.312 | 0.373 | 0.495 | 0.746 | 1.112 | 1.643 |

## Figures

![Wall time versus square grid side](figures/time-vs-n.png)

## Notes on the comparison

- **Why v4.1.2 and v5.0.0 are included.** The official v5.0.0 build is slower in
  this case. The `exp()` underflow issue described below is a possible
  contributor. TurbSim v4.1.2 uses the older 2021.12 compiler and is not
  affected. The self-built 2025.0.4 build is the multithreaded baseline;
  TurbSim v4.1.2 is slightly faster single-threaded at 49x49. Both are included
  so that the comparison is not limited to the affected official v5.0.0 build.
- **Toolchain differs between the builds.** v4.1.2 uses Intel Fortran 2021.12,
  the official v5.0.0 uses Intel Fortran Essentials 2025.3.0.333, and the
  self-built OpenMP build uses Intel oneAPI 2025.0.4. The official v5.0.0
  (2025.3) and a 2026.0.0 build of the same source are affected by the slow `exp()`
  path described below; the 2025.0.4 build predates it. This page does not
  separate code version from compiler/runtime beyond the measurements shown here,
  and makes no claim about the cause of the difference.
- **A reported `exp()` underflow path.** The maintainer has published a detailed
  observation: TurbSim calls `exp()` heavily in the coherence-matrix
  computation, and profiling with VTune and VerySleepy showed that underflowing
  calls enter an expensive runtime error-handling path. Manually flushing
  results below the smallest normal number to zero removes that path; in the
  maintainer's usual test cases this made the code roughly 30% to 50% faster
  without changing the results. It was observed with oneAPI 2025.3 and
  later (2025.0.1 and 2025.0.4 were fine), and no compiler option was found at
  the time of that report to disable it.
  See [OpenFAST #3427](https://github.com/OpenFAST/openfast/issues/3427#issuecomment-5294215816).
  A 2026.0.0 build with `/Qimf-use-svml:true:exp` was faster than the plain
  2026.0.0 build (single runs: 33x33 single-thread 9.4 s; 49x49 8T/16T
  15.4/14.1 s) but still slower than the 2025.0.4 build; it is not plotted.
- **No scaled curves.** The self-built OpenMP build is measured directly at 1,
  8 and 16 threads. No derived or scaled curves are shown in the figures.
- **Small grids.** At 9x9 the total time is below 0.4 s and process startup
  dominates; these points are not useful for comparing throughput.

## Summary

On this machine and case, with three runs per point, averaged:

- With 16 threads (the physical-core count), VentusGen v0.1.0 was 1.45x faster
  than the 16-thread TurbSim build at 49x49 (9.6 s vs 14.0 s).
- With 8 threads, VentusGen v0.1.0 was 1.38x faster than the 8-thread TurbSim
  build at 49x49 (11.2 s vs 15.5 s).
- Single-threaded, VentusGen v0.1.0 was 1.12x faster than the self-built
  2025.0.4 build, 1.10x faster than TurbSim v4.1.2, and 1.69x faster than the
  official TurbSim v5.0.0 at 49x49.
- At 49x49, the CUDA builds took 1.6 s (4 streams) and 2.1 s (1 stream). The
  4-stream build was 5.8x faster than VentusGen's 16-thread CPU build, 6.8x
  faster than its 8-thread build, and 8.5x faster than the 16-thread TurbSim
  build; the 1-stream build was 4.5x/5.3x/6.6x.

## Individual run data

The table lists each run's wall time in seconds. The main table uses the
arithmetic mean of the three runs. No run was discarded. Run-to-run spread is
visible at 49x49, for example the first 1-stream CUDA run is colder (2.551 s vs
1.921/1.916 s) and VentusGen's single-thread 49x49 runs span 55.96 to 61.50 s.

| Build | Grid | Run 1 | Run 2 | Run 3 | Mean |
|---|---:|---:|---:|---:|---:|
| TurbSim v4.1.2 | 9x9 | 0.087 | 0.086 | 0.086 | 0.086 |
| TurbSim v4.1.2 | 17x17 | 0.534 | 0.533 | 0.553 | 0.540 |
| TurbSim v4.1.2 | 25x25 | 2.424 | 2.429 | 2.444 | 2.432 |
| TurbSim v4.1.2 | 33x33 | 8.646 | 8.645 | 8.642 | 8.644 |
| TurbSim v4.1.2 | 41x41 | 25.870 | 26.066 | 26.133 | 26.023 |
| TurbSim v4.1.2 | 49x49 | 65.329 | 65.267 | 65.040 | 65.212 |
| TurbSim v5.0.0 | 9x9 | 0.128 | 0.127 | 0.127 | 0.127 |
| TurbSim v5.0.0 | 17x17 | 0.918 | 0.918 | 0.920 | 0.919 |
| TurbSim v5.0.0 | 25x25 | 4.621 | 4.622 | 4.600 | 4.614 |
| TurbSim v5.0.0 | 33x33 | 15.873 | 15.891 | 15.890 | 15.885 |
| TurbSim v5.0.0 | 41x41 | 42.478 | 42.856 | 42.865 | 42.733 |
| TurbSim v5.0.0 | 49x49 | 98.318 | 100.069 | 102.115 | 100.167 |
| TurbSim v5.0.0-6e10343a (1T) | 9x9 | 0.086 | 0.106 | 0.086 | 0.093 |
| TurbSim v5.0.0-6e10343a (1T) | 17x17 | 0.473 | 0.494 | 0.472 | 0.480 |
| TurbSim v5.0.0-6e10343a (1T) | 25x25 | 2.259 | 2.282 | 2.261 | 2.267 |
| TurbSim v5.0.0-6e10343a (1T) | 33x33 | 8.894 | 8.938 | 8.894 | 8.909 |
| TurbSim v5.0.0-6e10343a (1T) | 41x41 | 26.301 | 26.617 | 26.529 | 26.482 |
| TurbSim v5.0.0-6e10343a (1T) | 49x49 | 66.517 | 67.826 | 65.052 | 66.465 |
| TurbSim v5.0.0-6e10343a (8T) | 9x9 | 0.066 | 0.066 | 0.066 | 0.066 |
| TurbSim v5.0.0-6e10343a (8T) | 17x17 | 0.229 | 0.208 | 0.229 | 0.222 |
| TurbSim v5.0.0-6e10343a (8T) | 25x25 | 0.738 | 0.716 | 0.716 | 0.723 |
| TurbSim v5.0.0-6e10343a (8T) | 33x33 | 2.386 | 2.386 | 2.384 | 2.385 |
| TurbSim v5.0.0-6e10343a (8T) | 41x41 | 7.065 | 6.943 | 7.023 | 7.010 |
| TurbSim v5.0.0-6e10343a (8T) | 49x49 | 15.389 | 15.639 | 15.413 | 15.480 |
| TurbSim v5.0.0-6e10343a (16T) | 9x9 | 0.066 | 0.066 | 0.066 | 0.066 |
| TurbSim v5.0.0-6e10343a (16T) | 17x17 | 0.208 | 0.188 | 0.208 | 0.201 |
| TurbSim v5.0.0-6e10343a (16T) | 25x25 | 0.656 | 0.657 | 0.655 | 0.656 |
| TurbSim v5.0.0-6e10343a (16T) | 33x33 | 2.127 | 2.149 | 2.107 | 2.128 |
| TurbSim v5.0.0-6e10343a (16T) | 41x41 | 6.544 | 6.427 | 6.182 | 6.384 |
| TurbSim v5.0.0-6e10343a (16T) | 49x49 | 13.881 | 13.979 | 14.015 | 13.959 |
| VentusGen v0.1.0 (1T) | 9x9 | 0.066 | 0.066 | 0.066 | 0.066 |
| VentusGen v0.1.0 (1T) | 17x17 | 0.269 | 0.269 | 0.268 | 0.269 |
| VentusGen v0.1.0 (1T) | 25x25 | 1.327 | 1.326 | 1.388 | 1.347 |
| VentusGen v0.1.0 (1T) | 33x33 | 6.330 | 6.309 | 6.308 | 6.315 |
| VentusGen v0.1.0 (1T) | 41x41 | 21.321 | 19.588 | 19.549 | 20.153 |
| VentusGen v0.1.0 (1T) | 49x49 | 60.559 | 55.964 | 61.501 | 59.341 |
| VentusGen v0.1.0 (8T) | 9x9 | 0.046 | 0.045 | 0.046 | 0.046 |
| VentusGen v0.1.0 (8T) | 17x17 | 0.128 | 0.126 | 0.127 | 0.127 |
| VentusGen v0.1.0 (8T) | 25x25 | 0.371 | 0.371 | 0.411 | 0.384 |
| VentusGen v0.1.0 (8T) | 33x33 | 1.409 | 1.472 | 1.449 | 1.444 |
| VentusGen v0.1.0 (8T) | 41x41 | 4.016 | 4.179 | 4.056 | 4.084 |
| VentusGen v0.1.0 (8T) | 49x49 | 11.283 | 11.134 | 11.132 | 11.183 |
| VentusGen v0.1.0 (16T) | 9x9 | 0.046 | 0.045 | 0.044 | 0.045 |
| VentusGen v0.1.0 (16T) | 17x17 | 0.127 | 0.127 | 0.126 | 0.127 |
| VentusGen v0.1.0 (16T) | 25x25 | 0.310 | 0.310 | 0.330 | 0.317 |
| VentusGen v0.1.0 (16T) | 33x33 | 1.329 | 1.350 | 1.312 | 1.330 |
| VentusGen v0.1.0 (16T) | 41x41 | 3.523 | 3.519 | 3.684 | 3.575 |
| VentusGen v0.1.0 (16T) | 49x49 | 9.654 | 9.643 | 9.506 | 9.601 |
| VentusGen v0.1.0 (CUDA, 1 stream) | 9x9 | 0.354 | 0.310 | 0.310 | 0.325 |
| VentusGen v0.1.0 (CUDA, 1 stream) | 17x17 | 0.455 | 0.433 | 0.433 | 0.440 |
| VentusGen v0.1.0 (CUDA, 1 stream) | 25x25 | 0.676 | 0.615 | 0.616 | 0.636 |
| VentusGen v0.1.0 (CUDA, 1 stream) | 33x33 | 0.980 | 0.942 | 0.942 | 0.955 |
| VentusGen v0.1.0 (CUDA, 1 stream) | 41x41 | 1.411 | 1.348 | 1.349 | 1.369 |
| VentusGen v0.1.0 (CUDA, 1 stream) | 49x49 | 2.551 | 1.921 | 1.916 | 2.129 |
| VentusGen v0.1.0 (CUDA, 4 streams) | 9x9 | 0.313 | 0.311 | 0.312 | 0.312 |
| VentusGen v0.1.0 (CUDA, 4 streams) | 17x17 | 0.373 | 0.373 | 0.373 | 0.373 |
| VentusGen v0.1.0 (CUDA, 4 streams) | 25x25 | 0.495 | 0.495 | 0.495 | 0.495 |
| VentusGen v0.1.0 (CUDA, 4 streams) | 33x33 | 0.739 | 0.739 | 0.759 | 0.746 |
| VentusGen v0.1.0 (CUDA, 4 streams) | 41x41 | 1.127 | 1.105 | 1.104 | 1.112 |
| VentusGen v0.1.0 (CUDA, 4 streams) | 49x49 | 1.657 | 1.635 | 1.637 | 1.643 |
