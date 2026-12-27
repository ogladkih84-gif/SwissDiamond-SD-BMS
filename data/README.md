# Evidence
The CSVs in scope/ are user-exported Rigol DHO804 records from 2026-12-25, lossless gzip of the supplied exported CSVs (not original 1M scope RAM; stride 5, 200k rows at 80 ns). JSON metadata has device serial and USB VISA resource removed. Channel meanings follow project notes. 4_2 = shunt current trace, 5 = failed startup on old batteries, 6 = successful startup with lab supply in parallel (historical observation, not an instruction to repeat). No high-speed waveform with 2200 uF was supplied. The monitor/ CSV is the user-reported v1.2 RGB log with the capacitor; nominal 250 ms row cadence, not a microsecond trace.

The v121_charge_disconnect_excerpt.csv contains three complete selected samples (1, 32, 33) from the owner's UART log; the last sample 34 was truncated. Owner confirmed successful shutdown.

Full charge and motor sessions 26.12.2026 are stored as lossless gzip (CSV and UART), with their original data preserved. The charge CSV includes 61767 rows and motor CSV 1470 rows. The last user confirmation 27.12 is verbal (no new capture). Data from v1.2.1 cannot validate every v1.2.4 feature.
