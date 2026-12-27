#!/usr/bin/env python3
"""Swiss Diamond PIC16F18346 only; Nano PIC Auto v2, MIT.
ICSP operations based on a-p-prog by Jaromir Sukuba (see included license).
Validates HEX, checks device ID, programs, verifies FLASH and CONFIG1..4,
then explicitly tells Nano to release target and start UART monitor.
"""
import argparse
from pathlib import Path
import sys
import time

FLASH_SIZE = 32768
CONFIG_ADDR = 0x1000E
ID = 0x30A5
PAGE = 64

def image(path):
    mem = {}
    base = 0
    eof = False
    for line_no, line in enumerate(Path(path).read_text(encoding="ascii").splitlines(), 1):
        if not line.strip():
            continue
        if eof or not line.startswith(":"):
            raise ValueError(f"Invalid HEX record at line {line_no}")
        rec = bytes.fromhex(line[1:])
        if len(rec) < 5 or rec[0] + 5 != len(rec) or sum(rec) & 255:
            raise ValueError(f"Bad HEX length/checksum at line {line_no}")
        size, typ = rec[0], rec[3]
        addr = int.from_bytes(rec[1:3], "big")
        data = rec[4:-1]
        if typ == 4 and size == 2 and addr == 0:
            base = int.from_bytes(data, "big") << 16
        elif typ == 0:
            for j, b in enumerate(data):
                a = base + addr + j
                if not (0 <= a < FLASH_SIZE or CONFIG_ADDR <= a < CONFIG_ADDR+8):
                    raise ValueError(f"Unsupported address 0x{a:X} (PIC16F18346 only)")
                if a in mem:
                    raise ValueError(f"Overlapping record at 0x{a:X}")
                mem[a] = b
        elif typ == 1 and size == 0 and addr == 0:
            eof = True
        else:
            raise ValueError(f"Unsupported record type/length at line {line_no}")
    if not eof or not {0, 1}.issubset(mem) or not all(a in mem for a in range(CONFIG_ADDR,CONFIG_ADDR+8)):
        raise ValueError("Missing EOF, reset vector or four config words")
    if any((a ^ 1) not in mem for a in mem):
        raise ValueError("Incomplete 14-bit word")
    if any(b > 0x3F for a,b in mem.items() if a & 1):
        raise ValueError("Invalid 14-bit program word")
    flash = bytearray(b"\xff\x3f"*(FLASH_SIZE//2))
    for a,b in mem.items():
        if a < FLASH_SIZE: flash[a] = b
    config = bytes(mem[a] for a in range(CONFIG_ADDR, CONFIG_ADDR+8))
    # These bits must remain erased/set: LVP, CP/CPD (no read protection).
    cfg = [int.from_bytes(config[i:i+2],"little") for i in range(0,8,2)]
    if not (cfg[2] & 0x2000) or (cfg[3] & 3) != 3:
        raise ValueError("LVP must stay ON; CP and CPD must stay OFF")
    return bytes(flash),config

class Link:
    def __init__(self, port): self.port=port
    def ready(self):
        # A single character, retried if software UART ISR overlapped it.
        self.port.reset_input_buffer()
        for attempt in range(12):
            self.port.write(b'p')
            self.port.flush()
            end=time.monotonic()+0.4
            buf=b""
            while time.monotonic()<end:
                buf += self.port.read(max(1, min(256,self.port.in_waiting)))
                if b"[BMS] PROG READY\r\n" in buf:
                    time.sleep(.08)
                    self.port.reset_input_buffer()
                    return
            time.sleep(.05)
        raise RuntimeError("No PROG READY from Nano Auto v2")
    def read_exact(self, n):
        out=bytearray()
        end=time.monotonic()+5
        while len(out)<n and time.monotonic()<end:
            out.extend(self.port.read(n-len(out)))
        if len(out)!=n: raise RuntimeError(f"Serial timeout: {len(out)}/{n} bytes")
        return bytes(out)
    def cmd(self, code, payload=b"", n=0):
        self.port.write(bytes([code,len(payload)])+payload)
        self.port.flush()
        ack=self.read_exact(1)[0]
        if ack!=(code|0x80):
            raise RuntimeError(f"Command 0x{code:02X}: bad ACK 0x{ack:02X}")
        return self.read_exact(n) if n else b""
    def seek_config(self, offset):
        self.cmd(9); self.cmd(4); self.cmd(5,bytes([offset]))
    def read_words(self, count):
        return self.cmd(6,bytes([count]),count*2)
    def write_words(self,data,slow=0):
        self.cmd(8,bytes([len(data),slow])+data)

def run(link, flash=None, config=None, probe=False, verify_only=False):
    link.ready()
    entered=False
    try:
        # Mark before request: if ACK fails after entry, try to abort anyway.
        entered=True
        link.cmd(1)
        link.seek_config(6)
        dev=int.from_bytes(link.read_words(2)[:2],"little")
        print(f"Device ID: {dev:04X}",flush=True)
        if dev!=ID:
            raise RuntimeError(f"Wrong device ID, expected {ID:04X}; no erase performed")
        if probe:
            link.cmd(0x0B); entered=False
            print("ID OK — monitor mode (no writing)",flush=True)
            return
        if not verify_only:
            print("Erasing PIC / writing FLASH...",flush=True)
            link.cmd(7); link.cmd(9)
            # Same row write/PC advancement as a-p-prog: every 64-byte row.
            for i in range(0,FLASH_SIZE,PAGE):
                link.write_words(flash[i:i+PAGE])
                if i%4096==0: print(f"  {i//1024} / 32 KiB",flush=True)
            link.seek_config(7)
            for i in range(0,8,2):
                link.write_words(config[i:i+2],1)
        print("Verifying all FLASH...",flush=True)
        link.cmd(9)
        for i in range(0,FLASH_SIZE,PAGE):
            actual=link.read_words(PAGE//2)
            expected=flash[i:i+PAGE]
            if actual!=expected:
                j=next(j for j in range(PAGE) if actual[j]!=expected[j])
                raise RuntimeError(f"FLASH mismatch byte 0x{i+j:04X}: expected {expected[j]:02X}, read {actual[j]:02X}")
        print("Verifying CONFIG1..4...",flush=True)
        for k in range(4):
            link.seek_config(7+k)
            actual=link.read_words(1)
            expected=config[k*2:k*2+2]
            if actual!=expected:
                raise RuntimeError(f"CONFIG{k+1} mismatch: expected {expected.hex()}, read {actual.hex()}")
            print(f"  CONFIG{k+1}: {int.from_bytes(actual,'little'):04X} OK",flush=True)
        # Unique success command. No attempt to infer result from normal exit.
        link.cmd(0x0A); entered=False
        print("VERIFIED OK — Nano automatically switched to MONITOR",flush=True)
    finally:
        if entered:
            try: link.cmd(2)
            except Exception:
                print("Abort ACK missing: Nano timeout will hold PIC reset; keep bench loads disconnected.",file=sys.stderr)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("port",help="COM3 or /dev/ttyUSB0")
    p.add_argument("hex",nargs="?",help="PIC16F18346 Intel HEX")
    g=p.add_mutually_exclusive_group()
    g.add_argument("--probe",action="store_true",help="read Device ID only")
    g.add_argument("--verify-only",action="store_true",help="no erase/write")
    p.add_argument("--monitor",action="store_true",help="stay connected and print UART after successful operation")
    a=p.parse_args()
    try:
        if not a.probe and not a.hex:
            p.error("HEX required except --probe")
        flash,config=(None,None) if a.probe else image(a.hex)
        import serial
        port=serial.Serial(port=None,baudrate=57600,timeout=.1,write_timeout=3,
                           rtscts=False,dsrdtr=False,xonxoff=False)
        port.dtr=False; port.rts=False
        port.port=a.port
        with port:
            run(Link(port),flash,config,a.probe,a.verify_only)
            if a.monitor:
                print("UART monitor (Ctrl+C to exit)",flush=True)
                while True:
                    data=port.read(max(1,min(256,port.in_waiting)))
                    if data:
                        sys.stdout.write(data.decode("ascii",errors="replace"));sys.stdout.flush()
        return 0
    except KeyboardInterrupt:
        print("\nStopped.",file=sys.stderr);return 130
    except Exception as exc:
        print(f"ERROR: {exc}",file=sys.stderr);return 1
if __name__=="__main__":
    sys.exit(main())
