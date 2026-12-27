"""Offline protocol simulation: no physical PIC or Nano is accessed."""
import contextlib
import io
import unittest
from pathlib import Path
from bms_prog import Link, run, image, FLASH_SIZE, CONFIG_ADDR, ID

class Sim(Link):
    def __init__(self, flash, config, corrupt=None, wrong_id=False):
        self.expected=flash; self.expected_cfg=config; self.corrupt=corrupt
        self.id=ID^1 if wrong_id else ID
        self.flash=bytearray(b'\xff\x3f'*(FLASH_SIZE//2))
        self.config=bytearray(b'\xff\x3f'*4)
        self.pointer=0; self.active=False; self.mode='monitor'
        self.ops=[]; self.aborted=False; self.verified=False
    def ready(self): self.mode='programmer'
    def cmd(self,code,payload=b'',n=0):
        self.ops.append(code)
        if code==1: self.active=True
        elif code==2: self.aborted=True; self.active=False
        elif code in (10,11):
            self.verified=(code==10); self.mode='monitor'; self.active=False
        elif code==9: self.pointer=0
        elif code==4: self.pointer=0x8000
        elif code==5: self.pointer+=payload[0]
        elif code==7:
            self.flash[:]=b'\xff\x3f'*(FLASH_SIZE//2)
            self.config[:]=b'\xff\x3f'*4
        elif code==8:
            count,slow=payload[:2]; data=payload[2:]
            assert count==len(data)
            if self.pointer<0x4000:
                i=self.pointer*2; self.flash[i:i+count]=data
            else:
                i=(self.pointer-0x8007)*2; self.config[i:i+count]=data
            self.pointer+=count//2
        elif code==6:
            count=payload[0]*2
            assert n==count
            if self.pointer==0x8006:
                result=self.id.to_bytes(2,'little')+self.config[:count-2]
            elif self.pointer<0x4000:
                i=self.pointer*2;result=bytes(self.flash[i:i+count])
                if self.corrupt=='flash' and self.pointer==0:
                    result=bytes([result[0]^1])+result[1:]
            else:
                i=(self.pointer-0x8007)*2;result=bytes(self.config[i:i+count])
                if self.corrupt=='config4' and self.pointer==0x800A:
                    result=bytes([result[0]^1])+result[1:]
            self.pointer+=count//2
            return result
        return b''
class Tests(unittest.TestCase):
    def setUp(self):
        self.flash=b'\x12\x34'+b'\xff\x3f'*(FLASH_SIZE//2-1)
        self.config=bytes.fromhex('8c17fd3dff3fff3f')
    def execute(self,sim,**kw):
        with contextlib.redirect_stdout(io.StringIO()):
            run(sim,self.flash,self.config,**kw)
    def test_program_success(self):
        sim=Sim(self.flash,self.config); self.execute(sim)
        self.assertEqual(sim.flash,self.flash);self.assertEqual(sim.config,self.config)
        self.assertTrue(sim.verified);self.assertEqual(sim.mode,'monitor')
    def test_flash_mismatch(self):
        sim=Sim(self.flash,self.config,corrupt='flash')
        with self.assertRaises(RuntimeError): self.execute(sim)
        self.assertTrue(sim.aborted);self.assertFalse(sim.verified);self.assertNotIn(10,sim.ops)
    def test_config4_mismatch(self):
        sim=Sim(self.flash,self.config,corrupt='config4')
        with self.assertRaises(RuntimeError): self.execute(sim)
        self.assertTrue(sim.aborted);self.assertNotIn(10,sim.ops)
    def test_wrong_id_no_erase(self):
        sim=Sim(self.flash,self.config,wrong_id=True)
        with self.assertRaises(RuntimeError): self.execute(sim)
        self.assertNotIn(7,sim.ops);self.assertTrue(sim.aborted)
    def test_probe_no_write(self):
        sim=Sim(self.flash,self.config); self.execute(sim,probe=True)
        self.assertNotIn(7,sim.ops);self.assertNotIn(8,sim.ops)
        self.assertEqual(sim.mode,'monitor');self.assertFalse(sim.verified)
    def test_verify_only(self):
        sim=Sim(self.flash,self.config);sim.flash[:]=self.flash;sim.config[:]=self.config
        self.execute(sim,verify_only=True)
        self.assertNotIn(7,sim.ops);self.assertNotIn(8,sim.ops);self.assertTrue(sim.verified)
if __name__=='__main__': unittest.main()
