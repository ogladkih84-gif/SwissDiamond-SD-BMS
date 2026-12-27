# Лицензии проекта Swiss Diamond BMS

[English](#english) · [MIT для кода проекта](LICENSE) · [CC BY 4.0 для документации и схем](LICENSE-CC-BY-4.0.txt) · [MIT для a-p-prog](programmer/LICENSE_a-p-prog.md)

## Собственный код

**Copyright (c) 2026 Swiss Diamond BMS project**

[Лицензия MIT](LICENSE) распространяется на собственные исходники прошивок, заголовочные файлы, тесты, скрипты сборки, утилиты анализа и мониторинга, а также на собственные дополнения к программатору. Это код проекта в каталогах [firmware](firmware/), [tools](tools/) и [programmer](programmer/).

При распространении копий или существенных частей кода сохраняйте уведомление об авторских правах и текст разрешения MIT. Полный текст с отказом от гарантий находится в файле [LICENSE](LICENSE).

## Программатор a-p-prog

**Copyright (c) 2015 Jaromir Sukuba**

Исходный проект [a-p-prog](https://github.com/jaromir-sukuba/a-p-prog) сохраняет [свою лицензию MIT](programmer/LICENSE_a-p-prog.md). Она относится к исходным файлам в [programmer/legacy](programmer/legacy/) и заимствованным операциям ICSP в [Nano v2](programmer/nano_v2/), [Nano v2.1](programmer/nano_v2.1/) и [bms_prog.py](programmer/bms_prog.py). При распространении программатора с доработками проекта приложите оба уведомления MIT и сохраните указание авторства в исходниках.

## Документация и схемы

**© 2026 Swiss Diamond BMS project**

Собственные тексты проекта, инструкции, отчёты, иллюстрации и восстановленные электрические схемы распространяются по [Creative Commons Attribution 4.0 International (CC BY 4.0)](https://creativecommons.org/licenses/by/4.0/). Это включает авторские материалы в README, [отчётах](docs/), [схемах](hardware/) и руководствах к прошивкам и инструментам.

Материалы можно копировать и перерабатывать, в том числе в коммерческих целях. При распространении укажите автора, сохраните предоставленные уведомления, дайте ссылки на лицензию и, если возможно, на источник. Отметьте внесённые изменения и сохраните сведения о предыдущих изменениях. Не создавайте впечатления, что автор одобряет вашу версию.

Пример указания авторства для неизменённого отчёта

> [Swiss Diamond SD-SVC 002 G — итоговый технический отчёт](docs/REPORT_RU.md), © 2026 Swiss Diamond BMS project, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

Полный текст лицензии доступен [в архиве](LICENSE-CC-BY-4.0.txt) и [на сайте Creative Commons](https://creativecommons.org/licenses/by/4.0/legalcode.en).

## Другие материалы

- Для готовых HEX-файлов, исходных журналов измерений и осциллограмм этот документ не устанавливает отдельную лицензию. Происхождение файлов описано в [сведениях о HEX](docs/OWNER_HEX.md) и [описании измерений](data/README.md).
- Сторонние библиотеки, инструменты и документы по внешним ссылкам сохраняют собственные условия. Названия марок и моделей служат для идентификации устройства.
- Сведения о выборе лицензий в датированных PDF и исторических отчётах отражают состояние на дату их создания. Действующие условия приведены в этом файле и включены в обновлённый архив `SwissDiamond-SD-BMS-v1.2.4.zip`.

## English

| Material | Terms |
| --- | --- |
| Original source code and scripts | Copyright (c) 2026 Swiss Diamond BMS project. The [MIT License](LICENSE) covers original firmware sources, headers, tests, build scripts, analysis and monitoring tools, and project contributions to the programmer. Include the copyright and permission notices with copies or substantial portions of the software. |
| a-p-prog | Copyright (c) 2015 Jaromir Sukuba. The [upstream MIT notice](programmer/LICENSE_a-p-prog.md) covers the original legacy files and the ICSP code derived from [a-p-prog](https://github.com/jaromir-sukuba/a-p-prog). Keep both MIT notices when distributing the modified programmer. |
| Original documentation and schematics | © 2026 Swiss Diamond BMS project. Original text, guides, reports, illustrations and reconstructed schematics are licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Credit the project, retain supplied notices, link to the license and the source where practicable, and identify changes. See the [full license](LICENSE-CC-BY-4.0.txt). |
| Supplied HEX files and raw measurements | This document assigns no separate license to the supplied binaries, logs or oscilloscope captures. Third-party materials retain their own terms. |

The dated PDFs and historical reports predate this licensing update. The attached `SwissDiamond-SD-BMS-v1.2.4.zip` contains the current notices and license texts.
