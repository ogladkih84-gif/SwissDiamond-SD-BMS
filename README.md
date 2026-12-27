# Swiss Diamond SD-SVC 002 G — BMS restoration
Reverse-engineered repair documentation, 2026-12-27. Not affiliated with the manufacturer.

**Current owner-reported working version:** v1.2.4 RGB BRIGHTNESS MONITOR. Vacuum reassembled and works; old battery runtime ~5 minutes, replacement cells ordered. This is completion of the electronics repair, not battery qualification. Do not use the degraded pack for further routine operation or charging until replaced and checked.

- [Final report (Russian PDF)](docs/SwissDiamond_SD_Final_Report_2026-12-27_RU.pdf) / [editable Markdown](docs/REPORT_RU.md)
- The [final report](docs/SwissDiamond_SD_Final_Report_2026-12-27_RU.pdf#page=9) includes the owner's schematic on page 9 and review notes on page 6. The KiCad netlist has not been verified.
- [Current firmware and instructions](firmware/releases/v1.2.4-brightness/README_RU.txt); [binary provenance](docs/OWNER_HEX.md).
- [Programmer Nano v2](programmer/README_RU.txt) / [logger v2.1](tools/monitor/README_RU.md) / [measurements](data/README.md).
- Previous releases and experimental v1.3 are retained for history only.

Build v1.2.4 for PIC16F18346 with local XC8 and [build.bat](firmware/releases/v1.2.4-brightness/build.bat). The owner supplied the compiled [v1.2.4 HEX](firmware/releases/v1.2.4-brightness/verified_hex/). Offline checks covered Intel HEX format, addresses, configuration and the embedded version string. The owner confirmed appliance operation. Independent device readback and exact XC8 build settings are unavailable. Historical HEX files are included with their checksums.
Programming must be done with motor, battery and charger disconnected and safe ICSP isolation. Verify Device ID and FLASH/CONFIG before use. Cell-level protection, correct charger CC/CV, and new-pack validation are required. No certified BMS claims.

Keep this repository private until the author chooses publication terms for the firmware, schematics and documentation. See [licensing](LICENSES.md).
