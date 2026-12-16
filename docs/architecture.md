# Архитектура BookCatalog

Описание соответствует коду ЛР18 в ветке `lab-stages`. Исходная точка этой работы: ЛР17 (`2fb1d4a`). Проект представляет собой настольное Qt Widgets-приложение с локальной базой SQLite. Отдельных сервера, ORM и сетевого хранилища каталога нет.

## Компоненты

```mermaid
flowchart LR
    APP["main.cpp: QApplication"] --> MW["MainWindow: действия и диалоги"]
    APP --> LOG["cataloglog: обработчик сообщений Qt"]
    MW --> VIEW["QTableView"]
    VIEW --> PROXY["CatalogFilter: строка поиска и жанр"]
    PROXY --> MODEL["QSqlTableModel"]
    MW -- "Подготовленные QSqlQuery" --> DB[("catalog.sqlite: books")]
    MODEL -- "Чтение" --> DB
    MODEL -- "Сигналы модели" --> CHART["GenreChart / QPainter"]
    MW --> SYNC["catalogsync: QUdpSocket"]
    SYNC --> PEER["Другой экземпляр BookCatalog"]
    SYNC -- "Проверенные новые записи" --> MW
    MW --> WEATHER["catalogweather: QNetworkAccessManager"]
    WEATHER --> HTTP["Open-Meteo: геокодирование и прогноз"]
    WEATHER --> CACHE["weather-cache.json"]
    MW --> PLAT["catalogplatform: уведомления и пути"]
    PLAT --> WIN["Windows: QSystemTrayIcon"]
    PLAT --> LINUX["Linux: session D-Bus"]
    MW --> SETTINGS["QSettings: тема и геометрия"]
    LOG --> LOGFILE["log.txt"]
```

Стрелки показывают зависимости или направление вызова, кроме явно подписанных потоков. `CatalogFilter` и `GenreChart` определены в `mainwindow.cpp`, а `Book` и общие правила проверки полей — в `bookvalidation.h`. График получает исходную модель и показывает до пяти жанров в алфавитном порядке: фильтр таблицы его статистику не меняет. Редактирование и удаление переводят индекс таблицы из прокси в исходную модель.

## Данные

```mermaid
erDiagram
    books {
        TEXT title "NOT NULL"
        TEXT author "NOT NULL"
        TEXT genre "NOT NULL"
        INTEGER rating "NOT NULL; CHECK 1..5"
        INTEGER id PK "Скрытый столбец"
    }
```

`books` — единственная таблица приложения. У жанра и автора нет отдельных таблиц. Столбец `id` скрыт в интерфейсе, не включается в экспорт и UDP-снимок; он используется для точного редактирования и удаления строки. Редактирование сохраняет `id` до открытия диалога; если обновить или удалить строку уже нельзя, приложение перечитывает модель и показывает предупреждение. SQL-схема задаётся в `MainWindow::createModel()`. Пять примеров добавляются, когда таблица отсутствует при открытии базы, а не при каждом запуске или при пустой таблице.

```mermaid
flowchart LR
    FORM["Диалог книги"] --> CHECK["writeBooks: BookValidation"]
    TSV["TSV: QtConcurrent + QFutureWatcher"] --> CHECK
    FILES["JSON / CSV: разбор файла"] --> CHECK
    UDP["UDP: проверка снимка и дубликатов"] --> CHECK
    CHECK -- "UPDATE по id / INSERT; commit либо rollback" --> DB[("SQLite: books")]
    DEL["Удаление после подтверждения"] -- "DELETE по id" --> DB
    DB --> SELECT["reloadBooks: select и fetchMore"]
    SELECT --> VIEW["CatalogFilter → QTableView"]
    SELECT --> CHART["GenreChart: вся модель"]
    SELECT -- "Все строки исходной модели" --> EXPORT["JSON / CSV: QSaveFile"]
    SELECT -- "Снимок на момент открытия диалога" --> SEND["UDP: одна дейтаграмма"]
```

### Файлы и обмен

| Формат | Контракт и поведение |
| --- | --- |
| SQLite | `QSQLITE`, именованное соединение `book-catalog`, файл `catalog.sqlite` в `QStandardPaths::AppDataLocation`. Вставка/обновление — подготовленный запрос, при пакетном импорте одна транзакция. |
| JSON | Объект `{"version":1,"books":[...]}`; у книги поля `title`, `author`, `genre`, `rating`. Запись через `QSaveFile`, импорт добавляет записи. |
| CSV | UTF-8, обязательный заголовок `title,author,genre,rating`; разделитель — запятая, двойная кавычка внутри поля удваивается. Импорт принимает UTF-8 BOM; экспорт пишет CRLF и сохраняет файл через `QSaveFile`. |
| TSV | UTF-8 без заголовка; четыре поля, разделённые табуляцией, пустые строки пропускаются. Парсинг и прогресс — в фоновой задаче; запись начинается в основном потоке только после полной проверки. |
| UDP | Компактный JSON `type/sender/revision/books`; каждая запись — массив `[title,author,genre,rating]`. Лимит 1200 байт, IPv4, доставки не подтверждает. Во время текущего диалога фильтруются повторы по четырём полям, собственные снимки и уже обработанные ревизии отправителя. |
| Погода | `weather-cache.json` содержит один последний кэш: город, UTC-время и JSON ответа прогноза. Совпадающий кэш до 3600 секунд включительно используется без нового запроса; просроченный кэш показывается с пометкой при ошибке запроса. |

Тема и геометрия окна сохраняются через `QSettings`, а не в SQLite. При обычном запуске журнал и кэш погоды хранятся рядом с базой в каталоге данных, который приложение показывает через **Сервис → Пути данных**.
