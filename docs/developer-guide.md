# Руководство разработчика

BookCatalog — сквозной учебный проект на C++17 и Qt Widgets. Актуальная ветка проекта — `lab-stages`. Назначение компонентов, схема SQLite и потоки данных разобраны в [архитектуре](architecture.md); этапы разработки приведены в [истории](history.md).

## Требования

- CMake 3.21 или новее; для команд ниже — Ninja.
- Компилятор C++17, установленный для выбранного комплекта Qt. На Windows не смешивайте библиотеки Qt для MinGW и MSVC.
- Qt 6.4 или новее: Widgets, Concurrent, Sql, Network; на Linux также DBus.
- Драйвер `QSQLITE` в среде запуска. Для автоматических тестов дополнительно нужен Qt Test.

## Сборка

В Qt Creator откройте корневой `CMakeLists.txt`, выберите Desktop kit и конфигурацию Debug или Release. `BookCatalog.pro` в актуальной ветке отсутствует.

Из терминала, в котором доступны CMake, Ninja и компилятор выбранного комплекта Qt:

```sh
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="<путь к Qt>"
cmake --build build-release
```

В `CMAKE_PREFIX_PATH` передаётся корень установленного комплекта Qt, не каталог `bin`. Если CMake уже находит свои пакеты Qt, этот аргумент можно опустить. Для Debug используйте отдельный `build-debug` и `-DCMAKE_BUILD_TYPE=Debug`, чтобы не смешивать кэш разных конфигураций и компиляторов.

Запуск из папки проекта:

| Система | Команда после сборки |
| --- | --- |
| Windows, PowerShell | `& .\build-release\BookCatalog.exe` |
| Linux | `./build-release/BookCatalog` |

Перед запуском неразвёрнутой Windows-сборки `bin` выбранного Qt и компилятор MinGW (для такого комплекта) должны быть в `PATH`, либо запускайте из настроенного Qt Creator.

## Тестирование

При `BUILD_TESTING=ON` (по умолчанию) CMake подключает Qt Test и регистрирует `BookCatalogTests`, `BookLookupTests` и `BookLookupUiTests` в CTest. После сборки выполните:

```sh
ctest --test-dir build-release --output-on-failure
```

`BookCatalogTests` и `BookLookupUiTests` запускаются с `QT_QPA_PLATFORM=offscreen`. `BookLookupTests` проверяет обработку запросов и JSON без GUI. `BookLookupUiTests` работает с подменённым сетевым ответом и проверяет выбор результата в форме без доступа к Open Library. Охват тестов, ручные сценарии и результаты сведены в [плане проверок](manual-test.md). Для сборки только приложения или дистрибутива, без Qt Test, добавьте `-DBUILD_TESTING=OFF` на шаге конфигурации. Это отключает автоматические тесты; такая сборка не заменяет проверку с тестами.

Основные пользовательские операции и сценарий демонстрации описаны в [руководстве пользователя](user-guide.md). Не проверяйте повреждённые импорты и первичную инициализацию на рабочей копии каталога: используйте отдельный профиль или тестовую среду. Обычный запуск приложения читает и при необходимости создаёт основной файл `catalog.sqlite`.

## Установка Release

```sh
cmake --install build-release --prefix "<абсолютный путь к dist>"
```

- **Windows:** точка входа — `dist/bin/BookCatalog.exe`. CMake вызывает штатный скрипт развёртывания Qt. Не переносите только EXE: сохраните структуру пакета, DLL и плагины, в том числе драйвер SQLite. Проверьте запуск установленной версии без исходного Qt в `PATH`. Если нужен ручной вызов, используйте `windeployqt --release` из того же комплекта Qt, для которого собран EXE.
- **Linux:** точка входа — `dist/bin/BookCatalog`. Установка копирует исполняемый файл; библиотеки Qt, драйвер SQLite и платформенный плагин должны быть установлены в целевой системе. Для обычного окна и уведомлений D-Bus запускайте программу в графическом пользовательском сеансе. Тест без оболочки с `QT_QPA_PLATFORM=offscreen` проверяет запуск, но не отображение окна и не системное уведомление.

## Переносимый пакет Linux

Для Ubuntu 24.04 x86-64 подготовлен отдельный архив `BookCatalog-LR18-Search-Linux-portable-x86_64.tar.gz`. Он содержит исполняемый файл Linux, библиотеки Qt и плагины, в том числе драйвер SQLite. Это не результат обычной команды `cmake --install`.

В терминале Ubuntu перейдите в папку со скачанным архивом и выполните:

```sh
mkdir -p "$HOME/bookcatalog-lr18-search"
tar -xzf BookCatalog-LR18-Search-Linux-portable-x86_64.tar.gz -C "$HOME/bookcatalog-lr18-search"
cd "$HOME/bookcatalog-lr18-search/BookCatalog-Linux"
./start.sh
```

Для видимого окна нужен работающий WSLg или X11. Скрипт использует `DISPLAY` и при обычном запуске выбирает `xcb`. Если графическая оболочка недоступна, `QT_QPA_PLATFORM=offscreen ./start.sh` проверяет запуск без окна. Проверенная среда и ограничения описаны в [плане проверок](manual-test.md).

## Ориентиры в коде

| Файл | Что менять здесь |
| --- | --- |
| [`src/main.cpp`](../src/main.cpp) | Точка входа, имена программы и организации, установка журнала Qt. |
| [`src/windows/mainwindow.h`](../src/windows/mainwindow.h), [`mainwindow.cpp`](../src/windows/mainwindow.cpp) | Окно, действия и привязка модели к UI. |
| [`src/models/bookvalidation.h`](../src/models/bookvalidation.h) | `Book` и общая проверка обязательных полей и диапазона рейтинга. |
| [`src/storage/catalogstorage.cpp`](../src/storage/catalogstorage.cpp) | Схема SQLite, транзакции, подготовленные запросы и обработка устаревших ID. |
| [`src/core/catalogjson.cpp`](../src/core/catalogjson.cpp) | Кодирование и полная проверка JSON до вставки. |
| [`src/models/catalogfilter.h`](../src/models/catalogfilter.h) и [`src/widgets/genrechart.h`](../src/widgets/genrechart.h) | Фильтрация модели и диаграмма. |
| [`tests/tst_bookcatalog.cpp`](../tests/tst_bookcatalog.cpp) | Qt Test: проверка полей, виджетов и SQLite во временной базе. |
| [`src/network/catalogsync.cpp`](../src/network/catalogsync.cpp) | Диалог и обмен небольшими снимками каталога по UDP. |
| [`src/api/catalogbooklookup.cpp`](../src/api/catalogbooklookup.cpp) | Проверка запросов и разбор ответа [Open Library Search API](https://openlibrary.org/dev/docs/api/search). |
| [`src/widgets/catalogbooklookupui.cpp`](../src/widgets/catalogbooklookupui.cpp) | Режимы поиска, показ результата, асинхронный HTTPS и подстановка выбранных данных в форму. |
| [`tests/tst_booklookup.cpp`](../tests/tst_booklookup.cpp) | Проверки ввода, ISBN и разбора ответов Open Library без сети. |
| [`tests/tst_booklookupui.cpp`](../tests/tst_booklookupui.cpp) | Qt Test: проверка формы, выбора и отмены на локальных ответах. |
| [`src/core/cataloglog.cpp`](../src/core/cataloglog.cpp) | Форматирование записей Qt, файл UTF-8 `log.txt`; при недоступном файле — вывод в `stderr`. |
| [`src/windows/catalogplatform.cpp`](../src/windows/catalogplatform.cpp) | Системные пути, Windows-трей, Linux D-Bus и запасной вывод уведомлений. |
| [`resources/`](../resources/) | Иконка и QSS. Текущая сборка включает их через `qt_add_resources()` в CMake. |

`MainWindow` по умолчанию использует каталог данных приложения. Тесты передают явный путь к временной SQLite-базе, а для `QSettings` задают отдельный временный каталог.

`src/windows/` содержит общее окно и адаптер системных уведомлений. Бизнес-логика и хранилище вынесены в `src/core/` и `src/storage/`; сетевой обмен и разбор Open Library — в `src/network/` и `src/api/`. Для повторяемой упаковки и ASan см. [сценарии сборки](packaging.md).

## Диагностика

- CMake не находит Qt: проверьте `CMAKE_PREFIX_PATH` и выберите чистую папку сборки при смене комплекта.
- SQLite не открывается: проверьте наличие `QSQLITE` и права записи по пути **Сервис → Пути данных**. Для диагностики загрузки плагинов можно задать `QT_DEBUG_PLUGINS=1` перед запуском. Приложение пишет сообщения в **Сервис → Открыть журнал**.
- Linux не показывает уведомление: проверьте D-Bus пользовательского сеанса и службу уведомлений. При недоступной службе код выводит сообщение в строку состояния и `log.txt`.
- Поиск Open Library не находит книгу: проверьте режим, текст запроса и сетевое соединение. При недоступном API форму можно заполнить вручную; SQLite и локальный поиск от внешнего сервиса не зависят.
- UDP не принимает снимки: проверьте два разных локальных порта при запуске на одном компьютере, адрес IPv4 получателя, запуск приёма в обоих окнах и лимит 1200 байт. Используйте только доверенную локальную сеть.
