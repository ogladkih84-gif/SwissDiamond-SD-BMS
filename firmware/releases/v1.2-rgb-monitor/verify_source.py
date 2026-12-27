# Source-level verification; does not disassemble target machine code.
from pathlib import Path
import re
here=Path(__file__).parent
b=(here/'BMS_v12_RGB_MONITOR_main.c').read_text(encoding='utf-8')
for n in range(8):
    frame=b.split(f'static void rgb_frame_{n}(void)')[1].split('}')[0]
    bits=re.findall(r'RGB_BIT([01])\(\)',frame)
    assert len(bits)==24
    channels=[int(''.join(bits[i:i+8]),2) for i in range(0,24,8)]
    assert max(channels)<=20
    print(n, 'GRB', channels)
for bit,h in [(0,3),(1,7)]:
    line=next(l for l in b.splitlines() if l.startswith(f'#define RGB_BIT{bit}()'))
    seq=re.findall(r'RGB_(HIGH|LOW|NOP)\(\)',line)
    assert len(seq)==10 and seq.index('LOW')==h and seq[0]=='HIGH'
    print('bit',bit,'high',h*.125,'us low',(10-h)*.125,'us')
v12=here.parent/'v1.2-monitor'/'BMS_v12_MONITOR_main.c'
if v12.is_file():
    a=v12.read_text(encoding='utf-8')
    assert a[a.index('enum { IDLE'):a.index('#ifndef BMS_HOST_TEST')]==b[b.index('enum { IDLE'):b.index('/* RGB показывает')]
    def strip(s):return re.sub(r'\s+','',re.sub(r'/\*.*?\*/','',s,flags=re.S))
    orig=a[a.index('static void gpio_init'):a.index('/* Неблокирующая телеметрия')]
    mod=b[b.index('static void gpio_init'):b.index('/* RC4 (pin 6)')]
    assert strip(orig)==strip(mod)
    print('PASS: unchanged original v1.2 state machine and target GPIO, ADC, PWM, UART, apply (comments excluded).')
print('PASS: 24 bits per frame, source bit timings 10 cycles/bit.')
