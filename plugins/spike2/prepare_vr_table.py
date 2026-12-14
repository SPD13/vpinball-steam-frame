#!/usr/bin/env python3
"""prepare_vr_table.py - Patch a VPX table for SPIKE 2 VR on Steam Frame.

Runs spike2-vpx's padvpx.py patch (or accepts an already-patched (PAD).vpx) and
applies vrfit.backbox_in_place() with NATIVE_LCD_URI = ctrl://spike2/display so
the 16:9 Stern LCD renders directly inside the table's VR backbox.

Usage:
    python3 prepare_vr_table.py --rig /path/to/spike2-vpx/tools/spike2_emu \\
        /path/to/Table.vpx --out /tmp/patched
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("table", help="Source .vpx (or already-patched (PAD).vpx)")
    ap.add_argument("--out", required=True, help="Output directory")
    ap.add_argument("--rig", default=os.environ.get("SPIKE2_VPX_RIG", ""),
                    help="Path to spike2-vpx/tools/spike2_emu (or set SPIKE2_VPX_RIG)")
    ap.add_argument("--title", default="", help="Override SPIKE 2 title name (auto-detected if omitted)")
    args = ap.parse_args(argv)

    rig = Path(args.rig).resolve() if args.rig else None
    if not rig or not (rig / "vpx" / "vrfit.py").is_file():
        sys.stderr.write("ERROR: pass --rig /path/to/spike2-vpx/tools/spike2_emu (or set SPIKE2_VPX_RIG)\n")
        return 2

    vpx_dir = rig / "vpx"
    for p in (str(vpx_dir), str(rig)):
        if p not in sys.path:
            sys.path.insert(0, p)

    import padlaunch
    import vrfit

    src = Path(args.table).resolve()
    outdir = Path(args.out).resolve()
    outdir.mkdir(parents=True, exist_ok=True)

    if "(PAD)" in src.stem:
        patched = outdir / src.name
        if src != patched:
            patched.write_bytes(src.read_bytes())
        title = args.title
    else:
        cmd = [sys.executable, str(vpx_dir / "padvpx.py"), "patch", str(src), "--out", str(outdir)]
        proc = subprocess.run(cmd, capture_output=True, text=True)
        sys.stdout.write(proc.stdout)
        sys.stderr.write(proc.stderr)
        if proc.returncode != 0:
            return proc.returncode
        candidates = sorted(outdir.glob("*(PAD)*.vpx"), key=lambda p: p.stat().st_mtime, reverse=True)
        if not candidates:
            sys.stderr.write(f"ERROR: padvpx.py patch produced no (PAD).vpx in {outdir}\n")
            return 1
        patched = candidates[0]
        title = args.title
        if not title:
            for line in proc.stdout.splitlines():
                if line.startswith("recognised "):
                    title = line.split()[1].rstrip(":")
                    break

    if not title:
        sys.stderr.write("ERROR: could not auto-detect SPIKE 2 title; re-run with --title <name>\n")
        return 2

    mapping = padlaunch.table_map(title)
    vrfit.NATIVE_LCD_URI = b"ctrl://spike2/display"
    lines = vrfit.backbox_in_place(str(patched), mapping, native=True, vr=True)
    for line in lines:
        print(line)
    print(f"Ready for Steam Frame: {patched}")
    vbs = outdir / "PADSPIKE2.vbs"
    if vbs.is_file():
        print(f"Also copy alongside table: {vbs}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
