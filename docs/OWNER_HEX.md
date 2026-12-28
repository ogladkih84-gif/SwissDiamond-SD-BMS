# Проверка прошивок PIC16F18346

Три файла в `verified_hex/` получены от владельца. Сравните результат `Get-FileHash -Algorithm SHA256 -LiteralPath 'путь_к_файлу.hex'` с соответствующей строкой.

| Прошивка | SHA-256 |
| --- | --- |
| [v1.2.4 · RGB на RC6](../firmware/releases/v1.2.4-brightness/verified_hex/BMS_v124_RGB_BRIGHTNESS_MONITOR_main.hex) | `39a242beb1d88028877f5acd5fc1a4f52ddfb46e618fafb95ac6642b67f04bdf` |
| [v1.2.1 · RGB на RC4](../firmware/releases/v1.2.1-rgb-monitor/verified_hex/BMS_v121_RGB_MONITOR_main.hex) | `2197cccbc5f18cd2e19d71bc7ca3495ec343ad6143426302e8a1c69ff7284441` |
| [v1.2 · без RGB](../firmware/releases/v1.2-monitor/verified_hex/BMS_v12_MONITOR_main.hex) | `e733b1c2db473d93f4592fb3ec62e8507ece86623955d28aaf5ff842e98cc7e7` |

[SHA256SUMS.txt](../firmware/releases/v1.2.4-brightness/verified_hex/SHA256SUMS.txt) из релиза относится только к v1.2.4.

## Результаты проверки

- Штатный `build.bat` без аргументов воспроизвёл каждый HEX побайтно (Windows, XC8 v3.10, PIC16F1xxxx_DFP 1.29.444, `-O1`). Профиль `bench` сокращает таймер зарядки до 300 с и предназначен только для стенда.
- [Парсер программатора](../programmer/bms_prog.py) проверил записи Intel HEX, адреса и четыре слова CONFIG. Во всех трёх версиях они равны `178C/3DFD/3FFF/3FFF`. Строки версий совпали с исходниками.
- В каталогах версий сохранены тесты `test_*.c` для логики пуска и защит. Для v1.2.1 и v1.2.4 также есть тесты отключения зарядки и RGB, для v1.2.4 — яркости и красного индикатора.

Владелец подтвердил выключение после снятия зарядки на v1.2.1 и работу собранного пылесоса на v1.2.4. Содержимое PIC при этой проверке не считывалось. Испытания новой батареи и всех каналов защиты ещё предстоят.
