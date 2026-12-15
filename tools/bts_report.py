#!/usr/bin/env python3
"""Compare two TurbSim ``.bts`` full-field files and write one self-contained HTML report.

Why this tool exists
--------------------
VentusGen ships several Windows builds (clang-cl AVX2, clang-cl AVX-512, MSVC
AVX2, MSVC + CUDA).  A user who wants to confirm that two builds are
numerically equivalent can run the same input with both binaries and then run
this script on the two ``.bts`` files.  The report shows, per wind component,
how many values are bit-identical, how many differ by 1 LSB, how many differ by
more than 1 LSB, and the largest difference in LSB *and* in m/s.  A short
"About LSB" section explains the integer quantization used by the BTS format.

The acceptance rule is ``max|delta| <= --max-lsb`` on the raw int16 codes
(default 1).  ``--strict`` additionally requires that no sample differs by more
than 1 LSB (the strict rule).  ``--max-ms`` and ``--max-rms-ms`` add an
independent physical rule in m/s, decoded with each file's own scale/offset;
this is the meaningful comparison when the two headers use different
quantization.

The script needs Python >= 3.12 and the standard library only.  It never loads
a whole field into Python objects: both files are streamed in chunks of time
steps, so a 37 x 37 / 660 s pair is processed with a small, bounded footprint.

Format reference
----------------
Little-endian, 70-byte fixed header followed by ``ntimes`` records; each record
holds ``3 * n_points`` int16 values ordered ``[u, v, w]`` per grid point, with
points ordered ``point = iz * ny + iy`` (regular grid first, tower points last).
The header layout matches ``src/io/output/turbsim_bts.h``:

    int16  file_id
    int32  nz, ny, ntower, ntimes
    float  z_res, y_res, dt, u_hub, z_hub, z_bottom
    float  scale_u, offset_u, scale_v, offset_v, scale_w, offset_w
    int32  desc_len
    char   desc[desc_len]
"""

from __future__ import annotations

import argparse
import array
import hashlib
import html
import json
import math
import struct
import sys
from dataclasses import dataclass, field
from datetime import datetime
from pathlib import Path
from typing import Any

TOOL_NAME = "bts_report"
TOOL_VERSION = "1.3.0"
COMPS = ("u", "v", "w")
MAX_HIST_BIN = 16
HEADER = struct.Struct("<h" + "i" * 4 + "f" * 12 + "i")  # 2 + 16 + 48 + 4 = 70 bytes


# ---------------------------------------------------------------------------
# .bts header
# ---------------------------------------------------------------------------
@dataclass(frozen=True)
class BtsHeader:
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
    data_offset: int

    @property
    def n_regular(self) -> int:
        return self.nz * self.ny

    @property
    def n_points(self) -> int:
        return self.n_regular + self.ntower

    @property
    def n_dof(self) -> int:
        return 3 * self.n_points

    @property
    def n_samples_per_comp(self) -> int:
        return self.ntimes * self.n_points


def read_header(path: Path) -> BtsHeader:
    with path.open("rb") as fh:
        fixed = fh.read(HEADER.size)
        if len(fixed) != HEADER.size:
            raise ValueError(f"{path}: file shorter than the {HEADER.size}-byte header")
        values = HEADER.unpack(fixed)
        (file_id, nz, ny, ntower, ntimes) = values[0:5]
        floats = values[5:17]
        desc_len = values[17]
        if desc_len < 0:
            raise ValueError(f"{path}: negative description length {desc_len}")
        desc_raw = fh.read(desc_len)
        if len(desc_raw) != desc_len:
            raise ValueError(f"{path}: truncated description")
        desc = desc_raw.decode("ascii", "replace")
        data_offset = HEADER.size + desc_len
        size = path.stat().st_size
    if nz <= 0 or ny <= 0 or ntimes <= 0 or ntower < 0:
        raise ValueError(f"{path}: nonsensical grid in header (nz={nz}, ny={ny}, ntower={ntower}, ntimes={ntimes})")
    expected = data_offset + ntimes * 3 * (nz * ny + ntower) * 2
    if size != expected:
        raise ValueError(f"{path}: size {size} != expected {expected} (header/data mismatch)")
    return BtsHeader(
        file_id=file_id,
        nz=nz,
        ny=ny,
        ntower=ntower,
        ntimes=ntimes,
        z_res=floats[0],
        y_res=floats[1],
        dt=floats[2],
        u_hub=floats[3],
        z_hub=floats[4],
        z_bottom=floats[5],
        scale=(floats[6], floats[8], floats[10]),
        offset=(floats[7], floats[9], floats[11]),
        desc=desc,
        data_offset=data_offset,
    )


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as fh:
        for block in iter(lambda: fh.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


# ---------------------------------------------------------------------------
# Statistics
# ---------------------------------------------------------------------------
@dataclass
class CompStats:
    name: str
    total: int = 0
    identical: int = 0
    diff_1: int = 0
    diff_gt1: int = 0
    max_lsb: int = 0
    sum_sq_lsb: int = 0
    max_ms: float = 0.0
    sum_sq_ms: float = 0.0
    hist: list[int] = field(default_factory=lambda: [0] * (MAX_HIST_BIN + 2))
    first: tuple[int, int, int, int] | None = None  # (time, point, comp, delta)
    per_time: list[int] = field(default_factory=list)
    per_point: list[int] = field(default_factory=list)
    physical_source: str = "header"  # "header" (decoded from scale/offset) or "decode"

    @property
    def rms_lsb(self) -> float:
        return math.sqrt(self.sum_sq_lsb / self.total) if self.total else 0.0

    @property
    def rms_ms(self) -> float:
        return math.sqrt(self.sum_sq_ms / self.total) if self.total else 0.0

    @property
    def pct_identical(self) -> float:
        return 100.0 * self.identical / self.total if self.total else 0.0

    @property
    def pct_diff_1(self) -> float:
        return 100.0 * self.diff_1 / self.total if self.total else 0.0

    @property
    def pct_gt1(self) -> float:
        return 100.0 * self.diff_gt1 / self.total if self.total else 0.0

    def rule_failures(
        self,
        limit_lsb: int,
        strict_gt1: bool,
        max_ms: float | None,
        max_rms_ms: float | None,
    ) -> list[str]:
        fails: list[str] = []
        if self.max_lsb > limit_lsb:
            fails.append(f"max|d| {self.max_lsb} LSB > {limit_lsb}")
        if strict_gt1 and self.diff_gt1:
            fails.append(f"|d|>1 LSB samples {self.diff_gt1} != 0")
        if max_ms is not None and self.max_ms > max_ms:
            fails.append(f"max|d| {self.max_ms:.4g} m/s > {max_ms:g}")
        if max_rms_ms is not None and self.rms_ms > max_rms_ms:
            fails.append(f"RMS d {self.rms_ms:.4g} m/s > {max_rms_ms:g}")
        return fails

    def pass_rule(
        self,
        limit_lsb: int,
        strict_gt1: bool,
        max_ms: float | None,
        max_rms_ms: float | None,
    ) -> bool:
        return not self.rule_failures(limit_lsb, strict_gt1, max_ms, max_rms_ms)


def rule_text(limit_lsb: int, strict_gt1: bool, max_ms: float | None, max_rms_ms: float | None) -> str:
    """Human-readable form of the acceptance rule, shared by the CLI, HTML and JSON."""
    parts = [f"max|d| <= {limit_lsb} LSB"]
    if strict_gt1:
        parts.append("no sample with |d| > 1 LSB")
    if max_ms is not None:
        parts.append(f"max|d| <= {max_ms:g} m/s")
    if max_rms_ms is not None:
        parts.append(f"RMS d <= {max_rms_ms:g} m/s")
    return " and ".join(parts)


def compare_lsb(path_a: Path, path_b: Path, ha: BtsHeader, hb: BtsHeader, chunk_times: int) -> list[CompStats]:
    """First pass: int16 differences, streamed."""
    stats = [CompStats(name=c) for c in COMPS]
    for st in stats:
        st.total = ha.n_samples_per_comp
        st.per_time = [0] * ha.ntimes
        st.per_point = [0] * ha.n_points

    npoints = ha.n_points
    ntimes = ha.ntimes
    with path_a.open("rb") as fa, path_b.open("rb") as fb:
        fa.seek(ha.data_offset)
        fb.seek(hb.data_offset)
        done = 0
        while done < ntimes:
            nt = min(chunk_times, ntimes - done)
            count = nt * npoints * 3
            ca = array.array("h")
            cb = array.array("h")
            ca.fromfile(fa, count)
            cb.fromfile(fb, count)
            if sys.byteorder != "little":
                ca.byteswap()
                cb.byteswap()

            for comp in range(3):
                st = stats[comp]
                va = ca[comp::3]
                vb = cb[comp::3]
                n = len(va)
                if va == vb:
                    st.identical += n
                    st.hist[0] += n
                    continue

                identical = 0
                d1 = 0
                dgt = 0
                max_lsb = st.max_lsb
                sum_sq = st.sum_sq_lsb
                first = st.first
                hist = st.hist
                per_time = st.per_time
                per_point = st.per_point
                for idx in range(n):
                    x = va[idx]
                    y = vb[idx]
                    if x == y:
                        identical += 1
                        continue
                    d = x - y
                    ad = -d if d < 0 else d
                    if ad == 1:
                        d1 += 1
                    else:
                        dgt += 1
                    if ad > max_lsb:
                        max_lsb = ad
                    if first is None:
                        first = (done + idx // npoints, idx % npoints, comp, d)
                    sum_sq += d * d
                    hist[ad if ad <= MAX_HIST_BIN else MAX_HIST_BIN + 1] += 1
                    t = done + idx // npoints
                    per_time[t] += 1
                    per_point[idx % npoints] += 1

                st.identical += identical
                st.diff_1 += d1
                st.diff_gt1 += dgt
                st.max_lsb = max_lsb
                st.sum_sq_lsb = sum_sq
                st.first = first
                hist[0] += identical
            done += nt
    return stats


def compare_physical_decode(
    path_a: Path, path_b: Path, ha: BtsHeader, hb: BtsHeader, stats: list[CompStats], chunk_times: int
) -> None:
    """Second pass, used only when the two headers disagree on scale/offset.

    The int16 values cannot be compared as physical values through one common
    scale, so both files are decoded with their own scale/offset.
    """
    for st in stats:
        st.max_ms = 0.0
        st.sum_sq_ms = 0.0
        st.physical_source = "decode"

    npoints = ha.n_points
    ntimes = ha.ntimes
    inv = [(1.0 / ha.scale[c], 1.0 / hb.scale[c]) for c in range(3)]
    off = [(ha.offset[c], hb.offset[c]) for c in range(3)]
    with path_a.open("rb") as fa, path_b.open("rb") as fb:
        fa.seek(ha.data_offset)
        fb.seek(hb.data_offset)
        done = 0
        while done < ntimes:
            nt = min(chunk_times, ntimes - done)
            count = nt * npoints * 3
            ca = array.array("h")
            cb = array.array("h")
            ca.fromfile(fa, count)
            cb.fromfile(fb, count)
            if sys.byteorder != "little":
                ca.byteswap()
                cb.byteswap()
            for comp in range(3):
                st = stats[comp]
                va = ca[comp::3]
                vb = cb[comp::3]
                ia, ib = inv[comp]
                oa, ob = off[comp]
                max_ms = st.max_ms
                sum_sq = st.sum_sq_ms
                for x, y in zip(va, vb):
                    dd = (x - oa) * ia - (y - ob) * ib
                    if dd < 0:
                        dd = -dd
                    if dd > max_ms:
                        max_ms = dd
                    sum_sq += dd * dd
                st.max_ms = max_ms
                st.sum_sq_ms = sum_sq
            done += nt


def headers_agree(ha: BtsHeader, hb: BtsHeader) -> bool:
    return ha.scale == hb.scale and ha.offset == hb.offset


def finalize_physical(stats: list[CompStats], ha: BtsHeader) -> None:
    for comp, st in enumerate(stats):
        scale = abs(ha.scale[comp])
        st.max_ms = (st.max_lsb / scale) if scale else 0.0
        st.sum_sq_ms = (st.sum_sq_lsb / (scale * scale)) if scale else 0.0
        st.physical_source = "header"


# ---------------------------------------------------------------------------
# HTML report
# ---------------------------------------------------------------------------
CSS = """
:root { color-scheme: light dark; --fg:#1b1b1b; --bg:#ffffff; --muted:#666; --line:#d8d8d8;
        --ok:#0a7a33; --bad:#b3261e; --accent:#005a9c; --bar:#4c8fd1; --soft:#f4f6f8; }
@media (prefers-color-scheme: dark) {
  :root { --fg:#e8e8e8; --bg:#15181c; --muted:#a0a6ad; --line:#333a42;
          --ok:#6fcf97; --bad:#ff8a80; --accent:#7fb8e6; --bar:#5f9bd6; --soft:#1d2229; }
}
body { margin:0; padding:28px 32px 60px; font:15px/1.55 "Segoe UI", system-ui, sans-serif;
       color:var(--fg); background:var(--bg); }
h1 { font-size:26px; margin:0 0 4px; }
h2 { font-size:19px; margin:34px 0 10px; border-bottom:1px solid var(--line); padding-bottom:5px; }
h3 { font-size:16px; margin:22px 0 8px; }
.sub { color:var(--muted); margin:0 0 18px; }
table { border-collapse:collapse; width:100%; margin:8px 0 14px; font-variant-numeric:tabular-nums; }
th, td { border:1px solid var(--line); padding:5px 9px; text-align:left; vertical-align:top; }
th { background:var(--soft); font-weight:600; }
td.num, th.num { text-align:right; white-space:nowrap; }
.verdict { padding:10px 14px; border-radius:6px; font-weight:600; margin:14px 0; }
.pass { background:rgba(10,122,51,.12); color:var(--ok); border:1px solid var(--ok); }
.fail { background:rgba(179,38,30,.12); color:var(--bad); border:1px solid var(--bad); }
.info { background:var(--soft); border:1px solid var(--line); }
.mono { font-family:Consolas, "Cascadia Mono", monospace; font-size:13px; }
.bar { height:11px; background:var(--bar); border-radius:2px; display:inline-block; vertical-align:middle; }
.barwrap { display:flex; align-items:center; gap:8px; }
.note { color:var(--muted); font-size:13px; }
.small { font-size:12px; color:var(--muted); }
.wrap { max-width:1180px; }
kbd { background:var(--soft); border:1px solid var(--line); border-radius:4px; padding:1px 5px; font-size:12px; }
"""


def esc(value: Any) -> str:
    return html.escape(str(value), quote=True)


def fmt_int(value: int) -> str:
    return f"{value:,}"


def fmt_pct(value: float) -> str:
    return f"{value:.4f}%"


def fmt_ms(value: float) -> str:
    return f"{value:.4e}"


def render_histogram(st: CompStats) -> str:
    total = st.total or 1
    rows = []
    for bucket in range(MAX_HIST_BIN + 2):
        count = st.hist[bucket]
        if count == 0 and bucket > 1:
            continue
        if bucket == 0:
            label = "0 (bit-identical)"
        elif bucket == MAX_HIST_BIN + 1:
            label = f"> {MAX_HIST_BIN}"
        else:
            label = str(bucket)
        rows.append(
            f"<tr><td class='num'>{label}</td><td class='num'>{fmt_int(count)}</td>"
            f"<td class='num'>{fmt_pct(100.0 * count / total)}</td></tr>"
        )
    return (
        "<table><thead><tr><th class='num'>|Δ| (LSB)</th><th class='num'>samples</th>"
        "<th class='num'>share</th></tr></thead><tbody>"
        + "".join(rows)
        + "</tbody></table>"
    )


def point_coords(ha: BtsHeader, point: int) -> str:
    if point >= ha.n_regular:
        return f"tower #{point - ha.n_regular}"
    iz, iy = divmod(point, ha.ny)
    z = ha.z_bottom + iz * ha.z_res
    return f"iy={iy}, iz={iz}, z={z:.3f} m"


def render_worst_points(ha: BtsHeader, st: CompStats, top: int = 10) -> str:
    ranked = sorted(range(len(st.per_point)), key=lambda p: st.per_point[p], reverse=True)[:top]
    ranked = [p for p in ranked if st.per_point[p] > 0]
    if not ranked:
        return "<p class='note'>no grid point differs.</p>"
    rows = "".join(
        f"<tr><td class='num'>{p}</td><td>{esc(point_coords(ha, p))}</td>"
        f"<td class='num'>{fmt_int(st.per_point[p])}</td></tr>"
        for p in ranked
    )
    return (
        "<table><thead><tr><th class='num'>point</th><th>grid position</th>"
        "<th class='num'>differing samples</th></tr></thead><tbody>" + rows + "</tbody></table>"
    )


def render_worst_times(ha: BtsHeader, st: CompStats, top: int = 10) -> str:
    ranked = sorted(range(len(st.per_time)), key=lambda t: st.per_time[t], reverse=True)[:top]
    ranked = [t for t in ranked if st.per_time[t] > 0]
    if not ranked:
        return "<p class='note'>no time step differs.</p>"
    rows = "".join(
        f"<tr><td class='num'>{t}</td><td class='num'>{t * ha.dt:.3f}</td>"
        f"<td class='num'>{fmt_int(st.per_time[t])}</td></tr>"
        for t in ranked
    )
    return (
        "<table><thead><tr><th class='num'>time step</th><th class='num'>t (s)</th>"
        "<th class='num'>differing samples</th></tr></thead><tbody>" + rows + "</tbody></table>"
    )


def render_header_table(ha: BtsHeader, hb: BtsHeader) -> str:
    def row(label: str, a: Any, b: Any) -> str:
        return (
            f"<tr><td>{esc(label)}</td><td class='num'>{esc(a)}</td>"
            f"<td class='num'>{esc(b)}</td></tr>"
        )

    rows = [
        row("file id", ha.file_id, hb.file_id),
        row("nz x ny", f"{ha.nz} x {ha.ny}", f"{hb.nz} x {hb.ny}"),
        row("tower points", ha.ntower, hb.ntower),
        row("time steps", ha.ntimes, hb.ntimes),
        row("dz (m)", f"{ha.z_res:.6g}", f"{hb.z_res:.6g}"),
        row("dy (m)", f"{ha.y_res:.6g}", f"{hb.y_res:.6g}"),
        row("dt (s)", f"{ha.dt:.6g}", f"{hb.dt:.6g}"),
        row("U_hub (m/s)", f"{ha.u_hub:.6g}", f"{hb.u_hub:.6g}"),
        row("z_hub (m)", f"{ha.z_hub:.6g}", f"{hb.z_hub:.6g}"),
        row("z_bottom (m)", f"{ha.z_bottom:.6g}", f"{hb.z_bottom:.6g}"),
    ]
    for comp in range(3):
        rows.append(row(f"scale {COMPS[comp]}", f"{ha.scale[comp]:.9g}", f"{hb.scale[comp]:.9g}"))
        rows.append(row(f"offset {COMPS[comp]}", f"{ha.offset[comp]:.9g}", f"{hb.offset[comp]:.9g}"))
    return (
        "<table><thead><tr><th>field</th><th class='num'>A</th><th class='num'>B</th>"
        "</tr></thead><tbody>" + "".join(rows) + "</tbody></table>"
    )


def render_html(
    path_a: Path,
    path_b: Path,
    ha: BtsHeader,
    hb: BtsHeader,
    stats: list[CompStats],
    sha_a: str,
    sha_b: str,
    label_a: str,
    label_b: str,
    limit_lsb: int,
    strict_gt1: bool,
    max_ms: float | None,
    max_rms_ms: float | None,
) -> str:
    rule = rule_text(limit_lsb, strict_gt1, max_ms, max_rms_ms)
    overall_pass = all(st.pass_rule(limit_lsb, strict_gt1, max_ms, max_rms_ms) for st in stats)
    headers_equal = headers_agree(ha, hb)
    verdict_class = "pass" if overall_pass else "fail"
    verdict_text = (
        f"PASS - all three components satisfy {rule}"
        if overall_pass
        else f"FAIL - at least one component violates {rule}"
    )
    header_note = (
        "<p class='note'>Both headers carry the same scale/offset, so the m/s columns are the LSB "
        "differences divided by the header scale.</p>"
        if headers_equal
        else "<p class='note'>The two headers disagree on scale/offset: the m/s columns were computed by "
        "decoding each file with its own scale/offset (second pass).</p>"
    )
    if not headers_equal and max_ms is None and max_rms_ms is None:
        header_note += (
            "<p class='note'><b>Warning:</b> the int16 rule is a code-domain rule and is not a physical "
            "acceptance when the headers disagree. Pass <span class='mono'>--max-ms</span> / "
            "<span class='mono'>--max-rms-ms</span> to gate on the m/s columns.</p>"
        )

    summary_rows = ""
    for comp, st in enumerate(stats):
        status = "PASS" if st.pass_rule(limit_lsb, strict_gt1, max_ms, max_rms_ms) else "FAIL"
        summary_rows += (
            f"<tr><td><b>{COMPS[comp]}</b></td>"
            f"<td class='num'>{fmt_int(st.total)}</td>"
            f"<td class='num'>{fmt_int(st.identical)}</td>"
            f"<td class='num'>{fmt_pct(st.pct_identical)}</td>"
            f"<td class='num'>{fmt_int(st.diff_1)}</td>"
            f"<td class='num'>{fmt_int(st.diff_gt1)}</td>"
            f"<td class='num'>{st.max_lsb}</td>"
            f"<td class='num'>{fmt_ms(st.max_ms)}</td>"
            f"<td class='num'>{fmt_ms(st.rms_ms)}</td>"
            f"<td><b>{status}</b></td></tr>"
        )

    shifts = [(hb.scale[i] - ha.scale[i]) * ha.u_hub + (hb.offset[i] - ha.offset[i]) for i in range(3)]
    max_shift = max(abs(s) for s in shifts)
    lsb_rows = "".join(
        f"<tr><td><b>{COMPS[i]}</b></td>"
        f"<td class='num'>{ha.scale[i]:.6f}</td><td class='num'>{ha.offset[i]:.6f}</td>"
        f"<td class='num'>{1.0 / abs(ha.scale[i]):.4e}</td>"
        f"<td class='num'>{hb.scale[i]:.6f}</td><td class='num'>{hb.offset[i]:.6f}</td>"
        f"<td class='num'>{1.0 / abs(hb.scale[i]):.4e}</td>"
        f"<td class='num'>{shifts[i]:+.3f}</td></tr>"
        for i in range(3)
    )
    if headers_equal:
        quant_note = (
            "<p class='note'>Both headers are identical: the int16 code units and the m/s columns use the "
            "same quantization grid.</p>"
        )
    elif max_shift < 1.0:
        quant_note = (
            f"<p class='note'>The two headers differ, but at U_hub = {ha.u_hub:g} m/s the same physical value "
            f"is encoded within {max_shift:.2f} code of each other, so the int16 columns remain comparable; "
            "the m/s columns decode each file with its own scale/offset.</p>"
        )
    else:
        quant_note = (
            f"<p class='note'>The two headers differ enough that, at U_hub = {ha.u_hub:g} m/s, the same "
            f"physical value is encoded about {max_shift:.1f} codes apart. The int16 'LSB' columns are "
            "per-file code differences, not physical errors: the same physical field can produce a "
            "systematic code offset. Use the m/s columns for the physical comparison, and treat the "
            "code-domain verdict as informative only.</p>"
        )

    sections = []
    for comp, st in enumerate(stats):
        sections.append(
            f"<h3>{COMPS[comp]} — {fmt_pct(st.pct_identical)} bit-identical, "
            f"max {st.max_lsb} LSB ({fmt_ms(st.max_ms)} m/s)</h3>"
            + render_histogram(st)
            + "<details><summary>worst grid points</summary>" + render_worst_points(ha, st) + "</details>"
            + "<details><summary>worst time steps</summary>" + render_worst_times(ha, st) + "</details>"
        )

    generated = datetime.now().astimezone().strftime("%Y-%m-%d %H:%M:%S %z")
    return f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>TurbSim .bts equivalence report</title>
<style>{CSS}</style></head>
<body><div class="wrap">
<h1>TurbSim <span class="mono">.bts</span> equivalence report</h1>
<p class="sub">Generated {esc(generated)} by <span class="mono">{esc(TOOL_NAME)} {esc(TOOL_VERSION)}</span>
· {esc(f"{len(stats)} components compared")} · acceptance rule: {esc(rule)}.</p>

<div class="verdict {verdict_class}">{esc(verdict_text)}</div>

<h2>About LSB</h2>
<p>The BTS file stores each velocity component as a 16-bit integer. Each file carries its own per-component
scale and offset, and the physical value in m/s is <span class="mono">(int16 - offset) / scale</span>.
One LSB (least significant bit) is therefore <span class="mono">1 / scale</span> m/s — the smallest
difference that file can represent, so <b>1 LSB is file-specific</b> when the two headers differ. The
summary's int16 columns compare raw codes; the m/s columns decode each file with its own header. The verdict
applies <span class="mono">{esc(rule)}</span>; the <span class="mono">|Δ|&gt;1</span> column is a statistic and is
only part of the rule with <span class="mono">--strict</span>.</p>
<table><thead><tr><th>component</th>
<th class="num">A scale (1/m/s)</th><th class="num">A offset</th><th class="num">A 1 LSB (m/s)</th>
<th class="num">B scale (1/m/s)</th><th class="num">B offset</th><th class="num">B 1 LSB (m/s)</th>
<th class="num">shift at U_hub (code)</th></tr></thead><tbody>{lsb_rows}</tbody></table>
{quant_note}

<h2>Files</h2>
<table><thead><tr><th>role</th><th>file</th><th class="num">bytes</th><th>sha256</th><th>desc</th></tr></thead><tbody>
<tr><td>{esc(label_a)}</td><td class="mono">{esc(path_a)}</td><td class="num">{fmt_int(path_a.stat().st_size)}</td>
<td class="mono small">{esc(sha_a)}</td><td class="small">{esc(ha.desc) or "—"}</td></tr>
<tr><td>{esc(label_b)}</td><td class="mono">{esc(path_b)}</td><td class="num">{fmt_int(path_b.stat().st_size)}</td>
<td class="mono small">{esc(sha_b)}</td><td class="small">{esc(hb.desc) or "—"}</td></tr>
</tbody></table>
<p class="note">The <span class="mono">desc</span> field stores the generating program, its version and a
timestamp; it has no compiler field. The build labels above come from <span class="mono">--label-a</span> /
<span class="mono">--label-b</span>. The desc strings are shown for identification only and are not compared.</p>

<h2>Summary</h2>
<table><thead><tr><th>comp</th><th class="num">samples</th><th class="num">identical</th>
<th class="num">identical %</th><th class="num">|Δ|=1 (LSB)</th><th class="num">|Δ|>1 (LSB)</th>
<th class="num">max |Δ| (LSB)</th><th class="num">max |Δ| (m/s)</th><th class="num">RMS Δ (m/s)</th>
<th>verdict</th></tr></thead>
<tbody>{summary_rows}</tbody></table>
{header_note}

<h2>Distributions</h2>
{"".join(sections)}

<h2>Headers</h2>
{render_header_table(ha, hb)}
<p class="note">Header values are informational. Grid parameters are recomputed from floating-point values,
so the last digits can differ between builds (for example <span class="mono">z_bottom</span>); the data
comparison uses only the int16 samples.</p>

<h2>How to reproduce</h2>
<p>Run the same input with the two builds, then:</p>
<p class="mono small">bts_report.py A.bts B.bts -o report.html</p>
<p class="note">Each component has {fmt_int(ha.n_samples_per_comp)} samples
({ha.ntimes} time steps × {ha.n_points} points).</p>

<p class="small">Integer values are the raw int16 samples of the <span class="mono">.bts</span> files;
1 LSB equals 1/scale m/s for the given component.  m/s columns use the header scale/offset.
This report is generated locally; nothing is uploaded.</p>
</div></body></html>
"""


# ---------------------------------------------------------------------------
# JSON output
# ---------------------------------------------------------------------------
def build_json(
    path_a: Path,
    path_b: Path,
    ha: BtsHeader,
    hb: BtsHeader,
    stats: list[CompStats],
    sha_a: str,
    sha_b: str,
    label_a: str,
    label_b: str,
    limit_lsb: int,
    strict_gt1: bool,
    max_ms: float | None,
    max_rms_ms: float | None,
) -> dict[str, Any]:
    headers_equal = headers_agree(ha, hb)
    return {
        "tool": {"name": TOOL_NAME, "version": TOOL_VERSION},
        "generated": datetime.now().astimezone().isoformat(),
        "criterion": {
            "max_lsb": limit_lsb,
            "strict_gt1_zero": strict_gt1,
            "max_ms": max_ms,
            "max_rms_ms": max_rms_ms,
            "text": rule_text(limit_lsb, strict_gt1, max_ms, max_rms_ms),
        },
        "warning": None
        if headers_equal or max_ms is not None or max_rms_ms is not None
        else "the two headers disagree on scale/offset; the int16 rule is code-domain only "
        "(pass --max-ms/--max-rms-ms for a physical acceptance)",
        "files": {
            "a": {"label": label_a, "path": str(path_a), "bytes": path_a.stat().st_size, "sha256": sha_a},
            "b": {"label": label_b, "path": str(path_b), "bytes": path_b.stat().st_size, "sha256": sha_b},
        },
        "headers": {
            "a": header_dict(ha),
            "b": header_dict(hb),
            "equal_scale_offset": headers_agree(ha, hb),
        },
        "components": {
            st.name: {
                "total": st.total,
                "identical": st.identical,
                "identical_pct": st.pct_identical,
                "diff_1_lsb": st.diff_1,
                "diff_gt1_lsb": st.diff_gt1,
                "max_lsb": st.max_lsb,
                "rms_lsb": st.rms_lsb,
                "max_ms": st.max_ms,
                "rms_ms": st.rms_ms,
                "physical_source": st.physical_source,
                "first_difference": None
                if st.first is None
                else {
                    "time_step": st.first[0],
                    "time_s": st.first[0] * ha.dt,
                    "point": st.first[1],
                    "delta_lsb": st.first[3],
                },
                "pass": st.pass_rule(limit_lsb, strict_gt1, max_ms, max_rms_ms),
                "failures": st.rule_failures(limit_lsb, strict_gt1, max_ms, max_rms_ms),
            }
            for st in stats
        },
        "pass": all(st.pass_rule(limit_lsb, strict_gt1, max_ms, max_rms_ms) for st in stats),
    }


def header_dict(h: BtsHeader) -> dict[str, Any]:
    return {
        "file_id": h.file_id,
        "nz": h.nz,
        "ny": h.ny,
        "ntower": h.ntower,
        "ntimes": h.ntimes,
        "z_res": h.z_res,
        "y_res": h.y_res,
        "dt": h.dt,
        "u_hub": h.u_hub,
        "z_hub": h.z_hub,
        "z_bottom": h.z_bottom,
        "scale": list(h.scale),
        "offset": list(h.offset),
        "desc": h.desc,
    }


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------
def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="bts_report.py",
        description="Compare two TurbSim .bts files and write a self-contained HTML report "
        "(u/v/w: identical count, LSB differences, m/s differences).",
    )
    parser.add_argument("a", type=Path, help="reference .bts file (A)")
    parser.add_argument("b", type=Path, help="candidate .bts file (B)")
    parser.add_argument("-o", "--html", type=Path, help="output HTML path (default: bts-report-<stamp>.html)")
    parser.add_argument("--json", type=Path, help="also write the statistics as JSON")
    parser.add_argument("--label-a", default="A", help="label shown for file A (default: A)")
    parser.add_argument("--label-b", default="B", help="label shown for file B (default: B)")
    parser.add_argument(
        "--chunk-times", type=int, default=64, metavar="N", help="time steps per streamed chunk (default: 64)"
    )
    parser.add_argument(
        "--max-lsb",
        type=int,
        default=1,
        metavar="N",
        help="acceptance limit for max|d| in LSB codes used by --gate (default: 1)",
    )
    parser.add_argument(
        "--strict",
        action="store_true",
        help="also require no sample with |d| > 1 LSB (redundant with --max-lsb 1)",
    )
    parser.add_argument(
        "--max-ms",
        type=float,
        default=None,
        metavar="X",
        help="also require max|d| <= X m/s, decoded with each file's own scale/offset (default: off)",
    )
    parser.add_argument(
        "--max-rms-ms",
        type=float,
        default=None,
        metavar="X",
        help="also require RMS d <= X m/s (default: off)",
    )
    parser.add_argument(
        "--gate", action="store_true", help="exit with status 2 when the acceptance rule is violated"
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    if args.chunk_times <= 0:
        print("error: --chunk-times must be positive", file=sys.stderr)
        return 1
    for path in (args.a, args.b):
        if not path.is_file():
            print(f"error: {path}: not a file", file=sys.stderr)
            return 1

    try:
        ha = read_header(args.a)
        hb = read_header(args.b)
    except ValueError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    if (ha.nz, ha.ny, ha.ntimes) != (hb.nz, hb.ny, hb.ntimes):
        print(
            "error: the two files do not describe the same grid/time axis "
            f"(A: {ha.nz}x{ha.ny}, {ha.ntimes} steps; B: {hb.nz}x{hb.ny}, {hb.ntimes} steps)",
            file=sys.stderr,
        )
        return 1
    if ha.ntower != hb.ntower:
        print(f"error: tower point count differs (A: {ha.ntower}, B: {hb.ntower})", file=sys.stderr)
        return 1

    sha_a = sha256_file(args.a)
    sha_b = sha256_file(args.b)
    stats = compare_lsb(args.a, args.b, ha, hb, args.chunk_times)
    if headers_agree(ha, hb):
        finalize_physical(stats, ha)
    else:
        compare_physical_decode(args.a, args.b, ha, hb, stats, args.chunk_times)
        if args.max_ms is None and args.max_rms_ms is None:
            print(
                "warning: the two headers disagree on scale/offset; the int16 rule is code-domain only. "
                "Pass --max-ms/--max-rms-ms for a physical acceptance.",
                file=sys.stderr,
            )

    fails_by_comp = [
        st.rule_failures(args.max_lsb, args.strict, args.max_ms, args.max_rms_ms) for st in stats
    ]
    overall = all(not fails for fails in fails_by_comp)
    for st, fails in zip(stats, fails_by_comp):
        print(
            f"{st.name}: {fmt_pct(st.pct_identical)} identical, "
            f"max {st.max_lsb} LSB, |d|>1 = {fmt_int(st.diff_gt1)}, "
            f"max {fmt_ms(st.max_ms)} m/s, RMS {fmt_ms(st.rms_ms)} m/s -> "
            f"{'PASS' if not fails else 'FAIL'}"
        )
        for reason in fails:
            print(f"  fail: {reason}")
    print(f"verdict: {'PASS' if overall else 'FAIL'} ({rule_text(args.max_lsb, args.strict, args.max_ms, args.max_rms_ms)})")

    output = args.html or Path(f"bts-report-{datetime.now():%Y%m%d-%H%M%S}.html")
    report = render_html(
        args.a,
        args.b,
        ha,
        hb,
        stats,
        sha_a,
        sha_b,
        args.label_a,
        args.label_b,
        args.max_lsb,
        args.strict,
        args.max_ms,
        args.max_rms_ms,
    )
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(report, encoding="utf-8")
    print(f"html: {output.resolve()} ({output.stat().st_size:,} bytes)")

    if args.json:
        payload = build_json(
            args.a,
            args.b,
            ha,
            hb,
            stats,
            sha_a,
            sha_b,
            args.label_a,
            args.label_b,
            args.max_lsb,
            args.strict,
            args.max_ms,
            args.max_rms_ms,
        )
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(payload, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"json: {args.json.resolve()}")

    if args.gate and not overall:
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
