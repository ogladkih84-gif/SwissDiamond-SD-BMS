Arduino Nano Auto v2 · PIC16F18346

Подключайте только к изолированному стенду. Отключите батарею, двигатель
и зарядное устройство. Изолируйте цепи PGC/PGD от силовых нагрузок.
На описанной плате для ICSP снимался R35. Перед эксплуатацией восстановите
штатную цепь. При ошибке записи оставьте силовые нагрузки отключёнными.

ПОДКЛЮЧЕНИЕ
Загрузите nano_v2/Nano_PIC_Auto/Nano_PIC_Auto.ino из каталога programmer
в Arduino Nano (ATmega328P, 5 В, 16 МГц). Nano питается от USB.
На PIC подайте отдельные стабилизированные 5 В. Соедините общий провод.
Не объединяйте выходы источников +5 В и не подавайте сигналы на плату
без питания. Последовательные резисторы не дают гальванической развязки.

Nano  →  PIC16F18346
A0    →  470 Ом → 18 / RA1 / PGC
A1    →  470 Ом → 19 / RA0 / PGD
A3    →  470 Ом → 4 / RA3 / MCLR с подтяжкой 10 кОм к VDD
D2    ←  470 Ом ← 13 / RB4 / UART TX
GND   —  20 / VSS

ПРОВЕРКА И ЗАПИСЬ
Закройте терминал и UART-монитор. В PowerShell из корня проекта замените
COM3 на порт своего Nano. Пример для v1.2.4 с RGB на RC6.

py -3 -m pip install -r requirements.txt
py -3 programmer/bms_prog.py COM3 --probe
$hex = 'firmware/releases/v1.2.4-brightness/verified_hex/BMS_v124_RGB_BRIGHTNESS_MONITOR_main.hex'
Get-FileHash -Algorithm SHA256 -LiteralPath $hex

Проверьте ID 30A5 и сумму из docs/OWNER_HEX.md. Для сравнения без записи
используйте команду с --verify-only.

py -3 programmer/bms_prog.py COM3 $hex --verify-only

Следующая команда стирает и записывает память PIC, затем сверяет FLASH
и CONFIG1–4. Выполняйте её только при необходимости перепрошивки.

py -3 programmer/bms_prog.py COM3 $hex --monitor

При успехе появится VERIFIED OK, Nano перейдёт в MONITOR. Для выхода
нажмите Ctrl+C. При сбое не подключайте силовые цепи до устранения ошибки.
Открытие COM-порта может перезапустить Nano через DTR.

Вход UART на D2 принимает 9600 8N1. USB работает на 57600 8N1.
Для проверки протокола без платы запустите py -3 -B programmer/test_bms_prog.py.
Операции ICSP основаны на a-p-prog © 2015 Jaromir Sukuba, MIT.
См. programmer/LICENSE_a-p-prog.md.
