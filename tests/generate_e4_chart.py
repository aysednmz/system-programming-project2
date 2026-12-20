#!/usr/bin/env python3
"""Generate publication-quality SVG chart for Experiment E4 from CSV results."""

import csv
import math
from collections import OrderedDict
from pathlib import Path
from xml.sax.saxutils import escape

PROJECT_DIR = Path(__file__).resolve().parent.parent
CSV_PATH = PROJECT_DIR / "doc" / "student3_e4_results.csv"
SVG_PATH = PROJECT_DIR / "doc" / "student3_e4_chart.svg"


def load_means(csv_path: Path):
    grouped = OrderedDict()
    with csv_path.open(newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            key = (row["label"], row["method"], int(row["buf_bytes"]))
            grouped.setdefault(key, []).append(row)

    results = []
    for (label, method, buf_bytes), items in grouped.items():
        n = len(items)
        results.append({
            "label": label,
            "method": method,
            "buf_bytes": buf_bytes,
            "real": sum(float(x["real_s"]) for x in items) / n,
            "user": sum(float(x["user_s"]) for x in items) / n,
            "sys": sum(float(x["sys_s"]) for x in items) / n,
        })
    return results


def build_svg(results) -> str:
    width, height = 1120, 500
    svg = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
        f'viewBox="0 0 {width} {height}">',
        '<rect width="100%" height="100%" fill="#ffffff"/>',
        '<style>',
        '  text { font-family: "DejaVu Sans", Arial, Helvetica, sans-serif; fill: #1f2937; }',
        '  .title { font-size: 17px; font-weight: 700; }',
        '  .subtitle { font-size: 13px; font-weight: 600; fill: #111827; }',
        '  .axis-label { font-size: 12px; font-weight: 600; fill: #374151; }',
        '  .tick { font-size: 10.5px; fill: #4b5563; }',
        '  .val { font-size: 10px; font-weight: 600; fill: #111827; }',
        '  .legend { font-size: 11px; fill: #1f2937; }',
        '  .caption { font-size: 11px; fill: #4b5563; }',
        '</style>',
        f'<text x="{width / 2:.1f}" y="28" text-anchor="middle" class="title">'
        'Experiment E4: 20 MiB File Copy Performance (Mean Real Time, 3 Runs)</text>',
    ]

    # --- Panel A: All 4 methods (log scale horizontal bar chart) ---
    p1_x, p1_y, p1_w, p1_h = 165, 68, 355, 345
    svg.append(
        f'<text x="{p1_x + p1_w / 2:.1f}" y="52" text-anchor="middle" class="subtitle">'
        '(a) All Configurations (Log Scale)</text>'
    )

    max_real = max(r["real"] for r in results)
    min_exp = -3  # 0.001 s
    max_exp = max(1, math.ceil(math.log10(max(max_real, 0.01))))

    def log_x(val: float) -> float:
        clamped = max(val, 10 ** min_exp)
        frac = (math.log10(clamped) - min_exp) / (max_exp - min_exp)
        return p1_x + frac * p1_w

    # Grid lines and x-axis ticks for Panel A
    for exp in range(min_exp, max_exp + 1):
        gx = log_x(10 ** exp)
        svg.append(
            f'<line x1="{gx:.1f}" y1="{p1_y}" x2="{gx:.1f}" y2="{p1_y + p1_h}" '
            f'stroke="#e5e7eb" stroke-width="1"/>'
        )
        tick_lbl = f"{10 ** exp:g}"
        svg.append(
            f'<text x="{gx:.1f}" y="{p1_y + p1_h + 16}" text-anchor="middle" class="tick">'
            f'{tick_lbl}</text>'
        )

    svg.append(
        f'<rect x="{p1_x}" y="{p1_y}" width="{p1_w}" height="{p1_h}" '
        f'fill="none" stroke="#9ca3af" stroke-width="1"/>'
    )
    svg.append(
        f'<text x="{p1_x + p1_w / 2:.1f}" y="{p1_y + p1_h + 38}" text-anchor="middle" '
        f'class="axis-label">Mean Real Time (s, log10 scale)</text>'
    )

    method_colors = {
        "A": "#dc2626",  # red - unbuffered syscall
        "B": "#2563eb",  # blue - buffered syscall
        "C": "#d97706",  # amber - char stdio
        "D": "#059669",  # green - buffered stdio
    }

    row_step = p1_h / len(results)
    bar_h = row_step * 0.62

    for idx, r in enumerate(results):
        cy = p1_y + idx * row_step + row_step / 2
        by = cy - bar_h / 2
        bx_end = log_x(r["real"])
        bw = max(2.0, bx_end - p1_x)
        color = method_colors[r["method"]]

        svg.append(
            f'<text x="{p1_x - 8}" y="{cy + 4:.1f}" text-anchor="end" class="tick">'
            f'{escape(r["label"])}</text>'
        )
        svg.append(
            f'<rect x="{p1_x}" y="{by:.1f}" width="{bw:.1f}" height="{bar_h:.1f}" '
            f'rx="2" fill="{color}" opacity="0.88"/>'
        )
        val_x = min(bx_end + 6, p1_x + p1_w - 4)
        anchor = "start" if bx_end + 48 < p1_x + p1_w else "end"
        text_fill = "#111827" if anchor == "start" else "#ffffff"
        if anchor == "end":
            val_x = bx_end - 6
        svg.append(
            f'<text x="{val_x:.1f}" y="{cy + 3.5:.1f}" text-anchor="{anchor}" '
            f'class="val" style="fill:{text_fill}">{r["real"]:.3f} s</text>'
        )

    # --- Panel B: Buffered Methods (Linear scale: real time vs buffer size) ---
    p2_x, p2_y, p2_w, p2_h = 625, 68, 455, 345
    svg.append(
        f'<text x="{p2_x + p2_w / 2:.1f}" y="52" text-anchor="middle" class="subtitle">'
        '(b) Effect of Buffer Size: read/write vs fread/fwrite</text>'
    )

    buf_sizes = [128, 1024, 8192, 65536]
    buf_labels = ["128 B", "1 KiB", "8 KiB", "64 KiB"]
    b_map = {r["buf_bytes"]: r["real"] for r in results if r["method"] == "B"}
    d_map = {r["buf_bytes"]: r["real"] for r in results if r["method"] == "D"}

    b_vals = [b_map[s] for s in buf_sizes]
    d_vals = [d_map[s] for s in buf_sizes]
    y_max = max(max(b_vals), max(d_vals), 0.05) * 1.18

    def lin_y(val: float) -> float:
        return p2_y + p2_h - (val / y_max) * p2_h

    x_positions = [p2_x + (i + 0.5) * (p2_w / len(buf_sizes)) for i in range(len(buf_sizes))]

    # Horizontal grid lines
    num_ticks = 5
    for i in range(num_ticks + 1):
        val = (y_max / num_ticks) * i
        gy = lin_y(val)
        svg.append(
            f'<line x1="{p2_x}" y1="{gy:.1f}" x2="{p2_x + p2_w}" y2="{gy:.1f}" '
            f'stroke="#e5e7eb" stroke-width="1"/>'
        )
        svg.append(
            f'<text x="{p2_x - 8}" y="{gy + 3.5:.1f}" text-anchor="end" class="tick">'
            f'{val:.3f}</text>'
        )

    for px, lbl in zip(x_positions, buf_labels):
        svg.append(
            f'<line x1="{px:.1f}" y1="{p2_y}" x2="{px:.1f}" y2="{p2_y + p2_h}" '
            f'stroke="#f3f4f6" stroke-width="1"/>'
        )
        svg.append(
            f'<text x="{px:.1f}" y="{p2_y + p2_h + 18}" text-anchor="middle" class="tick">'
            f'{lbl}</text>'
        )

    svg.append(
        f'<rect x="{p2_x}" y="{p2_y}" width="{p2_w}" height="{p2_h}" '
        f'fill="none" stroke="#9ca3af" stroke-width="1"/>'
    )
    svg.append(
        f'<text x="{p2_x + p2_w / 2:.1f}" y="{p2_y + p2_h + 38}" text-anchor="middle" '
        f'class="axis-label">Buffer Size</text>'
    )
    svg.append(
        f'<text x="{p2_x - 52}" y="{p2_y + p2_h / 2:.1f}" text-anchor="middle" '
        f'class="axis-label" transform="rotate(-90 {p2_x - 52} {p2_y + p2_h / 2:.1f})">'
        'Mean Real Time (s)</text>'
    )

    def draw_series(vals, color, label_dy):
        pts = " ".join(f"{x:.1f},{lin_y(v):.1f}" for x, v in zip(x_positions, vals))
        svg.append(
            f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="2.5"/>'
        )
        for x, v in zip(x_positions, vals):
            y = lin_y(v)
            svg.append(
                f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4.5" fill="{color}" '
                f'stroke="#ffffff" stroke-width="1.5"/>'
            )
            svg.append(
                f'<text x="{x:.1f}" y="{y + label_dy:.1f}" text-anchor="middle" '
                f'class="val" style="fill:{color}">{v:.3f}s</text>'
            )

    draw_series(b_vals, "#2563eb", -10)
    draw_series(d_vals, "#059669", 18)

    # Legend in top-right of Panel B
    leg_x, leg_y = p2_x + p2_w - 205, p2_y + 14
    svg.append(
        f'<rect x="{leg_x}" y="{leg_y}" width="192" height="52" rx="4" '
        f'fill="#ffffff" fill-opacity="0.92" stroke="#d1d5db" stroke-width="1"/>'
    )
    svg.append(f'<line x1="{leg_x + 12}" y1="{leg_y + 18}" x2="{leg_x + 34}" y2="{leg_y + 18}" stroke="#2563eb" stroke-width="2.5"/>')
    svg.append(f'<circle cx="{leg_x + 23}" cy="{leg_y + 18}" r="3.5" fill="#2563eb"/>')
    svg.append(f'<text x="{leg_x + 42}" y="{leg_y + 22}" class="legend">Method B: read/write</text>')
    svg.append(f'<line x1="{leg_x + 12}" y1="{leg_y + 38}" x2="{leg_x + 34}" y2="{leg_y + 38}" stroke="#059669" stroke-width="2.5"/>')
    svg.append(f'<circle cx="{leg_x + 23}" cy="{leg_y + 38}" r="3.5" fill="#059669"/>')
    svg.append(f'<text x="{leg_x + 42}" y="{leg_y + 42}" class="legend">Method D: fread/fwrite</text>')

    svg.append(
        f'<text x="{width / 2:.1f}" y="{height - 14}" text-anchor="middle" class="caption">'
        'Figure 1. Mean real execution time (s) for copying a 20 MiB binary file on WSL2 tmpfs across 3 runs per configuration.</text>'
    )
    svg.append("</svg>\n")
    return "\n".join(svg)


def main() -> None:
    results = load_means(CSV_PATH)
    SVG_PATH.write_text(build_svg(results), encoding="utf-8")
    print(f"Generated chart: {SVG_PATH}")


if __name__ == "__main__":
    main()