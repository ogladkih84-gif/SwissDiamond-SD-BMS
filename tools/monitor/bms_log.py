#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Swiss Diamond BMS — passive UART CSV logger and automatic charge/motor plots (v2.1, four-step / RGB setup).
Nano USB: 57600 8N1; PIC UART: 9600 8N1. Never sends ICSP commands.
Python 3.8+; capture: pyserial; plotting: matplotlib (optional).
"""
import argparse
import csv
from datetime import datetime
import math
from pathlib import Path
import re
import sys
import time

FIELDS = (
    "seq,CO,DO,key,pack,ntc,chg,rs1,rs2,pack_mV,chg_mV,state,reason,"
    "QM1,QS1,PWM_pct,Q7,brush_fault,latch,chg_elapsed_s,temp_ok_s,temp_C,"
    "boot_ok_ms,PWM_target_pct,ref_err,reset_flags,rgb_color"
).split(",")
META = ["timestamp", "elapsed_s", "session"]
HEADER = ",".join(FIELDS)
LEGACY_HEADER = ",".join(FIELDS[:-1])
ADC = ("key", "pack", "ntc", "chg", "rs1", "rs2")
FLAGS = ("CO", "DO", "QM1", "QS1", "Q7", "brush_fault", "latch", "ref_err")
UINT = re.compile(r"[0-9]+\Z", re.ASCII)


class MonitorParser:
    """Parse only full newline-terminated rows; track PIC restart."""
    def __init__(self):
        self.session = 0
        self.last_seq = None
        self.rows = 0
        self.rejected = 0
        self.buf = bytearray()
        self.columns = 27  # current v1.2.1 RGB MONITOR

    def feed(self, chunk):
        self.buf.extend(chunk)
        while True:
            end = self.buf.find(b"\n")
            if end < 0:
                if len(self.buf) > 4096:
                    self.buf.clear()
                    self.rejected += 1
                break
            raw = bytes(self.buf[:end]).rstrip(b"\r")
            del self.buf[:end+1]
            if len(raw) > 4096:
                self.rejected += 1
                continue
            row = self.parse_line(raw)
            if row is not None:
                yield row

    def parse_line(self, raw):
        try:
            line = raw.decode("ascii").strip()
        except UnicodeDecodeError:
            self.rejected += 1
            return None
        # A previous unfinished line can be joined to a new boot banner.
        if "SD_BMS," in line:
            self.last_seq = None
            self.session += 1
            banner = line.split("SD_BMS,", 1)[1]
            if "RGB" in banner:
                self.columns = 27
            elif ",MONITOR," in banner:
                self.columns = 26
            return None
        # Accept a header glued to the first data row by an external monitor.
        for marker in (HEADER, LEGACY_HEADER):
            if line.startswith(marker):
                self.columns = 27 if marker == HEADER else 26
                line = line[len(marker):].lstrip(" \t")
                break
        if not line or line.startswith(("[BMS]", "#")):
            return None
        values = line.split(",")
        if len(values) != self.columns:
            self.rejected += 1
            return None
        if len(values) == 26:
            values.append("")  # older v1.2 MONITOR, no RGB column
        row = dict(zip(FIELDS, values))
        for name, value in row.items():
            if name == "temp_C" and value == "NA":
                continue
            if name == "rgb_color" and value == "":
                continue
            if name == "temp_C":
                if not re.fullmatch(r"-?[0-9]+", value, re.ASCII):
                    self.rejected += 1
                    return None
            elif not UINT.fullmatch(value):
                self.rejected += 1
                return None
        # Preserve protection/fault and out-of-calibration temperature values.
        if (any(not 0 <= int(row[k]) <= 1023 for k in ADC)
            or any(int(row[k]) not in (0, 1) for k in FLAGS)
            or any(not 0 <= int(row[k]) <= 100 for k in ("PWM_pct", "PWM_target_pct"))
            or (row["rgb_color"] and not 0 <= int(row["rgb_color"]) <= 7)):
            self.rejected += 1
            return None
        seq = int(row["seq"])
        if self.session == 0:
            self.session = 1
        elif self.last_seq is not None and seq < self.last_seq:
            self.session += 1
        self.last_seq = seq
        self.rows += 1
        return [self.session] + values


# Nominal circuit calibration from the project schematic / FVR2048_RS.
FVR_V = 2.048
ADC_MAX = 1023
RS1_OHM = 0.005
RS2_OHM = 0.050
DEFAULT_ZERO = 1.0  # idle channels measured 1 ADC in owner logs
MODES = {0:"IDLE", 1:"STARTING", 2:"ECO", 3:"TURBO", 4:"CHG_WAIT",
         5:"CHARGING", 6:"CHG_DONE", 7:"FAULT", 8:"OFF", 9:"CHG_PAUSE",
         10:"BOOT_WAIT", 11:"RGB_SETUP"}
EXTRA = ["mode", "I_motor_A", "I_brush_A", "rs1_zero_adc", "rs2_zero_adc"]
MODE_COLORS = {"STARTING":"#fef3c7", "ECO":"#dbeafe", "TURBO":"#dcfce7",
               "CHARGING":"#dcfce7", "CHG_WAIT":"#e0e7ff",
               "CHG_PAUSE":"#dbeafe", "CHG_DONE":"#f1f5f9",
               "FAULT":"#fee2e2", "40%":"#dbeafe", "60%":"#e0f2fe", "80%":"#fef3c7", "100%":"#dcfce7"}


def current_a(adc, resistance, zero):
    return max(0.0, float(adc)-zero)*FVR_V/(ADC_MAX*resistance)


def mode_label(state, target):
    if state == 2 and target in (40, 60, 80):
        return f"{int(target)}%"
    # TURBO retains name for compatibility with historic 50/100 logs;
    # target track gives 100% in every version.
    return MODES.get(state, "UNKNOWN")


def extra_columns(row, z1, z2):
    # FVR failure makes the current conversion unreliable; leave it blank.
    good = row["ref_err"] == "0"
    return [mode_label(int(row["state"]), int(row["PWM_target_pct"])),
            f"{current_a(row['rs1'], RS1_OHM, z1):.3f}" if good else "",
            f"{current_a(row['rs2'], RS2_OHM, z2):.3f}" if good else "",
            f"{z1:g}", f"{z2:g}"]


def read_samples(path, zero1=None, zero2=None):
    samples = []
    with path.open("r", encoding="utf-8-sig", newline="") as stream:
        r = csv.DictReader(stream)
        required = {"elapsed_s", "session", "pack_mV", "chg_mV", "temp_C",
                    "state", "Q7", "QM1", "QS1", "PWM_pct", "PWM_target_pct",
                    "rs1", "rs2", "ref_err"}
        if not required.issubset(r.fieldnames or []):
            raise ValueError("CSV lacks logger time or BMS telemetry columns.")
        for row in r:
            try:
                t = float(row["elapsed_s"])
                p = float(row["pack_mV"])/1000
                c = float(row["chg_mV"])/1000
                st = int(row["state"])
                pwm = float(row["PWM_pct"])
                target = float(row["PWM_target_pct"])
                q7 = int(row["Q7"])
                qm1 = int(row["QM1"])
                qs1 = int(row["QS1"])
                session = int(row["session"])
                z1 = zero1 if zero1 is not None else float(row.get("rs1_zero_adc") or DEFAULT_ZERO)
                z2 = zero2 if zero2 is not None else float(row.get("rs2_zero_adc") or DEFAULT_ZERO)
                ok = row["ref_err"] == "0"
                i1 = current_a(row["rs1"], RS1_OHM, z1) if ok else math.nan
                i2 = current_a(row["rs2"], RS2_OHM, z2) if ok else math.nan
                v = float(row["temp_C"]) if row["temp_C"] not in ("NA", "", None) else math.nan
            except (TypeError, ValueError):
                continue
            if not all(math.isfinite(x) for x in (t, p, c, pwm, target, z1, z2)):
                continue
            family = ("charge" if st in (4,5,6,9) or q7 else
                      "motor" if st in (1,2,3) or qm1 or qs1 or pwm else "idle")
            samples.append(dict(t=t, pack=p, chg=c, temp=v, state=st,
                                mode=mode_label(st, target), family=family,
                                q7=q7, pwm=pwm, target=target, i1=i1, i2=i2,
                                session=session, z1=z1, z2=z2))
    return samples


def episodes(samples, family):
    """Split active episodes at charger/motor changes, restart or long gaps.
    Include 3 seconds of adjacent idle/fault/STOP data, without other modes.
    """
    groups = []
    last = None
    other = "motor" if family == "charge" else "charge"
    timeout = 120 if family == "charge" else 15
    for i, s in enumerate(samples):
        if s["family"] != family:
            continue
        if (last is None or s["session"] != samples[last]["session"]
                or not 0 <= s["t"]-samples[last]["t"] <= timeout
                or any(x["family"] == other or x["session"] != s["session"]
                       for x in samples[last+1:i])):
            groups.append([i, i])
        else:
            groups[-1][1] = i
        last = i
    result = []
    for start, end in groups:
        a, b = start, end
        while (a > 0 and samples[a-1]["session"] == samples[start]["session"]
               and samples[a-1]["family"] == "idle"
               and 0 <= samples[start]["t"]-samples[a-1]["t"] <= 3):
            a -= 1
        while (b+1 < len(samples) and samples[b+1]["session"] == samples[end]["session"]
               and samples[b+1]["family"] == "idle"
               and 0 <= samples[b+1]["t"]-samples[end]["t"] <= 3):
            b += 1
        result.append(samples[a:b+1])
    return result


def line_data(samples, key, origin, scale):
    x, y = [], []
    last = None
    for s in samples:
        if last is not None and (s["session"] != last["session"]
                or not 0 <= s["t"]-last["t"] <= 5):
            x.append(math.nan)
            y.append(math.nan)
        x.append((s["t"]-origin)/scale)
        y.append(s[key])
        last = s
    return x, y


def mode_spans(samples, origin, scale):
    spans = []
    for a,b in zip(samples,samples[1:]):
        if (a["session"] != b["session"] or not 0 < b["t"]-a["t"] <= 5
                or a["mode"] not in MODE_COLORS):
            continue
        start, end = (a["t"]-origin)/scale, (b["t"]-origin)/scale
        if spans and spans[-1][2] == a["mode"] and abs(spans[-1][1]-start) < 1e-8:
            spans[-1] = (spans[-1][0], end, a["mode"])
        else:
            spans.append((start,end,a["mode"]))
    return spans


def plot_csv(path, zero1=None, zero2=None):
    """Auto-create charge/motor PNGs from this or v1.0 CSV (no COM access)."""
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        from matplotlib.patches import Patch
    except ImportError:
        print("Plot unavailable. Install: py -3 -m pip install matplotlib")
        return False

    samples = read_samples(path, zero1, zero2)
    if not samples:
        print("No valid CSV samples; no plot produced.")
        return False
    jobs = []
    for family in ("charge", "motor"):
        for n, segment in enumerate(episodes(samples,family),1):
            jobs.append((family,n,segment))
    if not jobs:
        jobs = [("idle",1,samples)]
    for family,n,data in jobs:
        origin = data[0]["t"]
        duration = data[-1]["t"]-origin
        scale, unit = ((3600,"h") if duration >= 1800 else (60,"min")) if family=="charge" else (1,"s")
        # Give very short charge tests seconds for an intuitive horizontal axis.
        if family=="charge" and duration<60:
            scale,unit=1,"s"
        if family=="motor":
            tracks = [
                ("pack","Pack voltage (V)","#2563eb"),
                ("i1","Motor current (A)","#dc2626"),
                ("i2","Brush current (A)","#0f8b68"),
                ("pwm","PWM duty (%)","#7c3aed"),
                ("temp","NTC temperature (°C)","#d97706"),
            ]
        elif family=="charge":
            tracks = [
                ("pack","Pack voltage (V)","#2563eb"),
                ("chg","Charger voltage (V)","#0f8b68"),
                ("temp","NTC temperature (°C)","#d97706"),
                ("q7","Q7 command","#64748b"),
            ]
        else:
            tracks = [
                ("pack","Pack voltage (V)","#2563eb"),
                ("chg","Charger voltage (V)","#0f8b68"),
                ("temp","NTC temperature (°C)","#d97706"),
            ]
        fig, axes = plt.subplots(len(tracks),1,figsize=(11,2.0*len(tracks)+.8),
                                 sharex=True,constrained_layout=True)
        spans = mode_spans(data, origin, scale)
        marks = "." if len(data)<500 else None
        for ax,(key,label,color) in zip(axes,tracks):
            for left,right,mode in spans:
                ax.axvspan(left,right,color=MODE_COLORS[mode],alpha=.45,lw=0)
            x,y = line_data(data,key,origin,scale)
            ax.plot(x,y,color=color,lw=1.2,marker=marks,markersize=3,
                    drawstyle="steps-post" if key=="q7" else "default")
            ax.set_ylabel(label)
            ax.grid(True,alpha=.25)
            if key=="pwm":
                tx,ty=line_data(data,"target",origin,scale)
                ax.plot(tx,ty,color="#64748b",lw=1,ls="--",label="Target")
                ax.plot([],[],color=color,label="Reported duty")
                ax.set_ylim(-5,105)
                ax.legend(loc="best")
            elif key=="q7":
                ax.set_ylim(-.15,1.15)
                ax.set_yticks([0,1])
            elif key in ("i1","i2"):
                ax.set_ylim(bottom=0)
        if family=="charge":
            cutoff=32.785
            vmax=max(s["pack"] for s in data)
            vmin=min(s["pack"] for s in data)
            if cutoff-vmax<=max(.3,vmax-vmin):
                axes[0].axhline(cutoff,ls="--",color="#64748b",lw=1,label="Cutoff 32.785 V")
        modes=list(dict.fromkeys(mode for _,_,mode in spans))
        handles, _ = axes[0].get_legend_handles_labels()
        handles += [Patch(facecolor=MODE_COLORS[k],label=k) for k in modes]
        if handles:
            axes[0].legend(handles=handles,loc="best",ncol=min(4,len(handles)),fontsize=8)
        axes[-1].set_xlabel(f"Time within recorded episode ({unit})")
        note=("Motor/brush: estimated from sampled shunts, not peak or mean battery current"
              if family=="motor" else
              "Charge current not measured by this BMS | cutoff 32.785 V" if family=="charge" else "No active cycle detected")
        fig.suptitle(f"Swiss Diamond BMS — {family.upper()} | {path.stem}\n{note}",fontsize=12)
        suffix=f"_{family}"+(f"_{n:02d}" if n>1 else "")
        target=path.with_name(path.stem+suffix+".png")
        fig.savefig(target,dpi=160)
        plt.close(fig)
        print("Graph:",target.resolve())
    return True


def capture(port_name, baud, path, z1=DEFAULT_ZERO, z2=DEFAULT_ZERO):
    try:
        import serial
    except ImportError:
        print("Install pyserial: py -3 -m pip install pyserial", file=sys.stderr)
        return 1, 0
    parser = MonitorParser()
    raw_path = path.with_suffix(".uart.log")
    if path.exists() or raw_path.exists():
        print("Output already exists; choose a different --output filename.", file=sys.stderr)
        return 1, 0
    path.parent.mkdir(parents=True, exist_ok=True)
    status = 0
    started = time.monotonic()
    last_print = -10.0
    last_state = None
    try:
        # Opening with DTR/RTS low reduces Nano auto-reset risk.
        # No writes are made to the COM port, no ICSP or programming commands.
        ser = serial.Serial(port=None, baudrate=baud, bytesize=8, parity="N",
                            stopbits=1, timeout=.25, xonxoff=False, rtscts=False,
                            dsrdtr=False)
        ser.dtr = False
        ser.rts = False
        ser.port = port_name
        with ser, path.open("x", encoding="utf-8-sig", newline="") as stream, raw_path.open("xb") as raw:
            writer = csv.writer(stream)
            writer.writerow(META + FIELDS + EXTRA)
            stream.flush()
            print(f"Listening {port_name} at {baud} 8N1; no commands sent.")
            print("CSV:", path.resolve())
            print("Raw UART:", raw_path.resolve())
            print("Ctrl+C = stop and save automatic graphs. No data? Waiting for BMS.")
            print(f"Shunt zero correction ADC: RS1={z1:g}, RS2={z2:g}; charge current not measured.")
            while True:
                chunk = ser.read(max(1, min(4096, ser.in_waiting)))
                if not chunk:
                    continue
                raw.write(chunk)
                raw.flush()
                for row in parser.feed(chunk):
                    elapsed = time.monotonic() - started
                    stamp = datetime.now().astimezone().isoformat(timespec="milliseconds")
                    data = dict(zip(FIELDS, row[1:]))
                    extra = extra_columns(data, z1, z2)
                    writer.writerow([stamp, f"{elapsed:.3f}"] + row + extra)
                    stream.flush()
                    state = (data["state"], data["reason"], data["Q7"], data["latch"])
                    if elapsed-last_print >= 10 or state != last_state:
                        print(f"{elapsed/60:8.2f} min | "
                              f"PACK {int(data['pack_mV'])/1000:6.3f} V | "
                              f"CHG {int(data['chg_mV'])/1000:6.3f} V | "
                              f"T {data['temp_C']} C | I1 {extra[1] or 'NA'} A | "
                              f"I2 {extra[2] or 'NA'} A | "
                              f"state {data['state']} Q7 {data['Q7']} "
                              f"latch {data['latch']} | n={parser.rows}", flush=True)
                        last_print, last_state = elapsed, state
    except KeyboardInterrupt:
        print("\nRecording stopped by user.")
    except (OSError, serial.SerialException) as exc:
        print(f"Serial/file error: {exc}\nClose other COM monitors if the port is busy.", file=sys.stderr)
        status = 1
    finally:
        if parser.buf:
            parser.rejected += 1
        print(f"Saved rows: {parser.rows}; skipped/incomplete rows: {parser.rejected}.")
    return status, parser.rows


def main():
    p = argparse.ArgumentParser(description=__doc__,
        epilog="Examples: py -3 bms_log.py COM3 ; py -3 bms_log.py --plot bms_logs/file.csv")
    p.add_argument("port", nargs="?", default="COM3")
    p.add_argument("--baud", type=int, default=57600, help="USB baud; Nano v2/v2.1 = 57600")
    p.add_argument("--output", type=Path, help="CSV file; must not exist")
    p.add_argument("--plot", type=Path, help="Build graph from existing CSV only")
    p.add_argument("--no-plot", action="store_true", help="Record CSV only (and raw UART)")
    p.add_argument("--rs1-zero", type=float, help="RS1 zero offset in ADC counts (default 1; plot uses recorded value)")
    p.add_argument("--rs2-zero", type=float, help="RS2 zero offset in ADC counts (default 1; plot uses recorded value)")
    a = p.parse_args()
    for z in (a.rs1_zero, a.rs2_zero):
        if z is not None and (not math.isfinite(z) or not 0 <= z <= 1023):
            p.error("Zero correction must be between 0 and 1023 ADC counts")
    if a.plot:
        try:
            return 0 if plot_csv(a.plot, a.rs1_zero, a.rs2_zero) else 1
        except (OSError, ValueError) as exc:
            print("Plot error:", exc, file=sys.stderr)
            return 1
    path = a.output or Path("bms_logs") / datetime.now().strftime("BMS_%Y-%m-%d_%H-%M-%S.csv")
    if path.suffix.lower() != ".csv":
        p.error("--output must end in .csv")
    status, rows = capture(a.port, a.baud, path,
                           DEFAULT_ZERO if a.rs1_zero is None else a.rs1_zero,
                           DEFAULT_ZERO if a.rs2_zero is None else a.rs2_zero)
    if rows and not a.no_plot:
        try:
            plot_csv(path)
        except (OSError, ValueError) as exc:
            print("Plot error (CSV is saved):", exc, file=sys.stderr)
    return status


if __name__ == "__main__":
    sys.exit(main())
