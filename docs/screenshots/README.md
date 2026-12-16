# Снимки BookCatalog

Это снимки отрисованного интерфейса BookCatalog, сделанные при первой проверке ЛР18, до добавления поиска по ISBN. Использованы те же исходники окна, модели, SQLite и Qt-ресурсы, что в Release; отдельная точка входа для съёмки изолирует тестовую базу и настройки.

- [Windows: каталог](BookCatalog-LR18-Windows.png), [поиск «Булгаков»](BookCatalog-LR18-Windows-search.png). Windows 10 22H2, Qt 6.12.0, нативный Qt-плагин `windows`, отдельный рабочий стол.
- [Ubuntu: каталог](BookCatalog-LR18-Ubuntu.png), [поиск «Булгаков»](BookCatalog-LR18-Ubuntu-search.png). Ubuntu 24.04.5 LTS в WSL2, Qt 6.4.2, Qt `offscreen`. Отдельно проверен запуск установленного исполняемого файла Linux ELF x86-64.
