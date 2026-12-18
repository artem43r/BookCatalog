# История BookCatalog

Ниже приведены этапы ветки `lab-stages` до проверенной версии ЛР18 (`654a8bb`) включительно. Даты и названия взяты из Git. Подготовительные коммиты не имеют номера «ЛР1». Число коммитов отражает фактическую историю и различается между этапами.

## Теги версий

Теги `v0.1`–`v1.0` добавлены по итогам разработки и указывают на реальные контрольные точки. Это ретроспективная разметка: даты коммитов и состав этапов не изменялись, даты выдачи работ по этому списку не определяются.

| Тег | Коммит | Что содержит этап |
| --- | --- | --- |
| [`v0.1`](https://github.com/artem43r/BookCatalog/tree/v0.1) | [`041d5c7`](https://github.com/artem43r/BookCatalog/commit/041d5c7) | Каркас Qt Widgets и инструкция запуска |
| [`v0.2`](https://github.com/artem43r/BookCatalog/tree/v0.2) | [`193878e`](https://github.com/artem43r/BookCatalog/commit/193878e) | Главное окно каталога и дерево виджетов |
| [`v0.3`](https://github.com/artem43r/BookCatalog/tree/v0.3) | [`69630ab`](https://github.com/artem43r/BookCatalog/commit/69630ab) | Адаптивная форма и строка состояния |
| [`v0.4`](https://github.com/artem43r/BookCatalog/tree/v0.4) | [`5325531`](https://github.com/artem43r/BookCatalog/commit/5325531) | Модель каталога и редактирование |
| [`v0.5`](https://github.com/artem43r/BookCatalog/tree/v0.5) | [`44eafbe`](https://github.com/artem43r/BookCatalog/commit/44eafbe) | Диаграмма жанров, горячие клавиши и темы |
| [`v0.6`](https://github.com/artem43r/BookCatalog/tree/v0.6) | [`1a87d6f`](https://github.com/artem43r/BookCatalog/commit/1a87d6f) | Фоновый импорт и обмен JSON |
| [`v0.7`](https://github.com/artem43r/BookCatalog/tree/v0.7) | [`4751b56`](https://github.com/artem43r/BookCatalog/commit/4751b56) | Хранение в SQLite |
| [`v0.8`](https://github.com/artem43r/BookCatalog/tree/v0.8) | [`2d93b52`](https://github.com/artem43r/BookCatalog/commit/2d93b52) | UDP, асинхронный сетевой запрос и CSV |
| [`v0.9`](https://github.com/artem43r/BookCatalog/tree/v0.9) | [`2fb1d4a`](https://github.com/artem43r/BookCatalog/commit/2fb1d4a) | Release-сборка CMake, валидация, лог и уведомления |
| [`v1.0`](https://github.com/artem43r/BookCatalog/tree/v1.0) | [`654a8bb`](https://github.com/artem43r/BookCatalog/commit/654a8bb) | Версия ЛР18 с Open Library и проверками на Windows и Ubuntu |

## Подготовительный этап

| Дата | Коммит | Название коммита |
| --- | --- | --- |
| 2026-10-23 | [`eeaa11d`](https://github.com/artem43r/BookCatalog/commit/eeaa11d831e0f5c6b9888e1dfe08256b949bf037) | Добавлены правила исключения файлов сборки |
| 2026-10-23 | [`6abc794`](https://github.com/artem43r/BookCatalog/commit/6abc794138bcd265142ba97ac194478845875181) | Настроен проект Qt Widgets |
| 2026-10-23 | [`041d5c7`](https://github.com/artem43r/BookCatalog/commit/041d5c70dd61ef20dcb23ee4758962cec252654f) | Добавлена инструкция по запуску |
| 2026-10-23 | [`6e1e774`](https://github.com/artem43r/BookCatalog/commit/6e1e7745b2114e4df3479a6f34f63ef4af042e76) | Добавлена форма выбора темы |
| 2026-10-23 | [`0b4b25f`](https://github.com/artem43r/BookCatalog/commit/0b4b25fc1513f6faad43fcbee1ddfe0656e61e39) | Зафиксированы требования проекта |
| 2026-10-23 | [`dedb158`](https://github.com/artem43r/BookCatalog/commit/dedb158bc6f0b5dc27b0b79e108a6a0dbff92075) | Документирована архитектура приложения |
| 2026-10-23 | [`bad952c`](https://github.com/artem43r/BookCatalog/commit/bad952c80106422d8e634b60b5da179babe35682) | Добавлен план проверки интерфейса |

## ЛР2–ЛР17

| Дата | Коммит | Название коммита |
| --- | --- | --- |
| 2026-11-20 | [`193878e`](https://github.com/artem43r/BookCatalog/commit/193878e2c22e2a6db5cbdce5bf664bf4ff116783) | ЛР2: главное окно и дерево виджетов каталога |
| 2026-11-20 | [`b0fcfff`](https://github.com/artem43r/BookCatalog/commit/b0fcfffb6870a7bdb81db04365c601dd130615fe) | ЛР3: временные сообщения через QTimer и лямбду |
| 2026-11-20 | [`69630ab`](https://github.com/artem43r/BookCatalog/commit/69630ab43f87f2fdec3a8f884e62ffd88892e871) | ЛР4: адаптивная форма каталога на QFormLayout |
| 2026-12-03 | [`5325531`](https://github.com/artem43r/BookCatalog/commit/5325531f85d72e6e1c23755c904e5e322d6d317b) | ЛР5: модель книг и редактирование записей |
| 2026-12-03 | [`1571769`](https://github.com/artem43r/BookCatalog/commit/15717693cd5b069e9074b44c0342802c8fc4611a) | ЛР6: диаграмма распределения книг по жанрам |
| 2026-12-03 | [`ed79c8c`](https://github.com/artem43r/BookCatalog/commit/ed79c8c99c2e6e1efe357c7bf242a3e26ee82f34) | ЛР7: горячие клавиши через фильтр событий |
| 2026-12-03 | [`44eafbe`](https://github.com/artem43r/BookCatalog/commit/44eafbe5090cb3c49c2cbe3a64d3d93ce2a01d95) | ЛР8: анимация диалога и смена темы |
| 2026-12-03 | [`2685129`](https://github.com/artem43r/BookCatalog/commit/2685129b33df42d194367dd3d121ce6bfc5ffa4d) | ЛР9: фоновый импорт каталога с прогрессом |
| 2026-12-03 | [`1a87d6f`](https://github.com/artem43r/BookCatalog/commit/1a87d6f6f71f8a4ab2b1d16828f9f4ddf565eb6c) | ЛР10: импорт и атомарный экспорт JSON |
| 2026-12-03 | [`4751b56`](https://github.com/artem43r/BookCatalog/commit/4751b569486432eb1e499589e300195700f2fc4e) | ЛР11: хранение каталога в SQLite |
| 2026-12-11 | [`15cb8db`](https://github.com/artem43r/BookCatalog/commit/15cb8dbd44db451547be96625cdf68fa7a455748) | ЛР12: обмен снимками каталога по UDP |
| 2026-12-11 | [`65e9685`](https://github.com/artem43r/BookCatalog/commit/65e96856d308358612932c7edbffc24904a29411) | ЛР13: асинхронный запрос Open-Meteo и кэш |
| 2026-12-11 | [`2d93b52`](https://github.com/artem43r/BookCatalog/commit/2d93b520ae5787a5af73c141e96c356485014004) | ЛР14: обмен каталогом в CSV и срок кэша 1 час |
| 2026-12-11 | [`08faa67`](https://github.com/artem43r/BookCatalog/commit/08faa67040134a574d2da2bc9c72c72f36d17fa7) | ЛР15: валидация полей и журнал действий |
| 2026-12-11 | [`75dceb3`](https://github.com/artem43r/BookCatalog/commit/75dceb339cf8764647acf26fe1035ff99b62343d) | ЛР16: сборка CMake и развёртывание Release |
| 2026-12-11 | [`2fb1d4a`](https://github.com/artem43r/BookCatalog/commit/2fb1d4ab9dff57a8ecda53b6de9df3d39a4aab17) | ЛР17: уведомления Windows и Linux, пути и горячие клавиши |

На ЛР16 появляется `CMakeLists.txt`, а `BookCatalog.pro` ещё остаётся в дереве. На ЛР17 qmake-проект удаляется; актуальная сборка — CMake.

## ЛР18

| Дата | Коммит | Название коммита |
| --- | --- | --- |
| 2026-12-17 | `6857701ef4392f957b680c8cf0714b94a5d7d8dc` | Lab 18: add Qt tests and fix catalog updates |
| 2026-12-17 | `2875c27dbac836b6d73ce9944a81e149ead8ef2a` | Lab 18: document BookCatalog and cross-platform verification |
| 2026-12-17 | `7996ac892649222f4da54a145bcf2da3681a70d0` | Link Windows and Linux screenshots from README |
| 2026-12-17 | `052be56d9bab8503705ed65794ef3c86ad6ed0b9` | Lab 18: replace weather with ISBN book lookup |
| 2026-12-17 | `ab9cbd1c17507e3e716a5e53c6a6ecc515553aed` | Lab 18: document ISBN lookup and defense |
| 2026-12-17 | `20f64a822288d335c600da798c9ff0e61ebf00ec` | Lab 18: keep ISBN Enter separate from Save |
| 2026-12-17 | `a8d154e74c4c0789ede1a4951c6e06da128a92d4` | Lab 18: document verified ISBN checks and screenshots |
| 2026-12-17 | `ec01ddffcca5bd55e996a2127ff39b591524f185` | Lab 18: search Open Library by title and author |
| 2026-12-17 | [`0d1efaf`](https://github.com/artem43r/BookCatalog/commit/0d1efaf) | Lab 18: document Open Library text search |
| 2026-12-17 | [`654a8bb`](https://github.com/artem43r/BookCatalog/commit/654a8bb) | Lab 18: document Linux portable verification |

Команда для получения истории из Git:

```sh
git log lab-stages --reverse --date=short --format="%h %ad %s"
```
