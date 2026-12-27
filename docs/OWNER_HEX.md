# Происхождение и проверка HEX

В репозитории пять предоставленных владельцем HEX-файлов. Текущая версия — [v1.2.4 RGB Brightness Monitor](../firmware/releases/v1.2.4-brightness/verified_hex/). Файл [SHA256SUMS.txt](../firmware/releases/v1.2.4-brightness/verified_hex/SHA256SUMS.txt) относится только к этому HEX. Контрольные суммы всех пяти образов приведены ниже.

Два имени HEX в [журнале сборки v0.1](../firmware/archive/v0.1/BUILD_CHECK.txt) относятся к старым диагностическим сборкам EXT и LATCH. Эти образы в репозиторий и архив релиза не входят. Их контрольные суммы здесь не перепроверялись.

## 26.12.2026

Первые три — из архива SwissDiamond_BMS_hex.rar; v1.2.1 — отдельный HEX, присланный после подтверждения выключения при снятии ЗУ. Владелец сообщил о компиляции и проверке. Здесь дополнительно проверены записи Intel HEX, контрольные суммы, адреса и четыре CONFIG собственным парсером bms_prog.py. Не является повторной аппаратной проверкой или доказательством соответствия конкретной сборке исходников.

| Файл | CONFIG1/2/3/4 | SHA-256 |
|---|---|---|
| BMS_v11_MONITOR_main.hex | 178C/3DFD/3FFF/3FFF | 7330d623118749717dc76a4b8353af07990fadcc626a87041c972b20cbe0a95b |
| BMS_v12_MONITOR_main.hex | 178C/3DFD/3FFF/3FFF | e733b1c2db473d93f4592fb3ec62e8507ece86623955d28aaf5ff842e98cc7e7 |
| BMS_v12_RGB_MONITOR_main.hex | 178C/3DFD/3FFF/3FFF | fd599b350b4d4329e09908bac113a132ed0aedfb9f8facca81dec2cec34129f8 |
| BMS_v121_RGB_MONITOR_main.hex | 178C/3DFD/3FFF/3FFF | 2197cccbc5f18cd2e19d71bc7ca3495ec343ad6143426302e8a1c69ff7284441 |

## 27.12.2026
Current v1.2.4 is confirmed working by the owner; the subsequently supplied compiled HEX is now included unchanged (only the filename suffix "(1)" was removed). v1.2.2/1.2.3 remain source-only.

| File | CONFIG1/2/3/4 | SHA-256 |
|---|---|---|
| BMS_v124_RGB_BRIGHTNESS_MONITOR_main.hex | 178C/3DFD/3FFF/3FFF | 39a242beb1d88028877f5acd5fc1a4f52ddfb46e618fafb95ac6642b67f04bdf |

Verified offline using bms_prog.image: Intel HEX checksum/record length/EOF, permitted address range, 14-bit words, complete configuration, LVP enabled and CP/CPD off. Embedded banner: SD_BMS,v1.2.4,RGB_BRIGHTNESS_MONITOR,PWM_FIRST_150MS,FVR2048_RS. Non-erased program words: 13261 of 16384 (80.94%), highest occupied word address 0x3824. This is not a compiler-reported memory usage figure. No additional readback from the actual PIC, independent recompilation, or full protection qualification performed. Exact compiler/build settings for this file were not independently established.
