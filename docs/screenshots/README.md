# Снимки BookCatalog

## Каталог и локальный поиск: сборка до ISBN

Это снимки отрисованного интерфейса BookCatalog, сделанные при первой проверке ЛР18, до добавления поиска по ISBN. Использованы те же исходники окна, модели, SQLite и Qt-ресурсы, что в Release; отдельная точка входа для съёмки изолирует тестовую базу и настройки.

- [Windows: каталог](BookCatalog-LR18-Windows.png), [поиск «Булгаков»](BookCatalog-LR18-Windows-search.png). Windows 10 22H2, Qt 6.12.0, нативный Qt-плагин `windows`, отдельный рабочий стол.
- [Ubuntu: каталог](BookCatalog-LR18-Ubuntu.png), [поиск «Булгаков»](BookCatalog-LR18-Ubuntu-search.png). Ubuntu 24.04.5 LTS в WSL2, Qt 6.4.2, Qt `offscreen`. Отдельно проверен запуск установленного исполняемого файла Linux ELF x86-64.

## Поиск только по ISBN: `20f64a8`

- [Windows: результат поиска по ISBN](BookCatalog-LR18-Windows-ISBN.png). В изолированной Qt-форме реальный HTTPS-запрос подставил *Pride and Prejudice* и *Jane Austen*. Снимок сделан до сохранения книги.
- [Ubuntu: проверка ISBN в форме](BookCatalog-LR18-Ubuntu-ISBN.png). Интерфейс отрисован Qt 6.4.2 через `offscreen`; номер `123` отклонён до запроса. Это не снимок видимого окна WSLg и не проверка HTTPS на Linux.

## Поиск по названию и автору: `ec01ddf`

- [Windows: совпадения по автору George Orwell](BookCatalog-LR18-Windows-OpenLibrary-results.png). В отрисованной Qt-форме показан реальный ответ Open Library: из восьми строк вручную выбрана *Animal Farm*.
- [Windows: выбранная книга в форме](BookCatalog-LR18-Windows-OpenLibrary-form.png). Название и автор перенесены в поля после нажатия «Подставить», книга ещё не сохранена. Оба снимка сделаны в изолированном Windows-прогоне Qt `offscreen`.
- [Ubuntu: запрос по названию Dune](BookCatalog-LR18-Ubuntu-OpenLibrary-title.png) и [запрос по автору Jane Austen](BookCatalog-LR18-Ubuntu-OpenLibrary-author.png). Формы отрисованы Qt 6.4.2 через `offscreen`: видно ввод одного поля при пустом втором. Это не снимки видимого окна WSLg и не результаты HTTPS-запроса.
