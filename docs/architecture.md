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
    MW --> STORE["CatalogStorage: SQLite-операции"]
    STORE -- "Подготовленные запросы и транзакции" --> DB[("catalog.sqlite: books")]
    MW --> JSON["CatalogJson: кодирование и валидация JSON"]
    MODEL -- "Чтение" --> DB
    MODEL -- "Сигналы модели" --> CHART["GenreChart / QPainter"]
    MW --> SYNC["catalogsync: QUdpSocket"]
    SYNC --> PEER["Другой экземпляр BookCatalog"]
    SYNC -- "Проверенные новые записи" --> MW
    MW --> LOOKUP["Поиск Open Library для новой книги"]
    LOOKUP --> NET["catalogbooklookupui: QNetworkAccessManager"]
    NET --> HTTP["Open Library Search API"]
    NET --> PARSE["catalogbooklookup: проверка ответа"]
    MW --> PLAT["catalogplatform: уведомления и пути"]
    PLAT --> WIN["Windows: QSystemTrayIcon"]
    PLAT --> LINUX["Linux: session D-Bus"]
    MW --> SETTINGS["QSettings: тема и геометрия"]
    LOG --> LOGFILE["log.txt"]
```

Стрелки показывают зависимости или направление вызова, кроме явно подписанных потоков. Столбцы сортируются прокси-моделью; рейтинг сортируется как число. `CatalogFilter` находится в `src/models/`, а `GenreChart` в `src/widgets/`, а `Book` и общие правила проверки полей — в `bookvalidation.h`. График получает исходную модель и показывает до пяти жанров в алфавитном порядке: фильтр таблицы его статистику не меняет. Редактирование и удаление переводят индекс таблицы из прокси в исходную модель.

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

`books` — единственная таблица приложения. У жанра и автора нет отдельных таблиц. Столбец `id` скрыт в интерфейсе, не включается в экспорт и UDP-снимок; он используется для точного редактирования и удаления строки. Редактирование сохраняет `id` до открытия диалога; если обновить или удалить строку уже нельзя, приложение перечитывает модель и показывает предупреждение. SQL-схема и записывающие операции находятся в `src/storage/catalogstorage.cpp`. Пять примеров добавляются, когда таблица отсутствует при открытии базы, а не при каждом запуске или при пустой таблице.

```mermaid
flowchart LR
    LOOKUP["Open Library: выбранные название и автор"] --> FORM["Диалог книги"]
    FORM -- "После подтверждения" --> CHECK["writeBooks: BookValidation"]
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
| Open Library | [Search API](https://openlibrary.org/dev/docs/api/search), HTTPS. Текстовый поиск передаёт `title` и/или `author`, запрашивает `title,author_name` и показывает до восьми уникальных сочетаний названия и автора. Для ISBN используется отдельный запрос `q=isbn:…`, совпадение номера проверяется в ответе. Успешные результаты кэшируются в памяти до часа; отдельного файла нет. Название и автор используются для заполнения формы. Запись в SQLite начинается только после обычного подтверждения; схема книги и форматы экспорта не меняются. |

Тема и геометрия окна сохраняются через `QSettings`, а не в SQLite. При обычном запуске журнал хранится рядом с базой в каталоге данных, который приложение показывает через **Сервис → Пути данных**.
