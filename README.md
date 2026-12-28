# Swiss Diamond SD-SVC 002 G — BMS

Независимый проект восстановления платы пылесоса на **PIC16F18346** вместо KF8V204. Проект не связан с производителем. [English](#english)

Для скачивания комплекта с тремя прошивками и лицензиями выберите **`SwissDiamond-SD-BMS-v1.2.4.zip`** в релизе v1.2.4. Автоматические архивы GitHub «Source code» соответствуют исходному тегу и содержат ранние варианты прошивки.

> [!WARNING]
> **До эксплуатации проверьте сборку и защиту всех восьми ячеек.** Испытания с новыми аккумуляторами ещё предстоят. Старую сборку с перегревом и разбалансировкой нельзя заряжать или использовать. См. [план проверки](docs/REPORT_RU.md#проверка-аккумулятора).

## Выбор прошивки

Выбирайте версию по разводке платы. Во всех трёх вариантах UART TX занимает RB4 (вывод 13).

| Версия и инструкция | Индикация | Отличия | Готовый HEX |
| --- | --- | --- | --- |
| [**v1.2.4**](firmware/releases/v1.2.4-brightness/README_RU.txt) | RGB в ручке на RC6 (8), красный LED на RC4 (6) | Основная версия. Яркость в EEPROM, ШИМ 40/60/80/100 % | [v1.2.4](firmware/releases/v1.2.4-brightness/verified_hex/BMS_v124_RGB_BRIGHTNESS_MONITOR_main.hex) |
| [v1.2.1](firmware/releases/v1.2.1-rgb-monitor/README_RU.txt) | RGB на RC4 (6) | После снятия зарядки переходит в OFF | [v1.2.1](firmware/releases/v1.2.1-rgb-monitor/verified_hex/BMS_v121_RGB_MONITOR_main.hex) |
| [v1.2](firmware/releases/v1.2-monitor/README_RU.txt) | Без адресного RGB | После снятия зарядки остаётся в IDLE | [v1.2](firmware/releases/v1.2-monitor/verified_hex/BMS_v12_MONITOR_main.hex) |

Владелец подтвердил работу собранного пылесоса с v1.2.4. Перед записью сверьте [SHA-256 выбранного HEX](docs/OWNER_HEX.md). Для самостоятельной сборки используйте `build.bat` в папке версии (Windows, XC8 v3.10, PIC16F1xxxx_DFP).

## Программирование по ICSP

**Отключите двигатель и зарядное устройство.** Изолируйте линии PGC/PGD от силовых цепей по [инструкции программатора](programmer/README_RU.txt).

- **От исправной батареи.** Владелец проверил программирование этой платы с подключённой батареей. Перед запуском записи нажмите кнопку включения пылесоса **«Пуск» и держите её до сообщения `VERIFIED OK`**. Во время прошивки самоподхват отключается. Если отпустить кнопку раньше, контроллер потеряет питание.
- **От стендового источника.** Отключите батарею и подайте на PIC стабилизированные +5 В. Не подключайте внешний источник +5 В одновременно с батареей.

## Документация и инструменты

Отчёт от 27.12.2026 фиксирует состояние проекта на дату измерений. Актуальные сведения о питании при прошивке приведены [выше](#программирование-по-icsp), о составе комплекта — в [таблице версий](#выбор-прошивки), о лицензиях — в [LICENSES.md](LICENSES.md).

- [Карта выводов и проверки](docs/REPORT_RU.md) · [Технический отчёт со схемой на стр. 9](docs/SwissDiamond_SD_Final_Report_2026-12-27_RU.pdf#page=9) · [Схема Rev.4](hardware/SwissDiamond_BMS_Schematic_Rev4_2026-12-23.pdf)
- [Программатор Arduino Nano v2](programmer/README_RU.txt) · [UART-монитор и графики](tools/monitor/README_RU.md)

## English

Independent PIC16F18346 repair project. Choose **v1.2.4** for handle RGB on RC6, **v1.2.1** for RGB on RC4 or **v1.2** for boards without addressable RGB. The last variant stays in IDLE when the charger is disconnected.

Download **`SwissDiamond-SD-BMS-v1.2.4.zip`** from the v1.2.4 release for the three builds and their documentation and license files. GitHub’s automatic source archives reflect the original tag. This README and [LICENSES.md](LICENSES.md) update the programming and licensing information in the dated report.

> [!WARNING]
> Verify the pack, charger and all eight protection channels before use. Testing with new cells is pending. Do not charge or use the old, overheated and unbalanced pack.

**Before ICSP, disconnect the motor and charger** and isolate PGC/PGD from the power stages. The owner successfully programmed this board with the battery connected. When using a healthy pack, press the vacuum’s power button before starting the write command and **hold it until `VERIFIED OK` appears**. The power latch drops during programming, so releasing the button early cuts power to the PIC. For bench operation, disconnect the battery before supplying regulated 5 V to the PIC.

## Лицензии / Licenses

[Код / Code — MIT](LICENSE) · [Документация и схемы / Documentation and schematics — CC BY 4.0](LICENSE-CC-BY-4.0.txt) · [a-p-prog © 2015 Jaromir Sukuba — MIT](programmer/LICENSE_a-p-prog.md) · [Подробнее / Terms](LICENSES.md)
