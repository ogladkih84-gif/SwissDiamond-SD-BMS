#!/usr/bin/env python3
"""Build v0.2 with installed Microchip XC8; refuse incompatible HEX."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parent
NAME="BMS_diag_v02_LATCH"
CONFIG=(0x178C,0x3DFD,0x3FFF,0x3FFF)

def validate(path):
    mem={}
    base=0
    eof=False
    for n,line in enumerate(Path(path).read_text(encoding="ascii").splitlines(),1):
        if not line.strip(): continue
        if eof or not line.startswith(":"):
            raise ValueError(f"Bad record {n}")
        b=bytes.fromhex(line[1:])
        if len(b)<5 or len(b)!=b[0]+5 or sum(b)&255:
            raise ValueError(f"Invalid record checksum/length {n}")
        size,addr,typ,data=b[0],int.from_bytes(b[1:3],"big"),b[3],b[4:-1]
        if typ==4 and addr==0 and size==2:
            base=int.from_bytes(data,"big")<<16
        elif typ==0:
            for j,x in enumerate(data):
                a=base+addr+j
                if not (0<=a<0x8000 or 0x1000E<=a<0x10016):
                    raise ValueError(f"Unsupported address {a:#x}")
                if a in mem: raise ValueError(f"Overlapping address {a:#x}")
                mem[a]=x
        elif typ==1 and addr==0 and size==0: eof=True
        else: raise ValueError(f"Record type {typ} unsupported")
    if not eof or not all(a in mem for a in [0,1,*range(0x1000E,0x10016)]):
        raise ValueError("Missing EOF, reset vector or config")
    if any((a^1) not in mem or (a&1 and x>0x3F) for a,x in mem.items()):
        raise ValueError("Incomplete or invalid 14-bit word")
    cfg=tuple(mem[a]|(mem[a+1]<<8) for a in range(0x1000E,0x10016,2))
    if cfg!=CONFIG:
        raise ValueError("Unexpected CONFIG: "+", ".join(f"{x:04X}" for x in cfg))
    if mem[0]==255 and mem[1]==63: raise ValueError("Empty reset vector")
    return cfg

def compiler(explicit):
    if explicit: return str(Path(explicit).resolve())
    for name in ("xc8-cc","xc8-cc.exe"):
        p=shutil.which(name)
        if p: return p
    roots=[Path(os.getenv("ProgramFiles",r"C:\Program Files"))/"Microchip"/"xc8",
           Path(os.getenv("ProgramFiles(x86)",r"C:\Program Files (x86)"))/"Microchip"/"xc8",
           Path("/opt/microchip/xc8")]
    def ver(p):
        import re
        return tuple(int(n) for n in re.findall(r"\d+",p.parent.parent.name))
    candidates=[p for r in roots for q in ("v*/bin/xc8-cc.exe","v*/bin/xc8-cc") for p in r.glob(q)]
    if not candidates: raise FileNotFoundError("XC8 not found: install Microchip MPLAB XC8 or specify --xc8")
    return str(max(candidates,key=ver))

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--xc8",help="Path to xc8-cc(.exe)")
    ap.add_argument("--dfp",help="Optional PIC16F1xxxx DFP xc8 directory")
    ap.add_argument("--validate-only",type=Path,help="Inspect an existing HEX without building")
    args=ap.parse_args()
    if args.validate_only:
        cfg=validate(args.validate_only)
        print("HEX valid; CONFIG:",*(f"{x:04X}" for x in cfg))
        return
    cc=compiler(args.xc8)
    with tempfile.TemporaryDirectory(prefix="bms_v02_") as name:
        work=Path(name)
        for f in ("BMS_diag_v02_main.c","bench_logic.h"):
            shutil.copyfile(ROOT/f,work/f)
        cmd=[cc,"-mcpu=16F18346","-O1"]
        if args.dfp: cmd.append("-mdfp="+str(Path(args.dfp).resolve()))
        cmd += ["-o",NAME+".elf","BMS_diag_v02_main.c"]
        print("Building:",subprocess.list2cmdline(cmd),flush=True)
        subprocess.run(cmd,cwd=work,check=True)
        hexfile=work/(NAME+".hex")
        cfg=validate(hexfile)
        dest=ROOT/hexfile.name
        shutil.copyfile(hexfile,dest)
        print("CONFIG:",*(f"{x:04X}" for x in cfg))
        print("SHA256:",hashlib.sha256(dest.read_bytes()).hexdigest())
        print("Created:",dest)
        print("Compiler + HEX checks only; physical hardware not tested.")
if __name__=="__main__":
    try: main()
    except (OSError,ValueError,subprocess.CalledProcessError) as e:
        print("ERROR:",e)
        raise SystemExit(1)
