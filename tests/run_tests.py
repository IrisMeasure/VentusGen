#!/usr/bin/env python3
"""VentusGen end-to-end smoke tests.

Runs the built VentusGen executable on small input decks and checks the files
it writes: presence, sizes, .bts header fields and basic statistics.

Two cases depend on the build flavors and skip themselves otherwise: the Philox
MANN deck runs only on a CUDA build (a ``--version`` probe decides), and the CPU
build rejection of ``pRNG="PHILOX"`` runs only on a non-CUDA build.

Only the Python standard library is used, so no ``uv sync`` is needed.  The
script does **not** switch interpreters on its own: pass ``--venv`` to re-run
under the repository ``.venv``, or invoke that interpreter directly.
Python >= 3.12 is required (3.9/3.10 are end-of-life; ``pyproject.toml``
declares the same floor).

Usage:
    python tests/run_tests.py --exe cmake-build-win-msvc/VentusGen.exe
    python tests/run_tests.py --exe <path> --case ieckai_9x9 -v
    python tests/run_tests.py --exe <path> --venv

Generated files are kept under ``tests/_tmp/<label>/<case>/`` and are never
deleted by this script; remove them manually when no longer needed.  ``<label>``
defaults to the executable's directory name so that different builds do not
overwrite each other.

Exit status: 0 = all selected cases passed, 1 = at least one check failed,
2 = bad usage.
"""

from __future__ import annotations

import argparse
import array
import math
import shlex
import shutil
import struct
import subprocess
import sys
import time
from dataclasses import dataclass, field
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
CASES_DIR = Path(__file__).resolve().parent / "cases"
DEFAULT_TMP_ROOT = Path(__file__).resolve().parent / "_tmp"
MIN_PYTHON = (3, 12)
DEFAULT_TIMEOUT_S = 300

# Expected writers for the smoke decks (all output switches are enabled).
SMOKE_OUTPUTS = (
    ".bts",
    ".wnd",
    ".hawc",
    ".bin",
    ".dat",
    ".hh",
    ".twr",
    ".u",
    ".v",
    ".w",
    "-u.bin",
    "-v.bin",
    "-w.bin",
)

ALL_CASES = (
    "ieckai_9x9",
    "none_9x9",
    "api_profile",
    "richno_9x9",
    "legacy_inp_compat",
    "defaulted_equivalence",
    "richno_default",
    "non_iec_hh_keys",
    "cli_contract",
    "malformed_input",
    "philox_mann",
    "philox_cpu_reject",
)


# ---------------------------------------------------------------------------
# Interpreter / venv handling
# ---------------------------------------------------------------------------
def venv_python() -> Path:
    """Path of the repository venv interpreter (may not exist)."""
    venv_dir = REPO_ROOT / ".venv"
    return venv_dir / ("Scripts/python.exe" if sys.platform == "win32" else "bin/python")


def maybe_use_venv(argv: list[str]) -> None:
    """Honour an explicit --venv: re-run under the repository venv interpreter.

    Nothing happens unless --venv was passed; the default is to use whatever
    interpreter started this script.
    """
    if "--venv" not in argv:
        return
    target = venv_python()
    if not target.is_file():
        sys.exit(f"error: --venv was requested but {target} does not exist")
    try:
        # sys.prefix is the venv root inside a venv; comparing it (instead of
        # sys.executable) also works when .venv/bin/python is a symlink, which
        # is the normal layout on macOS.
        if Path(sys.prefix).resolve() == (REPO_ROOT / ".venv").resolve():
            return
    except OSError:
        pass
    print(f"[venv] re-running under {target}", flush=True)
    # Spawn a child instead of os.exec*(): on Windows exec* with redirected
    # stdio handles crashes the interpreter (0xC0000005), and the child form
    # keeps the exit code unambiguous on both platforms.  --venv is stripped
    # from the child command line so the child does not re-run itself.
    child_argv = [arg for arg in argv if arg != "--venv"]
    sys.exit(subprocess.call([str(target), str(Path(__file__).resolve()), *child_argv]))


def require_python(argv: list[str]) -> None:
    """Refuse to run on an end-of-life interpreter; point at the repo venv."""
    if sys.version_info >= MIN_PYTHON:
        return
    lines = [
        f"error: Python {MIN_PYTHON[0]}.{MIN_PYTHON[1]}+ is required, "
        f"this interpreter is {sys.version.split()[0]}"
    ]
    target = venv_python()
    if target.is_file():
        command = [str(target), str(Path(__file__).resolve()), *argv]
        printable = subprocess.list2cmdline(command) if sys.platform == "win32" else shlex.join(command)
        lines.append(f"note: the repository .venv looks usable, re-run with:\n  {printable}")
    sys.exit("\n".join(lines))


# ---------------------------------------------------------------------------
# Check bookkeeping
# ---------------------------------------------------------------------------
@dataclass
class Case:
    name: str
    checks: int = 0
    failures: int = 0
    lines: list[str] = field(default_factory=list)

    def check(self, ok: bool, what: str) -> bool:
        self.checks += 1
        if not ok:
            self.failures += 1
        self.lines.append(f"    [{'ok' if ok else 'FAIL'}] {what}")
        return ok

    def note(self, text: str) -> None:
        self.lines.append(f"           {text}")


# ---------------------------------------------------------------------------
# Running the program
# ---------------------------------------------------------------------------
def run_program(
    case: Case,
    exe: Path,
    args: list[str],
    cwd: Path,
    timeout_s: int,
) -> tuple[int | None, str, str, int]:
    """Run *exe* with stdout/stderr redirected to files (no pipes involved).

    Returns (exit code or None, stdout text, stderr text, start time in ns).
    """
    cwd.mkdir(parents=True, exist_ok=True)
    out_path = cwd / "stdout.txt"
    err_path = cwd / "stderr.txt"
    start_ns = time.time_ns()
    try:
        with open(out_path, "w", encoding="utf-8", errors="replace") as out_f, open(
            err_path, "w", encoding="utf-8", errors="replace"
        ) as err_f:
            proc = subprocess.run(
                [str(exe), *args],
                cwd=str(cwd),
                stdout=out_f,
                stderr=err_f,
                timeout=timeout_s,
                check=False,
            )
        rc: int | None = proc.returncode
    except subprocess.TimeoutExpired:
        case.check(False, f"process finished within {timeout_s} s (timed out)")
        rc = None
    except OSError as exc:
        case.check(False, f"process could be launched ({exc})")
        rc = None
    return rc, _read_text(out_path), _read_text(err_path), start_ns


def _read_text(path: Path) -> str:
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def stage_input(case: Case, src: Path, workdir: Path) -> Path | None:
    workdir.mkdir(parents=True, exist_ok=True)
    dst = workdir / src.name
    try:
        shutil.copyfile(src, dst)
    except OSError as exc:
        case.check(False, f"input deck {src.name} staged ({exc})")
        return None
    return dst


def check_fresh(case: Case, path: Path, start_ns: int, allow_empty: bool) -> bool:
    """File exists, has the expected size and was written by this run."""
    try:
        stat = path.stat()
    except OSError:
        return case.check(False, f"output {path.name} exists")
    fresh = stat.st_mtime_ns >= start_ns - 2_000_000_000
    size_ok = allow_empty or stat.st_size > 0
    ok = size_ok and fresh
    detail = "present" if allow_empty else "non-empty"
    reason = "" if ok else (" (stale: not rewritten by this run)" if not fresh else " (empty)")
    return case.check(ok, f"output {path.name} is {detail}{reason}")


def probe_cuda(exe: Path, cwd: Path, timeout_s: int) -> bool:
    """True when ``exe --version`` advertises CUDA, i.e. this is a CUDA build."""
    probe = Case("preflight")
    rc, stdout, _stderr, _start = run_program(probe, exe, ["--version"], cwd / "_preflight", timeout_s)
    return rc == 0 and "CUDA:" in stdout


# ---------------------------------------------------------------------------
# .bts reader (little-endian, matches src/io/output/turbsim_bts.h)
# ---------------------------------------------------------------------------
@dataclass
class Bts:
    file_id: int
    nz: int
    ny: int
    ntower: int
    ntimes: int
    z_res: float
    y_res: float
    dt: float
    u_hub: float
    z_hub: float
    z_bottom: float
    scale: tuple[float, float, float]
    offset: tuple[float, float, float]
    desc: str
    n_points: int
    n_dof: int
    data: array.array


def read_bts(path: Path) -> Bts:
    raw = path.read_bytes()
    if len(raw) < 70:
        raise ValueError(f"{path.name}: file shorter than the 70-byte fixed header")
    (file_id,) = struct.unpack_from("<h", raw, 0)
    nz, ny, ntower, ntimes = struct.unpack_from("<iiii", raw, 2)
    z_res, y_res, dt, u_hub, z_hub, z_bottom = struct.unpack_from("<ffffff", raw, 18)
    scales = struct.unpack_from("<ffffff", raw, 42)
    (desc_len,) = struct.unpack_from("<i", raw, 66)
    offset = 70
    if desc_len < 0 or offset + desc_len > len(raw):
        raise ValueError(f"{path.name}: description length {desc_len} out of range")
    desc = raw[offset : offset + desc_len].decode("ascii", "replace")
    offset += desc_len

    n_points = nz * ny + ntower
    n_dof = 3 * n_points
    expected = offset + ntimes * n_dof * 2
    if len(raw) != expected:
        raise ValueError(f"{path.name}: size {len(raw)} != expected {expected}")

    data = array.array("h")
    data.frombytes(raw[offset:])
    if sys.byteorder == "big":
        data.byteswap()
    return Bts(
        file_id=file_id,
        nz=nz,
        ny=ny,
        ntower=ntower,
        ntimes=ntimes,
        z_res=z_res,
        y_res=y_res,
        dt=dt,
        u_hub=u_hub,
        z_hub=z_hub,
        z_bottom=z_bottom,
        scale=(scales[0], scales[2], scales[4]),
        offset=(scales[1], scales[3], scales[5]),
        desc=desc,
        n_points=n_points,
        n_dof=n_dof,
        data=data,
    )


def component_stats(bts: Bts, comp: int) -> dict[str, float]:
    """Dequantized statistics of one component.

    The mean/std are computed on the raw int16 values (two passes, so a
    time-constant component reports exactly zero instead of cancellation noise)
    and converted to physical units at the end.
    """
    scale = bts.scale[comp]
    offset = bts.offset[comp]
    values = bts.data[comp::3]  # every point of every time step, in order
    count = len(values)
    mean_raw = sum(values) / count
    dev2 = sum((v - mean_raw) ** 2 for v in values)
    std_raw = math.sqrt(dev2 / count)

    column_stdevs = []
    for point in range(bts.n_points):
        column = bts.data[3 * point + comp :: bts.n_dof]
        column_mean = sum(column) / len(column)
        column_dev2 = sum((v - column_mean) ** 2 for v in column)
        column_stdevs.append(math.sqrt(column_dev2 / len(column)))

    return {
        "mean": (mean_raw - offset) / scale,
        "std": std_raw / scale,
        "min": (min(values) - offset) / scale,
        "max": (max(values) - offset) / scale,
        "col_std_min": min(column_stdevs) / abs(scale),
        "col_std_max": max(column_stdevs) / abs(scale),
    }


# ---------------------------------------------------------------------------
# Cross-run comparison
# ---------------------------------------------------------------------------
def drop_key(text: str, key: str) -> str:
    """Remove one ``key = value`` line from a deck."""
    kept: list[str] = []
    for line in text.splitlines():
        if "=" in line and line.split("=", 1)[0].strip() == key:
            continue
        kept.append(line)
    return "\n".join(kept) + "\n"


def drop_table(text: str, title: str) -> str:
    """Remove one ``["title"]`` block (header plus its keys) from a deck."""
    header = f'["{title}"]'
    kept: list[str] = []
    skipping = False
    for line in text.splitlines():
        stripped = line.strip()
        if stripped.startswith("["):
            skipping = stripped == header
        if not skipping:
            kept.append(line)
    return "\n".join(kept) + "\n"


def compare_fields(case: Case, a: Bts, b: Bts, label: str = "") -> None:
    """Two .bts files carry the same geometry, quantization and int16 payload."""
    prefix = f"{label}: " if label else ""
    case.check(
        (a.nz, a.ny, a.ntower, a.ntimes) == (b.nz, b.ny, b.ntower, b.ntimes),
        f"{prefix}same grid and time dimensions",
    )
    case.check(
        (a.dt, a.z_res, a.y_res) == (b.dt, b.z_res, b.y_res),
        f"{prefix}same spacing and time step",
    )
    case.check(
        (a.u_hub, a.z_hub, a.z_bottom) == (b.u_hub, b.z_hub, b.z_bottom),
        f"{prefix}same hub/bottom geometry",
    )
    case.check(a.scale == b.scale and a.offset == b.offset, f"{prefix}identical quantization scale/offset")
    case.check(a.n_dof == b.n_dof and len(a.data) == len(b.data), f"{prefix}same payload size")

    identical = sum(1 for x, y in zip(a.data, b.data) if x == y) if len(a.data) == len(b.data) else 0
    total = max(len(a.data), len(b.data))
    case.check(identical == total and total == len(a.data), f"{prefix}all {len(a.data)} int16 samples identical ({identical})")
    case.note(f"{prefix}n_identical/n_total = {identical}/{total}")


# ---------------------------------------------------------------------------
# Cases
# ---------------------------------------------------------------------------
def case_smoke(args: argparse.Namespace, cwd: Path, deck: Path, profile: str) -> None:
    case = Case(args.case_name)
    workdir = cwd / args.case_name
    local_deck = stage_input(case, deck, workdir)
    if local_deck is None:
        args.results.append(case)
        return

    rc, stdout, stderr, start_ns = run_program(case, args.exe, [str(local_deck)], workdir, args.timeout)
    case.check(rc == 0, f"exit code == 0 (got {rc})")

    stem = local_deck.stem
    for suffix in SMOKE_OUTPUTS:
        check_fresh(case, workdir / f"{stem}{suffix}", start_ns, allow_empty=(suffix == ".twr"))

    bts_path = workdir / f"{stem}.bts"
    try:
        bts = read_bts(bts_path)
    except (OSError, ValueError) as exc:
        case.check(False, f"read .bts ({exc})")
        args.results.append(case)
        return
    case.check(True, "read .bts")

    case.check(bts.file_id == 8, f"file id == 8, periodic (got {bts.file_id})")
    case.check(bts.nz == 9 and bts.ny == 9, f"grid is 9x9 (got {bts.nz}x{bts.ny})")
    case.check(bts.ntower == 0, f"no tower points for an odd 9x9 grid (got {bts.ntower})")
    case.check(bts.ntimes == 2400, f"n_times == 2400 (got {bts.ntimes})")
    case.check(abs(bts.dt - 0.05) < 1e-6, f"dt == 0.05 s (got {bts.dt:.8f})")
    case.check(abs(bts.z_bottom - 5.0) < 1e-3, f"z_bottom == 5 m (got {bts.z_bottom:.6f})")
    case.check(abs(bts.u_hub - 25.0) < 1e-3, f"u_hub == 25 m/s (got {bts.u_hub:.6f})")
    case.check("VentusGen v" in bts.desc, "description mentions VentusGen")
    case.check(
        all(math.isfinite(s) and s != 0.0 for s in bts.scale)
        and all(math.isfinite(o) for o in bts.offset),
        "scale/offset finite and non-zero for all components",
    )

    stats = {name: component_stats(bts, i) for i, name in enumerate("uvw")}
    for name, s in stats.items():
        case.note(
            f"{name}: mean={s['mean']:10.5f} std={s['std']:9.5f} "
            f"col_std=[{s['col_std_min']:8.5f}, {s['col_std_max']:8.5f}] "
            f"range=[{s['min']:10.4f}, {s['max']:10.4f}]"
        )

    if profile == "ieckai":
        case.check(1.5 < stats["u"]["col_std_min"] and stats["u"]["col_std_max"] < 8.0,
                   f"u temporal std per point in [1.5, 8] m/s "
                   f"(got [{stats['u']['col_std_min']:.4f}, {stats['u']['col_std_max']:.4f}])")
        case.check(1.0 < stats["v"]["col_std_min"] and stats["v"]["col_std_max"] < 6.0,
                   f"v temporal std per point in [1.0, 6] m/s "
                   f"(got [{stats['v']['col_std_min']:.4f}, {stats['v']['col_std_max']:.4f}])")
        case.check(0.5 < stats["w"]["col_std_min"] and stats["w"]["col_std_max"] < 5.0,
                   f"w temporal std per point in [0.5, 5] m/s "
                   f"(got [{stats['w']['col_std_min']:.4f}, {stats['w']['col_std_max']:.4f}])")
        case.check(abs(stats["v"]["mean"]) < 0.05 and abs(stats["w"]["mean"]) < 0.05,
                   f"v/w global mean close to zero (got {stats['v']['mean']:.6f} / {stats['w']['mean']:.6f})")
    elif profile == "none":
        case.check(stats["v"]["min"] == 0.0 and stats["v"]["max"] == 0.0,
                   f"v is exactly zero (range [{stats['v']['min']:.6f}, {stats['v']['max']:.6f}])")
        case.check(stats["w"]["min"] == 0.0 and stats["w"]["max"] == 0.0,
                   f"w is exactly zero (range [{stats['w']['min']:.6f}, {stats['w']['max']:.6f}])")
        case.check(stats["u"]["col_std_max"] < 1e-9,
                   f"u is constant in time (max point std {stats['u']['col_std_max']:.3e})")
        case.check(stats["u"]["std"] > 1.0,
                   f"u varies with height, mean profile present (std {stats['u']['std']:.4f})")
    else:
        case.check(False, f"unknown smoke profile '{profile}'")

    args.results.append(case)


def rewrite_assignment(text: str, key: str, value: str) -> str:
    """Replace one ``key = value`` assignment in a TOML deck, keeping the rest."""
    out: list[str] = []
    for line in text.splitlines():
        stripped = line.lstrip()
        if stripped and not stripped.startswith("#") and stripped.startswith(key):
            equals = stripped.find("=")
            if equals != -1:
                indent = line[: len(line) - len(stripped)]
                out.append(f"{indent}{key} = {value}")
                continue
        out.append(line)
    return "\n".join(out) + "\n"


def case_api_profile(args: argparse.Namespace, cwd: Path) -> None:
    """The API mean profile must keep U(RefHt) = URef.

    TurbSim's API branch is URef * (1 + 0.0573*sqrt(1 + 0.15*URef)*ln(z/RefHt)).
    Dropping the leading 1 makes U(RefHt) zero, so a NONE run isolates the mean
    profile on every regular-grid height and an API run checks the scalar path
    reached the API spectrum: with the old formula u10 = profile(10) = 0 made
    the u-component PSD vanish.
    """
    case = Case(args.case_name)
    root = cwd / args.case_name
    uref = 10.59
    ref_ht = 10.0
    factor = 0.0573 * math.sqrt(1.0 + 0.15 * uref)

    def expected_u(z: float) -> float:
        return uref * (1.0 + factor * math.log(z / ref_ht))

    switches = ("WrBHHTP", "WrFHHTP", "WrADHH", "WrBLFF", "WrADTWR", "WrHAWCFF", "WrFMTFF")

    def write_deck(text: str, name: str) -> Path:
        workdir = root / name
        workdir.mkdir(parents=True, exist_ok=True)
        deck = workdir / "deck.toml"
        deck.write_text(text, encoding="utf-8", newline="\n")
        return deck

    # NONE isolates the profile: every point at a given height has the same u.
    none_text = (CASES_DIR / "none_9x9.toml").read_text(encoding="utf-8")
    for switch in switches:
        none_text = rewrite_assignment(none_text, switch, "false")
    none_text = rewrite_assignment(none_text, "WindProfileType", '"API"')
    none_text = rewrite_assignment(none_text, "RefHt", str(ref_ht))
    none_text = rewrite_assignment(none_text, "URef", str(uref))
    none_text = rewrite_assignment(none_text, "RICH_NO", "0.0")
    none_workdir = root / "none_profile"
    rc, _stdout, _stderr, _start = run_program(
        case, args.exe, [str(write_deck(none_text, "none_profile"))], none_workdir, args.timeout
    )
    case.check(rc == 0, f"NONE + API profile: exit code == 0 (got {rc})")
    try:
        none_bts = read_bts(none_workdir / "deck.bts")
        case.check(True, "NONE + API profile: read .bts")
    except (OSError, ValueError) as exc:
        case.check(False, f"NONE + API profile: read .bts ({exc})")
        none_bts = None

    if none_bts is not None:
        expected_hub = expected_u(none_bts.z_hub)
        case.check(
            abs(none_bts.u_hub - expected_hub) <= 1e-4,
            f"NONE + API profile: header u_hub == {expected_hub:.6f} m/s (got {none_bts.u_hub:.6f})",
        )
        max_err = 0.0
        for iz in range(none_bts.nz):
            z = none_bts.z_bottom + iz * none_bts.z_res
            for iy in range(none_bts.ny):
                p = iz * none_bts.ny + iy
                values = none_bts.data[3 * p :: none_bts.n_dof]
                mean = (sum(values) / len(values) - none_bts.offset[0]) / none_bts.scale[0]
                max_err = max(max_err, abs(mean - expected_u(z)))
        tolerance = 1.0 / abs(none_bts.scale[0]) + 1e-6
        case.check(
            max_err <= tolerance,
            f"NONE + API profile: all {none_bts.nz} heights match the TurbSim formula "
            f"(max |diff| {max_err:.6g} <= 1 LSB {tolerance:.6g} m/s)",
        )
        case.note(f"NONE + API profile: max |U - U_ref*(1+factor*ln(z/RefHt))| = {max_err:.6g} m/s")

    # API model: u10 feeds the API spectrum; the missing 1.0 made it exactly 0.
    api_text = (CASES_DIR / "ieckai_9x9.toml").read_text(encoding="utf-8")
    for switch in switches:
        api_text = rewrite_assignment(api_text, switch, "false")
    api_text = rewrite_assignment(api_text, "TurbModel", '"API"')
    api_text = rewrite_assignment(api_text, "WindProfileType", '"API"')
    api_text = rewrite_assignment(api_text, "RefHt", str(ref_ht))
    api_text = rewrite_assignment(api_text, "URef", str(uref))
    api_text = rewrite_assignment(api_text, "RICH_NO", "0.0")
    api_workdir = root / "api_model"
    rc, _stdout, _stderr, _start = run_program(
        case, args.exe, [str(write_deck(api_text, "api_model"))], api_workdir, args.timeout
    )
    case.check(rc == 0, f"API model + API profile: exit code == 0 (got {rc})")
    try:
        api_bts = read_bts(api_workdir / "deck.bts")
        case.check(True, "API model + API profile: read .bts")
    except (OSError, ValueError) as exc:
        case.check(False, f"API model + API profile: read .bts ({exc})")
        api_bts = None

    if api_bts is not None:
        expected_hub = expected_u(api_bts.z_hub)
        case.check(
            abs(api_bts.u_hub - expected_hub) <= 1e-4,
            f"API model + API profile: header u_hub == {expected_hub:.6f} m/s (got {api_bts.u_hub:.6f})",
        )
        u_stats = component_stats(api_bts, 0)
        case.check(
            math.isfinite(u_stats["col_std_min"]) and 0.1 < u_stats["col_std_min"]
            and u_stats["col_std_max"] < 10.0,
            f"API model + API profile: u temporal std per point in (0.1, 10) m/s "
            f"(got [{u_stats['col_std_min']:.4f}, {u_stats['col_std_max']:.4f}])",
        )
        case.note(
            f"API model + API profile: u mean={u_stats['mean']:.5f} std={u_stats['std']:.5f} m/s"
        )

    args.results.append(case)


def case_richno(args: argparse.Namespace, cwd: Path) -> None:
    """RICH_NO = +0.05 and -0.05 must be coerced to the same neutral field."""
    case = Case(args.case_name)
    root = cwd / args.case_name
    base = (CASES_DIR / "ieckai_9x9.toml").read_text(encoding="utf-8")
    variants = (
        ("api_pos", "API", "LOG", "10.0", "0.05"),
        ("api_neg", "API", "LOG", "10.0", "-0.05"),
        ("ieckai_pos", "IECKAI", "PL", "150.0", "0.05"),
        ("ieckai_neg", "IECKAI", "PL", "150.0", "-0.05"),
    )
    parsed: dict[str, Bts] = {}
    for name, model, profile, ref_ht, rich_no in variants:
        text = base
        text = rewrite_assignment(text, "TurbModel", f'"{model}"')
        text = rewrite_assignment(text, "WindProfileType", f'"{profile}"')
        text = rewrite_assignment(text, "RefHt", ref_ht)
        text = rewrite_assignment(text, "RICH_NO", rich_no)
        workdir = root / name
        workdir.mkdir(parents=True, exist_ok=True)
        deck = workdir / "case.toml"
        deck.write_text(text, encoding="utf-8", newline="\n")

        rc, stdout, stderr, _start = run_program(case, args.exe, [str(deck)], workdir, args.timeout)
        case.check(rc == 0, f"{name}: exit code == 0 (got {rc})")
        try:
            parsed[name] = read_bts(workdir / "case.bts")
            case.check(True, f"{name}: read .bts")
        except (OSError, ValueError) as exc:
            case.check(False, f"{name}: read .bts ({exc})")
            continue
        case.check(
            "overwritten with 0" in (stdout + stderr),
            f"{name}: warning reports the RICH_NO coercion",
        )

    # USRINP keeps RICH_NO in TurbSim; the LOG profile makes the difference visible.
    usrinp_base = (REPO_ROOT / "examples" / "usrinp.toml").read_text(encoding="utf-8")
    usrinp: dict[str, Bts] = {}
    for name, rich_no in (("usrinp_pos", "0.05"), ("usrinp_neg", "-0.05")):
        text = rewrite_assignment(usrinp_base, "WindProfileType", '"LOG"')
        text = rewrite_assignment(text, "RICH_NO", rich_no)
        workdir = root / name
        workdir.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(REPO_ROOT / "examples" / "spectrum.csv", workdir / "spectrum.csv")
        deck = workdir / "case.toml"
        deck.write_text(text, encoding="utf-8", newline="\n")

        rc, stdout, stderr, _start = run_program(case, args.exe, [str(deck)], workdir, args.timeout)
        case.check(rc == 0, f"{name}: exit code == 0 (got {rc})")
        try:
            usrinp[name] = read_bts(workdir / "case.bts")
            case.check(True, f"{name}: read .bts")
        except (OSError, ValueError) as exc:
            case.check(False, f"{name}: read .bts ({exc})")
            continue
        case.check(
            "overwritten with 0" not in (stdout + stderr),
            f"{name}: RICH_NO is not coerced for USRINP",
        )

    pos = usrinp.get("usrinp_pos")
    neg = usrinp.get("usrinp_neg")
    if pos is not None and neg is not None:
        case.check(
            pos.data != neg.data,
            "usrinp: +0.05 and -0.05 differ (RICH_NO is actually used)",
        )

    for model in ("api", "ieckai"):
        pos = parsed.get(f"{model}_pos")
        neg = parsed.get(f"{model}_neg")
        if pos is None or neg is None:
            case.check(False, f"{model}: both +/-0.05 runs produced a .bts")
            continue
        identical = (
            pos.scale == neg.scale
            and pos.offset == neg.offset
            and (pos.nz, pos.ny, pos.ntower, pos.ntimes) == (neg.nz, neg.ny, neg.ntower, neg.ntimes)
            and len(pos.data) == len(neg.data)
            and pos.data == neg.data
        )
        case.check(identical, f"{model}: +0.05 and -0.05 give identical int16 payload")

    args.results.append(case)


def case_compat(args: argparse.Namespace, cwd: Path) -> None:
    case = Case(args.case_name)
    root = cwd / args.case_name
    inputs = (
        REPO_ROOT / "examples" / "legacy_ieckai.inp",
        REPO_ROOT / "examples" / "legacy_ieckai.toml",
    )
    parsed: list[Bts] = []
    for index, src in enumerate(inputs):
        workdir = root / ("from_inp" if index == 0 else "from_toml")
        local = stage_input(case, src, workdir)
        if local is None:
            args.results.append(case)
            return
        rc, _stdout, _stderr, _start = run_program(case, args.exe, [str(local)], workdir, args.timeout)
        case.check(rc == 0, f"{src.name}: exit code == 0 (got {rc})")
        try:
            parsed.append(read_bts(workdir / f"{local.stem}.bts"))
            case.check(True, f"{src.name}: read .bts")
        except (OSError, ValueError) as exc:
            case.check(False, f"{src.name}: read .bts ({exc})")
            args.results.append(case)
            return

    a, b = parsed
    compare_fields(case, a, b)
    args.results.append(case)


def case_defaulted_equivalence(args: argparse.Namespace, cwd: Path) -> None:
    """The minimal example must produce the same field as the full example.

    ``examples/VentusGen-minimal.toml`` is a strict subset of
    ``examples/VentusGen.toml`` (same grid, seed and duration; only keys and
    optional tables are removed), so every omitted key has to resolve to the
    value the full deck writes.  This is the executable proof of "omitted ==
    default": one run covers the DEFAULT-type keys, the Wr* switches, the
    extension keys and the six optional tables at once.
    """
    case = Case(args.case_name)
    root = cwd / args.case_name
    decks = (
        ("full", REPO_ROOT / "examples" / "VentusGen.toml"),
        ("minimal", REPO_ROOT / "examples" / "VentusGen-minimal.toml"),
    )
    parsed: list[Bts] = []
    for name, src in decks:
        workdir = root / name
        local = stage_input(case, src, workdir)
        if local is None:
            args.results.append(case)
            return
        rc, stdout, stderr, _start = run_program(case, args.exe, [str(local)], workdir, args.timeout)
        case.check(rc == 0, f"{src.name}: exit code == 0 (got {rc})")
        # An unknown key is only a warning, so a typo in either example would
        # silently fall back to a default; the omission proof has to be clean.
        case.check("unknown key" not in (stdout + stderr), f"{src.name}: no unknown-key warning")
        try:
            parsed.append(read_bts(workdir / f"{local.stem}.bts"))
            case.check(True, f"{src.name}: read .bts")
        except (OSError, ValueError) as exc:
            case.check(False, f"{src.name}: read .bts ({exc})")
            args.results.append(case)
            return

    compare_fields(case, parsed[0], parsed[1], "minimal vs full")

    # The other direction: a table that carries required keys must stay required,
    # so the "table may be omitted" rule cannot swallow a mangled table name.
    minimal_text = (REPO_ROOT / "examples" / "VentusGen-minimal.toml").read_text(encoding="utf-8")
    workdir = root / "missing_table"
    workdir.mkdir(parents=True, exist_ok=True)
    deck = workdir / "deck.toml"
    deck.write_text(drop_table(minimal_text, "Turbine/Model Specifications"), encoding="utf-8")
    rc, stdout, stderr, _start = run_program(case, args.exe, [str(deck)], workdir, args.timeout)
    case.check(rc == 1, f"missing required table: exit code == 1 (got {rc})")
    case.check(
        "Missing [Turbine/Model Specifications] table" in (stdout + stderr),
        "missing required table: error names that table",
    )
    args.results.append(case)


def case_richno_default(args: argparse.Namespace, cwd: Path) -> None:
    """``RICH_NO = 0`` is the default: omitting the key equals writing 0.0.

    ``NONE`` leaves RICH_NO uncoerced (``IECKAI``/``IECVKM``/``API`` force it to 0
    and could not tell 0 from 0.05), and the ``LOG`` mean profile feeds it into the
    stability correction, so the field really depends on it.
    """
    case = Case(args.case_name)
    root = cwd / args.case_name
    base = (CASES_DIR / "none_9x9.toml").read_text(encoding="utf-8")
    base = rewrite_assignment(base, "WindProfileType", '"LOG"')
    # Only .bts is needed; the other writers would just add ~10 MB per variant.
    for switch in ("WrBHHTP", "WrFHHTP", "WrADHH", "WrBLFF", "WrADTWR", "WrHAWCFF", "WrFMTFF"):
        base = rewrite_assignment(base, switch, "false")
    variants = {
        "explicit_zero": rewrite_assignment(base, "RICH_NO", "0.0"),
        "omitted": drop_key(base, "RICH_NO"),
        "non_neutral": rewrite_assignment(base, "RICH_NO", "0.05"),
    }
    parsed: dict[str, Bts] = {}
    for name, text in variants.items():
        workdir = root / name
        workdir.mkdir(parents=True, exist_ok=True)
        deck = workdir / "deck.toml"
        deck.write_text(text, encoding="utf-8")

        rc, _stdout, _stderr, _start = run_program(case, args.exe, [str(deck)], workdir, args.timeout)
        case.check(rc == 0, f"{name}: exit code == 0 (got {rc})")
        try:
            parsed[name] = read_bts(workdir / "deck.bts")
            case.check(True, f"{name}: read .bts")
        except (OSError, ValueError) as exc:
            case.check(False, f"{name}: read .bts ({exc})")

    if len(parsed) != len(variants):
        args.results.append(case)
        return
    compare_fields(case, parsed["explicit_zero"], parsed["omitted"], "RICH_NO 0.0 vs omitted")
    # A different RICH_NO scales and shifts the log profile linearly, and the .bts
    # quantization is affine-invariant, so the int16 payload can stay identical while
    # the physical field moves.  The scale/offset are the discriminator.
    zero, other = parsed["explicit_zero"], parsed["non_neutral"]
    differ = zero.scale != other.scale or zero.offset != other.offset or zero.data != other.data
    case.check(differ, "RICH_NO 0.05 changes the field (the key is live for NONE + LOG)")
    case.note(f"0.05: u quantization scale {zero.scale[0]:.1f} -> {other.scale[0]:.1f} counts per m/s")
    args.results.append(case)


def case_non_iec_hh_keys(args: argparse.Namespace, cwd: Path) -> None:
    """The .hh writer must not read IEC keys for models that do not use them.

    Regression for the pre-resolver bug: a non-IEC model with WrADHH=true and
    IECstandard/IEC_WindType absent aborted before writing any file.  The
    writer now consumes the resolved spec, so the same deck must run and must
    produce the same field as the deck with both keys present.  The IEC family
    still requires the keys: those decks must fail validation, not crash.
    """
    case = Case(args.case_name)
    root = cwd / args.case_name
    base = (CASES_DIR / "none_9x9.toml").read_text(encoding="utf-8")
    # Only .bts and .hh are needed for this comparison.
    for switch in ("WrBHHTP", "WrFHHTP", "WrBLFF", "WrADTWR", "WrHAWCFF", "WrFMTFF"):
        base = rewrite_assignment(base, switch, "false")
    base = rewrite_assignment(base, "WrADHH", "true")
    base = rewrite_assignment(base, "WrADFF", "true")

    variants = {
        "control": base,
        "no_standard": drop_key(base, "IECstandard"),
        "no_windtype": drop_key(base, "IEC_WindType"),
        "no_both": drop_key(drop_key(base, "IECstandard"), "IEC_WindType"),
        "bad_windtype": rewrite_assignment(base, "IEC_WindType", '"FOO"'),
    }

    parsed: dict[str, Bts] = {}
    hh_data: dict[str, list[str]] = {}
    for name, text in variants.items():
        workdir = root / name
        workdir.mkdir(parents=True, exist_ok=True)
        deck = workdir / "deck.toml"
        deck.write_text(text, encoding="utf-8")
        rc, stdout, stderr, start_ns = run_program(case, args.exe, [str(deck)], workdir, args.timeout)
        combined = stdout + stderr
        case.check(rc == 0, f"{name}: exit code == 0 (got {rc})")
        case.check("Fatal" not in combined and "Assertion" not in combined,
                   f"{name}: no Fatal/Assertion")
        hh_path = workdir / "deck.hh"
        if check_fresh(case, hh_path, start_ns, allow_empty=False):
            rows = [ln for ln in hh_path.read_text(errors="replace").splitlines()
                    if ln and not ln.startswith("!")]
            hh_data[name] = rows
            case.check(len(rows) == 2400, f"{name}: .hh has 2400 data rows (got {len(rows)})")
        try:
            parsed[name] = read_bts(workdir / "deck.bts")
            case.check(True, f"{name}: read .bts")
        except (OSError, ValueError) as exc:
            case.check(False, f"{name}: read .bts ({exc})")

    control = parsed.get("control")
    if control is not None:
        for name in variants:
            if name != "control" and name in parsed:
                compare_fields(case, control, parsed[name], f"{name} vs control")
    if "control" in hh_data:
        for name in variants:
            if name != "control" and name in hh_data:
                case.check(hh_data[name] == hh_data["control"],
                           f"{name}: .hh data rows identical to control")

    # The IEC family still requires the keys: validation rejects, never crashes.
    ieckai = (CASES_DIR / "ieckai_9x9.toml").read_text(encoding="utf-8")
    negatives = {
        "iec_no_standard": drop_key(ieckai, "IECstandard"),
        "iec_bad_windtype": rewrite_assignment(ieckai, "IEC_WindType", '"FOO"'),
    }
    for name, text in negatives.items():
        workdir = root / name
        workdir.mkdir(parents=True, exist_ok=True)
        deck = workdir / "deck.toml"
        deck.write_text(text, encoding="utf-8")
        rc, stdout, stderr, _ = run_program(case, args.exe, [str(deck)], workdir, args.timeout)
        case.check(rc == 1, f"{name}: exit code == 1 (got {rc})")
        case.check("Fatal" in (stdout + stderr), f"{name}: reports Fatal")

    args.results.append(case)


def case_cli(args: argparse.Namespace, cwd: Path) -> None:
    case = Case(args.case_name)
    root = cwd / args.case_name
    root.mkdir(parents=True, exist_ok=True)

    rc, stdout, stderr, _ = run_program(case, args.exe, ["--version"], root / "version", args.timeout)
    case.check(rc == 0, f"--version: exit code == 0 (got {rc})")
    case.check(stdout.startswith("VentusGen "), "--version: stdout starts with 'VentusGen '")
    case.check(
        "Compiler:" in stdout and "License:" in stdout,
        "--version: reports compiler and license",
    )

    rc, stdout, _stderr, _ = run_program(case, args.exe, ["--help"], root / "help", args.timeout)
    case.check(rc == 0, f"--help: exit code == 0 (got {rc})")
    case.check("Usage:" in stdout, "--help: prints a usage block")
    case.check("--generate-toml" in stdout, "--help: documents -g/--generate-toml")

    rc, _stdout, stderr, _ = run_program(case, args.exe, ["--bogus"], root / "unknown", args.timeout)
    case.check(rc == 1, f"--bogus: exit code == 1 (got {rc})")
    case.check(
        "Fatal:" in stderr and "unknown option" in stderr,
        "--bogus: reports 'Fatal: unknown option' on stderr",
    )

    rc, _stdout, stderr, _ = run_program(case, args.exe, [], root / "empty", args.timeout)
    case.check(rc == 1, f"no argument in an empty directory: exit code == 1 (got {rc})")
    case.check("no input file" in stderr, "no argument: explains that no default input file was found")
    args.results.append(case)


def case_malformed(args: argparse.Namespace, cwd: Path) -> None:
    case = Case(args.case_name)
    root = cwd / args.case_name
    for stem in ("bad_syntax", "bad_enum"):
        workdir = root / stem
        local = stage_input(case, CASES_DIR / f"{stem}.toml", workdir)
        if local is None:
            continue
        rc, stdout, stderr, _ = run_program(case, args.exe, [str(local)], workdir, args.timeout)
        case.check(rc == 1, f"{stem}.toml: exit code == 1 (got {rc})")
        case.check("Fatal" in (stdout + stderr), f"{stem}.toml: error message mentions 'Fatal'")
    args.results.append(case)


def case_philox_mann(args: argparse.Namespace, cwd: Path) -> None:
    """CUDA build + pRNG=PHILOX, MANN tensor path: must run and stay non-degenerate."""
    if not args.has_cuda:
        print("SKIP: PHILOX needs a CUDA build", flush=True)
        args.skipped.append(args.case_name)
        return

    case = Case(args.case_name)
    workdir = cwd / args.case_name
    local_deck = stage_input(case, CASES_DIR / "philox_mann_9x9.toml", workdir)
    if local_deck is None:
        args.results.append(case)
        return

    rc, _stdout, _stderr, start_ns = run_program(case, args.exe, [str(local_deck)], workdir, args.timeout)
    case.check(rc == 0, f"exit code == 0 (got {rc})")

    bts_path = workdir / f"{local_deck.stem}.bts"
    check_fresh(case, bts_path, start_ns, allow_empty=False)
    try:
        bts = read_bts(bts_path)
    except (OSError, ValueError) as exc:
        case.check(False, f"read .bts ({exc})")
        args.results.append(case)
        return
    case.check(True, "read .bts")
    case.check(bts.nz == 9 and bts.ny == 9, f"grid is 9x9 (got {bts.nz}x{bts.ny})")
    case.check(bts.ntimes == 2400, f"n_times == 2400 (got {bts.ntimes})")
    case.check("VentusGen v" in bts.desc, "description mentions VentusGen")

    stats = {name: component_stats(bts, i) for i, name in enumerate("uvw")}
    for name, s in stats.items():
        case.note(
            f"{name}: mean={s['mean']:10.5f} std={s['std']:9.5f} "
            f"col_std=[{s['col_std_min']:8.5f}, {s['col_std_max']:8.5f}] "
            f"range=[{s['min']:10.4f}, {s['max']:10.4f}]"
        )
        # A zero or non-finite field means the device noise never reached the
        # spectrum; a wildly large one means the normalization broke.
        case.check(
            math.isfinite(s["std"]) and 0.05 < s["std"] < 20.0,
            f"{name}: non-degenerate temporal std in (0.05, 20) m/s (got {s['std']:.5f})",
        )
    case.check(
        all(math.isfinite(x) and x != 0.0 for x in (*bts.scale, *bts.offset)),
        "scale/offset finite and non-zero for all components",
    )
    args.results.append(case)


def case_philox_cpu_reject(args: argparse.Namespace, cwd: Path) -> None:
    """CPU build + pRNG=PHILOX: validation must reject it with a clear message."""
    if args.has_cuda:
        print("SKIP: this build has CUDA, so PHILOX is supported", flush=True)
        args.skipped.append(args.case_name)
        return

    case = Case(args.case_name)
    workdir = cwd / args.case_name
    workdir.mkdir(parents=True, exist_ok=True)
    deck = workdir / "philox_cpu.toml"
    lines = []
    replaced = False
    for line in (CASES_DIR / "ieckai_9x9.toml").read_text(encoding="utf-8").splitlines():
        if line.lstrip().startswith("pRNG"):
            line = 'pRNG       = "PHILOX"    # forced by the test: a CPU build must reject this'
            replaced = True
        lines.append(line)
    deck.write_text("\n".join(lines) + "\n", encoding="utf-8")
    case.check(replaced, "test deck has pRNG rewritten to PHILOX")
    if not replaced:
        args.results.append(case)
        return

    rc, stdout, stderr, _start = run_program(case, args.exe, [str(deck)], workdir, args.timeout)
    case.check(rc == 1, f"exit code == 1, not a crash (got {rc})")
    case.check("PHILOX" in stderr, "stderr names the rejected value PHILOX")
    case.check("CUDA" in stderr, "stderr explains that Philox needs a CUDA build")
    case.check("Fatal" in (stdout + stderr), "error is reported as a fatal validation error")
    case.note(stderr.strip().splitlines()[-1] if stderr.strip() else "(empty stderr)")
    args.results.append(case)


# ---------------------------------------------------------------------------
# Entry point
# ---------------------------------------------------------------------------
def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="VentusGen end-to-end smoke tests (standard library only).",
        formatter_class=argparse.ArgumentDefaultsHelpFormatter,
    )
    parser.add_argument("--exe", required=True, type=Path, help="path to the VentusGen executable")
    parser.add_argument("--label", default=None, help="subdirectory name under tests/_tmp (default: exe parent)")
    parser.add_argument(
        "--case",
        action="append",
        dest="cases",
        choices=ALL_CASES,
        help="run only the named case (repeatable; default: all)",
    )
    parser.add_argument("--tmp-root", type=Path, default=DEFAULT_TMP_ROOT, help="where generated files are kept")
    parser.add_argument("--timeout", type=int, default=DEFAULT_TIMEOUT_S, help="per-run timeout in seconds")
    parser.add_argument("-v", "--verbose", action="store_true", help="print every check, not only failures")
    parser.add_argument("--venv", action="store_true", help="re-run with the repository .venv interpreter")
    return parser.parse_args(argv)


def main(argv: list[str]) -> int:
    # --venv must be handled before the version check: a too-old system
    # interpreter still has to be able to hand over to the repository venv.
    maybe_use_venv(argv)
    require_python(argv)

    args = parse_args(argv)
    args.exe = args.exe.resolve()
    if not args.exe.is_file():
        print(f"error: executable not found: {args.exe}", file=sys.stderr)
        return 2
    selected = args.cases or list(ALL_CASES)
    args.label = args.label or args.exe.parent.name
    tmp_root = (args.tmp_root if args.tmp_root.is_absolute() else (REPO_ROOT / args.tmp_root)).resolve()
    cwd = tmp_root / args.label
    cwd.mkdir(parents=True, exist_ok=True)
    args.results: list[Case] = []
    args.skipped: list[str] = []
    args.has_cuda = probe_cuda(args.exe, cwd, args.timeout)

    print(f"python {sys.version.split()[0]} ({sys.executable})")
    print(f"exe:   {args.exe}")
    print(f"build: {'CUDA' if args.has_cuda else 'no CUDA (CPU-only binary)'}")
    print(f"tmp:   {cwd}")
    print()

    runners = {
        "ieckai_9x9": lambda: case_smoke(args, cwd, CASES_DIR / "ieckai_9x9.toml", "ieckai"),
        "none_9x9": lambda: case_smoke(args, cwd, CASES_DIR / "none_9x9.toml", "none"),
        "api_profile": lambda: case_api_profile(args, cwd),
        "richno_9x9": lambda: case_richno(args, cwd),
        "legacy_inp_compat": lambda: case_compat(args, cwd),
        "defaulted_equivalence": lambda: case_defaulted_equivalence(args, cwd),
        "richno_default": lambda: case_richno_default(args, cwd),
        "non_iec_hh_keys": lambda: case_non_iec_hh_keys(args, cwd),
        "cli_contract": lambda: case_cli(args, cwd),
        "malformed_input": lambda: case_malformed(args, cwd),
        "philox_mann": lambda: case_philox_mann(args, cwd),
        "philox_cpu_reject": lambda: case_philox_cpu_reject(args, cwd),
    }
    for name in selected:
        args.case_name = name
        runners[name]()

    total_checks = sum(c.checks for c in args.results)
    total_failures = sum(c.failures for c in args.results)
    for result in args.results:
        status = "PASS" if result.failures == 0 else "FAIL"
        print(f"[{status}] {result.name} ({result.checks} checks, {result.failures} failed)")
        if args.verbose or result.failures:
            for line in result.lines:
                print(line)
    print()
    skipped = f", {len(args.skipped)} skipped" if args.skipped else ""
    print(f"RESULT: {'PASS' if total_failures == 0 else 'FAIL'} "
          f"({len(args.results)} cases, {total_checks} checks, {total_failures} failed{skipped})")
    print(f"Generated files kept in {cwd}; delete manually when done.")
    return 0 if total_failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
