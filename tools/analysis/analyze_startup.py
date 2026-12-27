#!/usr/bin/env python3
"""Reproduce figures and numerical estimates from archived user CSV exports."""
from pathlib import Path
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
root=Path(__file__).resolve().parents[2]
src=root/'data/scope'
fig=root/'docs/figures';fig.mkdir(exist_ok=True)
plt.rcParams.update({'font.family':'DejaVu Sans','font.size':10,'axes.spines.top':False,'axes.spines.right':False,'figure.dpi':160})
def load(name):
    return np.loadtxt(src/(name+'.csv.gz'),delimiter=',',skiprows=1)
a,b,c=(load(n) for n in ('capture_4_2','capture_5','capture_6'))
t=a[:,0];base=np.median(a[(t>-.001)&(t<-.00001),3]);i=(a[:,3]-base)/.005
window=(t>=0)&(t<=200e-6);q=np.trapezoid(i[window],t[window])
peak=float(i.max())
report=[f'capture 4_2: raw max {a[:,3].max():.6f} V, baseline {base:.6f} V, corrected peak {peak:.2f} A, Q(0..200us)={q*1000:.3f} mC, equivalent C at 31.4V={q/31.4*1e6:.1f} uF']
for name,d in [('5',b),('6',c)]:
    dt=np.median(np.diff(d[:,0]));v=d[:,3];co=d[:,1];gate=d[:,2]
    dur=np.sum(v<24.1)*dt*1e6
    edges=np.where(np.diff((co>2.5).astype(int))>0)[0];g=np.where(np.diff((gate>2.5).astype(int))<0)[0]
    report.append(f'capture {name}: pack min={v.min():.3f} V, below 24.1V sampled duration={dur:.2f} us, VDD min={d[:,4].min():.3f} V, CO first rising 2.5V={(d[edges[0]+1,0]*1e6 if len(edges) else None)}, QM1 falling 2.5V={(d[g[0]+1,0]*1e6 if len(g) else None)} us')
(root/'data/scope/metrics.txt').write_text('\n'.join(report)+'\n')
print('\n'.join(report))
f,ax=plt.subplots(figsize=(8.1,3.55),layout='constrained')
m=(t>=-10e-6)&(t<=300e-6)
ax.plot(t[m]*1e6,i[m],color='#006e8d',lw=.8);ax.axhline(0,color='#89949c',lw=.6)
ax.axvspan(0,200,color='#8ad5d5',alpha=.14,label='Окно интегрирования 0–200 мкс')
ax.scatter(t[i.argmax()]*1e6,peak,color='#cd4c37',s=20,zorder=3)
ax.annotate(f'≈{peak:.0f} А (оценка)',xy=(t[i.argmax()]*1e6,peak),xytext=(75,140),arrowprops={'arrowstyle':'->','color':'#cd4c37'},color='#bd412d')
ax.set(xlabel='Время от открытия QM1, мкс',ylabel='I по RS1, А',title='Захват 4_2: пусковой ток (коррекция нуля)')
ax.grid(alpha=.22);ax.legend(loc='upper right',fontsize=8)
f.savefig(fig/'inrush.png',dpi=180);plt.close(f)
f,axes=plt.subplots(2,1,figsize=(8.1,4.7),layout='constrained')
for d,lab,col in [(b,'5: только аккумуляторы','#ca4c36'),(c,'6: с ЛБП (исторический опыт)','#128378')]:
 m=(d[:,0]>=-10e-6)&(d[:,0]<=160e-6)
 axes[0].plot(d[m,0]*1e6,d[m,3],label=lab,color=col,lw=1)
 m=(d[:,0]>=-50e-6)&(d[:,0]<=5.4e-3)
 # downsample only for visual; raw metrics computed from all exported samples
 axes[1].plot(d[m,0][::20]*1e3,d[m,1][::20],label=lab,color=col,lw=1)
axes[0].axhline(24.1,ls='--',color='#687585',lw=1,label='24,1 В — ориентир порога PIC, не PT6605')
axes[0].set(xlabel='Время, мкс',ylabel='U сборки, В',title='Напряжение при открытии QM1')
axes[1].set(xlabel='Время, мс',ylabel='CO, В',title='Реакция входа CO после провала')
for ax in axes:ax.grid(alpha=.22);ax.legend(fontsize=8,loc='best')
f.savefig(fig/'supply_comparison.png',dpi=180);plt.close(f)
d=np.genfromtxt(root/'data/monitor/v12_rgb_cap2200.csv',delimiter=',',names=True)
t=(d['seq']-d['seq'][0])*.25
f,ax=plt.subplots(2,1,figsize=(8.1,4.65),sharex=True,layout='constrained')
ax[0].plot(t,d['PWM_pct'],color='#128378',label='ШИМ');ax[0].step(t,d['PWM_target_pct'],where='post',ls='--',color='#708597',label='Цель');ax[0].set(ylabel='Заполнение, %',title='v1.2 RGB + 2200 мкФ: успешный запуск и режимы');ax[0].legend(loc='lower right',fontsize=8)
ax[1].plot(t,d['pack_mV']/1000,color='#006e8d');ax[1].set(xlabel='Время от первой строки, с (номинально)',ylabel='U сборки, В')
for x in ax:x.grid(alpha=.22)
f.savefig(fig/'monitor_run.png',dpi=180);plt.close(f)
