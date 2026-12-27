# Swiss Diamond SD-SVC 002 G — BMS

[English](#english) · [Прошивка v1.2.4](firmware/releases/v1.2.4-brightness/) · [Технический отчёт](docs/SwissDiamond_SD_Final_Report_2026-12-27_RU.pdf) · [Лицензии](LICENSES.md)

Независимый проект восстановления платы управления аккумулятором пылесоса Swiss Diamond SD-SVC 002 G. Вместо штатного KF8V204 на плате установлен **PIC16F18346**. Проект не связан с производителем.

> [!WARNING]
> **До эксплуатации проверьте аккумуляторную сборку и все каналы защиты.** Испытания с новыми аккумуляторами ещё предстоят. Старую сборку с перегревом и разбалансировкой нельзя заряжать или использовать.
>
> Перед штатной зарядкой и работой поручите специалисту проверить состояние и баланс восьми ячеек, совместимость зарядного устройства и защиту от перегрева, сверхтока и короткого замыкания. Для каждой ячейки отдельно проверьте срабатывание защиты от перезаряда и глубокого разряда (CO и DO).
>
> Аварийные режимы проверяйте на защищённом стенде с имитатором ячеек. Не создавайте аварийные условия на реальных аккумуляторах.

## Что проверено

Владелец подтвердил, что собранный пылесос работает с **v1.2.4 RGB Brightness Monitor**. На старой сборке время работы составляло около пяти минут. Проверка всех восьми каналов защиты и испытания новой сборки под нагрузкой не завершены. Сертификация BMS не заявлена.

Прошивка поддерживает плавный пуск, четыре ступени ШИМ двигателя (40, 60, 80 и 100 %), управление щёткой и передачу данных по UART в формате CSV. Яркость RGB-индикатора на ручке можно менять и сохранять в EEPROM. Цвет отражает диапазон напряжения батареи.

См. [план испытаний новой сборки в разделе 7 отчёта](docs/REPORT_RU.md#после-получения-новых-аккумуляторов) и [рекомендации CPSC по безопасности аккумуляторов](https://www.cpsc.gov/Regulations-Laws--Standards/Voluntary-Standards/Topics/Batteries).

## Файлы проекта

| Материал | Где найти |
| --- | --- |
| Версия v1.2.4 | [Инструкция](firmware/releases/v1.2.4-brightness/README_RU.txt) · [HEX](firmware/releases/v1.2.4-brightness/verified_hex/BMS_v124_RGB_BRIGHTNESS_MONITOR_main.hex) · [SHA-256](firmware/releases/v1.2.4-brightness/verified_hex/SHA256SUMS.txt) |
| Проверки и ограничения | [Результаты тестов](firmware/releases/v1.2.4-brightness/TEST_RESULTS.txt) · [Происхождение HEX](docs/OWNER_HEX.md) · [Сводка проверок](docs/VALIDATION.txt) |
| Отчёт и схема | [PDF](docs/SwissDiamond_SD_Final_Report_2026-12-27_RU.pdf) · [Markdown](docs/REPORT_RU.md) · [Схема на стр. 9](docs/SwissDiamond_SD_Final_Report_2026-12-27_RU.pdf#page=9) |
| Инструменты и измерения | [Программатор Nano](programmer/README_RU.txt) · [UART-монитор](tools/monitor/README_RU.md) · [Записи и осциллограммы](data/README.md) |

На схеме ещё указан штатный контроллер. Сверяйте выводы PIC с таблицей на стр. 2 отчёта и замечаниями на стр. 6. Список соединений KiCad не проверен. Предыдущие версии и их инструкции сохранены для истории. В экспериментальной [v1.3](firmware/experimental/README.md) двигатель не запустился.

Для проверки HEX сравните SHA-256 файла с записью в `SHA256SUMS.txt` из того же каталога. В PowerShell из корня проекта выполните

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath 'firmware/releases/v1.2.4-brightness/verified_hex/BMS_v124_RGB_BRIGHTNESS_MONITOR_main.hex'
```

## Сборка и программирование

[Сценарий сборки](firmware/releases/v1.2.4-brightness/build.bat) рассчитан на Windows, XC8 v3.10 и пакет устройств PIC16F1xxxx_DFP. Для предоставленного владельцем HEX проверены структура Intel HEX, адреса, конфигурация и строка версии. Точные параметры исходной сборки неизвестны. Независимую пересборку и чтение прошивки с PIC не проводили.

Перед программированием отключите батарею, двигатель и зарядное устройство. Обеспечьте безопасную изоляцию цепей ICSP. Сверьте Device ID, а после записи проверьте FLASH и CONFIG.

## Лицензии

- Собственный код, тесты и скрипты — [MIT](LICENSE), © 2026 Swiss Diamond BMS project.
- Авторская документация, иллюстрации и схемы — [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), © 2026 Swiss Diamond BMS project.
- Заимствования из [a-p-prog](https://github.com/jaromir-sukuba/a-p-prog) — [исходная лицензия MIT](programmer/LICENSE_a-p-prog.md), © 2015 Jaromir Sukuba.

См. [область действия лицензий и пример указания авторства](LICENSES.md). В релизе v1.2.4 используйте приложенный архив `SwissDiamond-SD-BMS-v1.2.4.zip` с лицензиями. Автоматические архивы GitHub «Source code» соответствуют исходному тегу прошивки до обновления документации.

## English

This independent repair project covers the battery management board of the Swiss Diamond SD-SVC 002 G vacuum cleaner. The repaired board uses a **PIC16F18346** in place of the original KF8V204. The project is unaffiliated with the manufacturer.

> [!WARNING]
> **Verify the battery pack and all protection channels before use. Testing with new cells is pending.** Do not use or charge the old pack, which showed overheating and cell imbalance.
>
> Before routine charging or operation, have a qualified technician check all eight cells, cell balance, charger compatibility, and thermal, overcurrent and short-circuit protection. Verify overcharge and overdischarge protection (CO and DO) for each cell.
>
> Use a protected test bench with a cell simulator for fault testing. Never induce faults on live cells.

The owner confirmed operation with [v1.2.4 RGB Brightness Monitor](firmware/releases/v1.2.4-brightness/). Features include soft start, four PWM settings, brush control, adjustable RGB brightness stored in EEPROM and UART telemetry in CSV format. Full protection testing and validation under load with new cells remain outstanding. The project makes no BMS certification claim.

The [owner-supplied HEX and checksum](firmware/releases/v1.2.4-brightness/verified_hex/) accompany the [source and build script](firmware/releases/v1.2.4-brightness/). [Offline checks](docs/OWNER_HEX.md) covered the file format, addresses, configuration and version string. An independent rebuild and device readback are still pending. Disconnect the battery, motor and charger and isolate the ICSP lines before programming. Verify the device ID, flash memory and configuration. The [Russian report](docs/SwissDiamond_SD_Final_Report_2026-12-27_RU.pdf) maps the PIC pins on page 2 and reviews the schematic on page 6. The drawing is on page 9.

Original code, tests and scripts use the [MIT License](LICENSE). Original documentation, illustrations and schematics are licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The [original a-p-prog MIT notice](programmer/LICENSE_a-p-prog.md) credits Jaromir Sukuba. See [licensing by material](LICENSES.md#english).

The attached `SwissDiamond-SD-BMS-v1.2.4.zip` includes the updated licenses. GitHub's automatic source archives reflect the original firmware tag, which predates the documentation update.

See the [CPSC battery safety guidance](https://www.cpsc.gov/Regulations-Laws--Standards/Voluntary-Standards/Topics/Batteries).
