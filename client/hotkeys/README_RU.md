# Клиентский модуль клавиш M / Alt

Оригинальный модуль на C для хеш-проверенного SA-MP 0.3.7-R5.
Физическая M и короткое нажатие Alt вызывают `/menu` и `/interact`
через CInput::Send на потоке окна GTA. Ввод команд с клавиатуры не имитируется.

Работает только для сервера в `zs-hotkeys.ini`, который записывает лаунчер
перед запуском. В файле находятся только адреса и порт; токены и пароли туда
не записываются. Диалоги, чат, пауза, переключение окон и повторы клавиш
обрабатываются отдельно. Поддерживаются Unicode-пути к игре.

Метаданные расположения API: BlastHack SAMP-API, MIT,
commit 6d4db99ab41f19d1a6a7c6cd48f5878bd1e14b62, каталог 0.3.7-R5-1.
https://github.com/BlastHackNet/SAMP-API . Полный текст лицензии рядом.
Модуль не содержит бинарных файлов GTA или SA-MP.

Загрузчик: Ultimate ASI Loader v10.1.0, MIT, ThirteenAG,
https://github.com/ThirteenAG/Ultimate-ASI-Loader .
Официальный архив NoPDB x86:
SHA256 260cc5da8486c4857081bc311b87c582e811887d4da4090d2bf789cada7e54f5.
SHA256 извлечённого dinput8.dll:
8ad504e4047ade8e7cd2915930b995830d944e3d4b5e80a70d630cfc990e2d4d.
Лицензии также устанавливаются в `.zs-hotkeys/LICENSES.txt`.

## Сборка

Использован Zig 0.14.1 (x86-windows-gnu). Для Linux x86_64 официальный архив
https://ziglang.org/download/0.14.1/zig-x86_64-linux-0.14.1.tar.xz
SHA256 24aeeec8af16c381934a6cd7d95c807a8cb2cf7df9fa40d359aa884195c4716c.

```
python3 tools/build_hotkeys.py --zig /path/to/zig
```

Результат: launcher/assets/hotkeys/ZS-Keys.asi.
Windows-тест загружает именно этот бинарный модуль и проверяет чистую политику
клавиш через тестовые экспорты без запуска GTA. Оконная интеграция с реальной
GTA дополнительно требует игрового прогона.
