#include "mainwindow.h"
#include "catalogstorage.h"
#include "catalogcolumns.h"
#include "catalogjson.h"
#include "catalogfilter.h"
#include "genrechart.h"
#include "catalogsync.h"
#include "catalogbooklookupui.h"
#include "cataloglog.h"
#include "catalogplatform.h"
#include <QDebug>
#include <QUrl>
#include <QDesktopServices>
#include <QRegularExpressionValidator>

#include <QAction>
#include <QApplication>
#include <QKeyEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QCloseEvent>
#include <QDir>
#include <QSettings>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlTableModel>
#include <QStandardPaths>
#include <QTableView>
#include <QComboBox>
#include <QFormLayout>
#include <QFont>
#include <QFile>
#include <QFileInfo>
#include <QFileDialog>
#include <QSaveFile>
#include <QFutureWatcher>
#include <QProgressDialog>
#include <QPromise>
#include <QtConcurrentRun>
#include <QGraphicsOpacityEffect>
#include <QIcon>
#include <QPropertyAnimation>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>

namespace {
constexpr int INITIAL_WIDTH = 850;
constexpr int INITIAL_HEIGHT = 600;
constexpr int CONTENT_MARGIN = 18;
constexpr int CONTENT_SPACING = 12;
constexpr int HEADING_POINT_SIZE = 18;
constexpr int FADE_DURATION_MS = 220;
constexpr int SUCCESS_STATUS_MS = 3000;
constexpr int IMPORT_STATUS_MS = 4500;
constexpr int PROGRESS_COMPLETE_PERCENT = 100;
constexpr int FIRST_GENRE_FILTER_ITEM = 0;
constexpr int SQLITE_NATURAL_SORT_SECTION = -1;
constexpr int EXPANDING_WIDGET_STRETCH = 1;
constexpr int PROGRESS_START_PERCENT = 0;
constexpr int IMMEDIATE_PROGRESS_MS = 0;
constexpr qint64 MIN_PROGRESS_BYTES = 1;
constexpr qreal HIDDEN_OPACITY = 0.0;
constexpr qreal FULL_OPACITY = 1.0;
constexpr auto CSV_HEADER = "title,author,genre,rating";
constexpr auto CSV_LINE_ENDING = "\r\n";

// Заменяем целевой файл только после успешной записи всех данных.
bool writeExportFile(const QString &path, const QByteArray &contents, QString &error)
{
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size() && file.commit())
        return true;
    error = file.errorString();
    return false;
}
}

// Восстанавливаем расположение окна после создания действий и виджетов.
MainWindow::MainWindow(QWidget *parent, const QString &databasePath)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Каталог книг"));
    resize(INITIAL_WIDTH, INITIAL_HEIGHT);
    createActions();
    createMenus();
    createToolBar();
    createModel(databasePath);
    createCentralWidget();
    const QSettings settings;
    restoreGeometry(settings.value(QStringLiteral("windowGeometry")).toByteArray());
    qApp->installEventFilter(this);

    m_statusTimer.setSingleShot(true);
    connect(&m_statusTimer, &QTimer::timeout, this, [this] {
        statusBar()->clearMessage();
    });

    statusBar()->showMessage(QStringLiteral("Каталог готов."));
}

// Освобождаем модель до удаления соединения, которым она пользуется.
MainWindow::~MainWindow()
{
    m_proxy->setSourceModel(nullptr);
    delete m_books;
    QSqlDatabase::removeDatabase(QStringLiteral("book-catalog"));
}

// Сохраняем настройки окна; изменения книг записываются при подтверждении формы.
void MainWindow::closeEvent(QCloseEvent *event)
{
    QSettings settings;
    settings.setValue(QStringLiteral("windowGeometry"), saveGeometry());
    settings.setValue(QStringLiteral("darkTheme"), m_dark);
    QMainWindow::closeEvent(event);
}

// На одно нажатие реагируем один раз и не перехватываем клавиши в модальных окнах.
bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress && QApplication::activeWindow() == this) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->modifiers() == Qt::ControlModifier && key->key() == Qt::Key_N) {
            if (!key->isAutoRepeat())
                m_newAction->trigger();
            return true;
        }
        if (key->modifiers() == Qt::ControlModifier && key->key() == Qt::Key_D) {
            if (!key->isAutoRepeat())
                m_deleteAction->trigger();
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

// Одни и те же действия используются в меню, на панели и для горячих клавиш.
void MainWindow::createActions()
{
    m_newAction = new QAction(QIcon(QStringLiteral(":/book.png")), tr("Новая книга"), this);
    m_newAction->setObjectName(QStringLiteral("newBookAction"));
    connect(m_newAction, &QAction::triggered, this, [this] { editBook(); });
    m_newAction->setToolTip(tr("Новая книга (Ctrl+N)"));
    m_deleteAction = new QAction(QStringLiteral("Удалить книгу"), this);
    m_deleteAction->setToolTip(tr("Удалить книгу (Ctrl+D)"));
    m_deleteAction->setObjectName(QStringLiteral("deleteBookAction"));
    connect(m_deleteAction, &QAction::triggered, this, &MainWindow::deleteSelected);

    m_clearAction = new QAction(QStringLiteral("Очистить форму"), this);
    connect(m_clearAction, &QAction::triggered, this, &MainWindow::clearForm);

    m_searchAction = new QAction(QStringLiteral("Поиск"), this);
    m_searchAction->setShortcut(QKeySequence::Find);
    connect(m_searchAction, &QAction::triggered, this, &MainWindow::showSearch);

    m_exitAction = new QAction(QStringLiteral("Выход"), this);
    m_exitAction->setShortcut(QKeySequence::Quit);
    connect(m_exitAction, &QAction::triggered, this, &QWidget::close);

    m_aboutAction = new QAction(QStringLiteral("О программе"), this);
    connect(m_aboutAction, &QAction::triggered, this, &MainWindow::showAbout);
}

// Подключаем файловые, редакторские и сервисные команды к общим обработчикам.
void MainWindow::createMenus()
{
    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("Файл"));
    fileMenu->addAction(m_newAction);
    fileMenu->addAction(tr("Импорт TSV в фоне…"), this, &MainWindow::importText);
    fileMenu->addAction(tr("Импорт JSON…"), this, &MainWindow::importJson);
    fileMenu->addAction(tr("Экспорт JSON…"), QKeySequence::Save, this, &MainWindow::exportJson);
    fileMenu->addAction(tr("Импорт CSV…"), this, &MainWindow::importCsv);
    fileMenu->addAction(tr("Экспорт CSV…"), this, &MainWindow::exportCsv);
    fileMenu->addAction(tr("Синхронизация по UDP…"), this, [this] {
        syncCatalog(this, catalogSnapshot(), [this](const QList<Book> &incoming) { return appendBooks(incoming); });
    });
    fileMenu->addSeparator();
    fileMenu->addAction(m_exitAction);

    QMenu *editMenu = menuBar()->addMenu(QStringLiteral("Правка"));
    editMenu->addAction(m_deleteAction);
    editMenu->addAction(m_clearAction);
    editMenu->addAction(m_searchAction);

    auto *service=menuBar()->addMenu(tr("Сервис"));
    auto *bookSearch = service->addAction(tr("Найти по названию или автору…"), this, [this] { editBook(); });
    bookSearch->setObjectName(QStringLiteral("bookSearchAction"));
    auto *bookLookup = service->addAction(tr("Найти книгу по ISBN…"), this, [this] { editBook(NEW_BOOK_ROW, true); });
    bookLookup->setObjectName(QStringLiteral("bookLookupAction"));
    service->addAction(tr("Открыть журнал…"), this, [this] {
        if(!QDesktopServices::openUrl(QUrl::fromLocalFile(catalogLogPath())))
            QMessageBox::information(this,tr("Журнал"),QDir::toNativeSeparators(catalogLogPath()));
    });
    setupCatalogPlatform(this,service);
    QMenu *helpMenu = menuBar()->addMenu(QStringLiteral("Справка"));
    helpMenu->addAction(m_aboutAction);
    auto *theme = menuBar()->addMenu(tr("Вид"))->addAction(tr("Тёмная тема"));
    theme->setCheckable(true);
    connect(theme, &QAction::toggled, this, &MainWindow::applyTheme);
    theme->setChecked(QSettings().value(QStringLiteral("darkTheme"), false).toBool());
}

// Загружаем встроенный стиль либо восстанавливаем стандартную палитру Qt.
void MainWindow::applyTheme(bool dark)
{
    m_dark = dark;
    QFile style(QStringLiteral(":/dark.qss"));
    setStyleSheet(dark && style.open(QIODevice::ReadOnly) ? QString::fromUtf8(style.readAll()) : QString());
}

// Выводим основные действия без повторения их обработчиков.
void MainWindow::createToolBar()
{
    QToolBar *toolBar = addToolBar(QStringLiteral("Основные действия"));
    toolBar->setMovable(false);
    toolBar->addAction(m_newAction);
    toolBar->addAction(m_deleteAction);
    toolBar->addAction(m_searchAction);
}

// Поиск и фильтр жанра работают с прокси-моделью, а не напрямую с базой.
void MainWindow::createCentralWidget()
{
    QWidget *central = new QWidget(this);
    setCentralWidget(central);

    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(CONTENT_MARGIN, CONTENT_MARGIN, CONTENT_MARGIN, CONTENT_MARGIN);
    rootLayout->setSpacing(CONTENT_SPACING);

    auto *heading = new QLabel(QStringLiteral("Каталог книг"), central);
    QFont headingFont = heading->font();
    headingFont.setPointSize(HEADING_POINT_SIZE);
    headingFont.setBold(true);
    heading->setFont(headingFont);
    rootLayout->addWidget(heading);

    m_search = new QLineEdit(central);
    m_search->setObjectName(QStringLiteral("catalogSearch"));
    m_search->setPlaceholderText(QStringLiteral("Поиск по названию, автору и жанру"));
    auto *filters = new QHBoxLayout;
    filters->addWidget(m_search, EXPANDING_WIDGET_STRETCH);
    m_filterGenre = new QComboBox(central);
    m_filterGenre->setObjectName(QStringLiteral("catalogGenreFilter"));
    filters->addWidget(m_filterGenre);
    rootLayout->addLayout(filters);
    m_proxy = new CatalogFilter(this);
    m_proxy->setSourceModel(m_books);
    m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    connect(m_search, &QLineEdit::textChanged, m_proxy, &QSortFilterProxyModel::setFilterFixedString);
    connect(m_filterGenre, &QComboBox::currentIndexChanged, this, [this] {
        m_proxy->setGenre(m_filterGenre->currentData().toString());
    });

    // Сохраняем выбранный жанр после записи, если в нём остались книги.
    const auto refreshGenres = [this] {
        const auto previous = m_filterGenre->currentData().toString();
        QSet<QString> distinct;
        for (int row = 0; row < m_books->rowCount(); ++row)
            distinct.insert(m_books->index(row, CatalogColumns::GENRE).data().toString());
        auto genres = distinct.values();
        genres.sort(Qt::CaseInsensitive);
        const QSignalBlocker guard(m_filterGenre);
        m_filterGenre->clear();
        m_filterGenre->addItem(tr("Все жанры"), QString());
        for (const auto &genre : genres)
            m_filterGenre->addItem(genre, genre);
        m_filterGenre->setCurrentIndex(qMax(FIRST_GENRE_FILTER_ITEM, m_filterGenre->findData(previous)));
        m_proxy->setGenre(m_filterGenre->currentData().toString());
    };
    connect(m_books, &QAbstractItemModel::modelReset, this, refreshGenres);
    connect(m_books, &QAbstractItemModel::rowsInserted, this, refreshGenres);
    connect(m_books, &QAbstractItemModel::rowsRemoved, this, refreshGenres);
    refreshGenres();

    m_table = new QTableView(central);
    m_table->setObjectName(QStringLiteral("catalogTable"));
    m_table->setModel(m_proxy);
    m_table->hideColumn(CatalogColumns::ID);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    // До выбора столбца сохраняем порядок записей, полученный из SQLite.
    m_table->horizontalHeader()->setSortIndicator(SQLITE_NATURAL_SORT_SECTION, Qt::AscendingOrder);
    m_table->setSortingEnabled(true);

    connect(m_table, &QTableView::doubleClicked, this, [this](const QModelIndex &index) {
        editBook(m_proxy->mapToSource(index).row());
    });
    rootLayout->addWidget(m_table, EXPANDING_WIDGET_STRETCH);

    auto *buttons = new QHBoxLayout;
    auto *add = new QPushButton(QStringLiteral("Добавить"), central);
    auto *edit = new QPushButton(QStringLiteral("Редактировать"), central);
    auto *remove = new QPushButton(QStringLiteral("Удалить"), central);
    connect(add, &QPushButton::clicked, this, [this] { editBook(); });
    connect(edit, &QPushButton::clicked, this, [this] {
        const auto current = m_proxy->mapToSource(m_table->currentIndex());
        if (current.isValid())
            editBook(current.row());
    });
    connect(remove, &QPushButton::clicked, this, &MainWindow::deleteSelected);
    buttons->addWidget(add);
    buttons->addWidget(edit);
    buttons->addWidget(remove);
    buttons->addStretch();
    rootLayout->addLayout(buttons);
    rootLayout->addWidget(new GenreChart(m_books, central));
}

// Открываем SQLite и добавляем примеры только при создании нового каталога.
void MainWindow::createModel(const QString &databasePath)
{
    QString path = databasePath;
    if (path.isEmpty()) {
        const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (!directory.isEmpty())
            path = QDir(directory).filePath(QStringLiteral("catalog.sqlite"));
    }
    auto db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("book-catalog"));
    const bool directoryReady = !path.isEmpty() && QDir().mkpath(QFileInfo(path).absolutePath());
    if (directoryReady)
        db.setDatabaseName(path);
    const bool opened = directoryReady && db.open();
    const bool firstUse = opened && !db.tables().contains(QStringLiteral("books"));
    const auto schema = opened ? CatalogStorage::ensureSchema(db)
                               : CatalogStorage::Result{CatalogStorage::Status::DatabaseError, db.lastError().text()};
    const bool ready = schema.status == CatalogStorage::Status::Ok;
    auto *model = new QSqlTableModel(this, db);
    m_books = model;
    if (!ready) {
        qCritical("Не удалось открыть хранилище SQLite");
        const QString detail = schema.error;
        QMessageBox::critical(this, tr("Хранилище недоступно"),
                              tr("Не удалось открыть базу каталога. %1").arg(detail));
        return;
    }
    model->setTable(QStringLiteral("books"));
    model->setHeaderData(CatalogColumns::TITLE, Qt::Horizontal, tr("Название"));
    model->setHeaderData(CatalogColumns::AUTHOR, Qt::Horizontal, tr("Автор"));
    model->setHeaderData(CatalogColumns::GENRE, Qt::Horizontal, tr("Жанр"));
    model->setHeaderData(CatalogColumns::RATING, Qt::Horizontal, tr("Рейтинг"));
    reloadBooks();
    qInfo("База каталога открыта");
    if (firstUse)
    appendBooks({
            {tr("Дюна"), tr("Фрэнк Герберт"), tr("Фантастика"), 5},
            {tr("Солярис"), tr("Станислав Лем"), tr("Фантастика"), 5},
            {tr("Хоббит"), tr("Джон Толкин"), tr("Фэнтези"), 5},
            {tr("Десять негритят"), tr("Агата Кристи"), tr("Детектив"), 4},
            {tr("Отцы и дети"), tr("Иван Тургенев"), tr("Роман"), 4}
        });
}

// Перечитываем исходную модель и загружаем все строки для фильтра и экспорта.
void MainWindow::reloadBooks()
{
    auto *model = static_cast<QSqlTableModel *>(m_books);
    if (!model->select()) {
        QMessageBox::warning(this, tr("Ошибка чтения"), model->lastError().text());
        return;
    }
    while (model->canFetchMore())
        model->fetchMore();
}

// Копируем видимые поля из исходной модели, не включая идентификатор базы.
Book MainWindow::bookAt(int row) const
{
    return {m_books->index(row, CatalogColumns::TITLE).data().toString(), m_books->index(row, CatalogColumns::AUTHOR).data().toString(),
            m_books->index(row, CatalogColumns::GENRE).data().toString(), m_books->index(row, CatalogColumns::RATING).data().toInt()};
}

// Делаем снимок всех записей независимо от фильтра и сортировки таблицы.
QList<Book> MainWindow::catalogSnapshot() const
{
    QList<Book> books;
    books.reserve(m_books->rowCount());
    for (int row = 0; row < m_books->rowCount(); ++row)
        books.append(bookAt(row));
    return books;
}

// Передаём сохранённый ID при редактировании; у новой книги его ещё нет.
bool MainWindow::storeBook(const Book &book, std::optional<qint64> bookId)
{
    return writeBooks({book}, bookId);
}

// Записываем весь импортируемый пакет одной транзакцией.
bool MainWindow::appendBooks(const QList<Book> &books)
{
    return writeBooks(books);
}

// Перечитываем таблицу, если выбранную книгу уже удалили из базы.
bool MainWindow::checkStorageResult(const CatalogStorage::Result &result,
                                    const QString &title, const char *logContext)
{
    using Status = CatalogStorage::Status;
    if (result.status == Status::Ok)
        return true;
    qWarning() << logContext << result.error;
    if (result.status == Status::MissingBook)
        reloadBooks();
    const QString detail = result.status == Status::MissingBook
        ? tr("Этой книги больше нет в каталоге.")
        : result.error;
    QMessageBox::warning(this, title, detail);
    return false;
}

// Показываем ошибку хранения в интерфейсе, после успешной записи обновляем таблицу.
bool MainWindow::writeBooks(const QList<Book> &books, std::optional<qint64> bookId)
{
    if (books.isEmpty())
        return true;
    const auto result = CatalogStorage::writeBooks(
        static_cast<QSqlTableModel *>(m_books)->database(), books, bookId);
    if (!checkStorageResult(result, tr("Ошибка сохранения"), "SQLite write failed:"))
        return false;
    reloadBooks();
    qInfo() << "Books stored:" << books.size();
    return true;
}

// Запоминаем постоянный ID из SQLite до открытия модального окна.
void MainWindow::editBook(int sourceRow, bool focusIsbn)
{
    std::optional<qint64> bookId;
    if (sourceRow >= 0) {
        bool ok = false;
        const qint64 id = m_books->index(sourceRow, CatalogColumns::ID).data().toLongLong(&ok);
        if (!ok)
            return;
        bookId = id;
    }
    const Book book = sourceRow < 0 ? Book{} : bookAt(sourceRow);
    QDialog dialog(this);
    dialog.setWindowTitle(sourceRow < 0 ? tr("Новая книга") : tr("Редактирование книги"));
    auto *layout = new QFormLayout(&dialog);
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto *title = new QLineEdit(book.title, &dialog);
    auto *author = new QLineEdit(book.author, &dialog);
    auto *genre = new QComboBox(&dialog);
    title->setObjectName(QStringLiteral("bookTitle"));
    author->setObjectName(QStringLiteral("bookAuthor"));
    genre->setObjectName(QStringLiteral("bookGenre"));
    genre->setEditable(true);
    genre->addItems({tr("Фантастика"), tr("Фэнтези"), tr("Роман"), tr("Детектив"), tr("Другое")});
    if (!book.genre.isEmpty())
        genre->setCurrentText(book.genre);
    for (auto *input : {title, author, genre->lineEdit()})
        input->setValidator(new QRegularExpressionValidator(BookValidation::textExpression(), input));
    auto *rating = new QSpinBox(&dialog);
    rating->setObjectName(QStringLiteral("bookRating"));
    rating->setRange(BookValidation::MIN_RATING, BookValidation::MAX_RATING);
    rating->setValue(book.rating);
    layout->addRow(tr("Название"), title);
    layout->addRow(tr("Автор"), author);
    if (sourceRow < 0)
        addBookLookupFields(&dialog, layout, title, author, focusIsbn);
    layout->addRow(tr("Жанр"), genre);
    layout->addRow(tr("Рейтинг"), rating);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Save)->setText(tr("Сохранить"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Отмена"));
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    const auto bookFromForm = [&] {
        return Book{title->text().trimmed(), author->text().trimmed(),
                    genre->currentText().trimmed(), rating->value()};
    };
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!BookValidation::isValid(bookFromForm())) {
            qWarning("Неверные поля в форме книги");
            QMessageBox::warning(&dialog, tr("Проверьте поля"), tr("Укажите название, автора и жанр."));
            return;
        }
        dialog.accept();
    });
    dialog.setWindowOpacity(HIDDEN_OPACITY);
    QPropertyAnimation fade(&dialog, "windowOpacity");
    fade.setDuration(FADE_DURATION_MS);
    fade.setStartValue(HIDDEN_OPACITY);
    fade.setEndValue(FULL_OPACITY);
    fade.start();
    if (dialog.exec() == QDialog::Accepted) {
        if (storeBook(bookFromForm(), bookId))
            showTemporaryStatus(tr("Книга сохранена"), SUCCESS_STATUS_MS);
    }
}

// Перед подтверждением удаления находим ID в исходной модели по строке прокси-модели.
void MainWindow::deleteSelected()
{
    const auto index = m_proxy->mapToSource(m_table->currentIndex());
    if (!index.isValid())
        return;
    const QVariant id = m_books->index(index.row(), CatalogColumns::ID).data();
    if (QMessageBox::question(this, tr("Удаление"), tr("Удалить выбранную книгу?")) != QMessageBox::Yes)
        return;

    const auto result = CatalogStorage::deleteBook(
        static_cast<QSqlTableModel *>(m_books)->database(), id.toLongLong());
    if (!checkStorageResult(result, tr("Ошибка удаления"), "SQLite delete failed:"))
        return;
    reloadBooks();
    qInfo() << "Книга удалена, ID:" << id;
    showTemporaryStatus(tr("Книга удалена"), SUCCESS_STATUS_MS);
}

// Очищаем поиск, не меняя выбранный жанр и записи в базе.
void MainWindow::clearForm()
{
    m_search->clear();
}

// Выделяем прежний запрос, чтобы по горячей клавише его можно было заменить.
void MainWindow::showSearch()
{
    m_search->setFocus();
    m_search->selectAll();
}

// Заменяем предыдущий эффект, чтобы анимации статуса не накладывались.
void MainWindow::showTemporaryStatus(const QString &message, int durationMs)
{
    auto *bar = statusBar();
    bar->showMessage(message);
    auto *effect = new QGraphicsOpacityEffect(bar);
    bar->setGraphicsEffect(effect);
    auto *fade = new QPropertyAnimation(effect, "opacity", effect);
    fade->setDuration(FADE_DURATION_MS);
    fade->setStartValue(HIDDEN_OPACITY);
    fade->setEndValue(FULL_OPACITY);
    fade->start(QAbstractAnimation::DeleteWhenStopped);
    m_statusTimer.start(durationMs);
}

// Показываем сведения о проекте, не открывая редактор и не меняя записи.
void MainWindow::showAbout()
{
    QMessageBox::about(this, QStringLiteral("О программе"),
        QStringLiteral("Каталог книг\nУчебный сквозной проект на Qt Widgets и C++.\n\nСписок книг с поиском и редактированием."));
}

namespace {
// Разбираем строку, не подменяя неверные значения допустимыми.
std::optional<Book> parseTextBook(const QStringList &fields)
{
    if (fields.size() != CatalogColumns::BOOK_FIELD_COUNT)
        return std::nullopt;
    bool validRating = false;
    const int rating = fields.at(CatalogColumns::RATING).toInt(&validRating);
    Book book{fields.at(CatalogColumns::TITLE).trimmed(), fields.at(CatalogColumns::AUTHOR).trimmed(), fields.at(CatalogColumns::GENRE).trimmed(), rating};
    if (!validRating || !BookValidation::isValid(book))
        return std::nullopt;
    return book;
}

// Фоновый импорт возвращает либо весь пакет, либо описание первой ошибки.
struct TextImport
{
    QList<Book> books;
    QString error;
};

// Разбираем TSV в рабочем потоке и передаём прогресс, не обращаясь к SQLite.
void parseBooks(QPromise<TextImport> &promise, const QString &path)
{
    promise.setProgressRange(PROGRESS_START_PERCENT, PROGRESS_COMPLETE_PERCENT);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        promise.addResult(TextImport{{}, file.errorString()});
        return;
    }
    const qint64 size = qMax(MIN_PROGRESS_BYTES, file.size());
    TextImport result;
    int previous = PROGRESS_START_PERCENT;
    for (int line = 1; !file.atEnd(); ++line) {
        if (promise.isCanceled())
            return;
        const QByteArray bytes = file.readLine();
        if (file.error() != QFileDevice::NoError) {
            promise.addResult(TextImport{{}, file.errorString()});
            return;
        }
        const QString text = QString::fromUtf8(bytes).trimmed();
        if (text.isEmpty())
            continue;
        const auto parts = text.split(u'\t');
        const auto book = parseTextBook(parts);
        if (!book) {
            promise.addResult(TextImport{{}, QObject::tr("Ошибка формата в строке %1").arg(line)});
            return;
        }
        result.books.append(*book);
        const int progress = int(double(PROGRESS_COMPLETE_PERCENT) * file.pos() / size);
        if (progress != previous) {
            promise.setProgressValue(progress);
            previous = progress;
        }
    }
    promise.setProgressValue(PROGRESS_COMPLETE_PERCENT);
    promise.addResult(std::move(result));
}
}

// После полного разбора CSV, JSON или TSV используем общую запись и уведомление.
void MainWindow::finishFileImport(const QList<Book> &books)
{
    if (appendBooks(books))
        showTemporaryStatus(tr("Импортировано книг: %1").arg(books.size()), IMPORT_STATUS_MS);
}

// Разбираем файл в фоне, а проверенные записи сохраняем в потоке интерфейса.
void MainWindow::importText()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Импорт списка книг"), {},
                                                     tr("Табличный текст (*.tsv *.txt)"));
    if (path.isEmpty())
        return;

    auto *watcher = new QFutureWatcher<TextImport>(this);
    auto *progress = new QProgressDialog(tr("Чтение списка книг…"), tr("Отмена"), PROGRESS_START_PERCENT, PROGRESS_COMPLETE_PERCENT, this);
    progress->setWindowModality(Qt::WindowModal);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    progress->setMinimumDuration(IMMEDIATE_PROGRESS_MS);
    connect(progress, &QProgressDialog::canceled, watcher, &QFutureWatcher<TextImport>::cancel);
    connect(watcher, &QFutureWatcher<TextImport>::progressValueChanged, progress,
            &QProgressDialog::setValue);
    connect(watcher, &QFutureWatcher<TextImport>::finished, this, [this, watcher, progress] {
        progress->hide();
        if (!watcher->isCanceled() && watcher->future().resultCount()) {
            const TextImport result = watcher->result();
            if (!result.error.isEmpty())
                QMessageBox::warning(this, tr("Ошибка импорта"), result.error);
            else
                finishFileImport(result.books);
        }
        progress->deleteLater();
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run(parseBooks, path));
    progress->show();
}

// Сообщаем об успехе только после атомарной замены файла через QSaveFile.
void MainWindow::finishFileExport(const QString &path, const QByteArray &contents, const QString &message)
{
    QString error;
    if (!writeExportFile(path, contents, error)) {
        QMessageBox::warning(this, tr("Ошибка экспорта"), error);
        return;
    }
    showTemporaryStatus(message, SUCCESS_STATUS_MS);
}

// Выгружаем всю исходную модель, а не только видимые строки.
void MainWindow::exportJson()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("Экспорт каталога"), {},
                                                     tr("JSON (*.json)"));
    if (path.isEmpty())
        return;
    const QByteArray contents = CatalogJson::encode(catalogSnapshot());
    finishFileExport(path, contents, tr("JSON сохранён"));
}

// Проверяем документ целиком, прежде чем передать его одной партией.
void MainWindow::importJson()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Импорт каталога"), {},
                                                     tr("JSON (*.json)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Ошибка чтения"), file.errorString());
        return;
    }
    const auto decoded = CatalogJson::decode(file.readAll());
    if (decoded.status != CatalogJson::Status::Ok) {
        const QString detail = decoded.status == CatalogJson::Status::InvalidBook
            ? tr("Проверьте книгу №%1.").arg(decoded.failedRow)
            : tr("Ожидается JSON каталога версии 1.");
        QMessageBox::warning(this, tr("Ошибка формата"), detail);
        return;
    }
    finishFileImport(decoded.books);
}

// CSV с двойными кавычками: запятые внутри поля не разделяют колонки.
namespace {
// Удваиваем кавычки внутри значения, затем заключаем всё значение в кавычки.
QString csvCell(QString value)
{
    value.replace(u'"', QStringLiteral("\"\""));
    return u'"' + value + u'"';
}

// Внутри поля в кавычках разделители считаются частью текста.
bool readCsv(const QString &source, QList<QStringList> &rows)
{
    QString field;
    QStringList row;
    enum State { Start, Bare, Quote, Closed } state=Start;
    for(qsizetype i=0;i<source.size();++i) {
        const auto c=source[i];
        if(state==Quote) {
            if(c==u'"') {
                if(i+1<source.size() && source[i+1]==u'"') { field+=u'"'; ++i; }
                else state=Closed;
            } else field+=c;
            continue;
        }
        if(c==u',' || c==u'\r' || c==u'\n') {
            row.append(field); field.clear(); state=Start;
            if(c!=u',') {
                if(c==u'\r' && i+1<source.size() && source[i+1]==u'\n') ++i;
                rows.append(row); row.clear();
            }
            continue;
        }
        if(c==u'"' && state==Start) { state=Quote; continue; }
        if(c==u'"' || state==Closed) return false;
        field+=c; state=Bare;
    }
    if(state==Quote) return false;
    if(state!=Start || !row.isEmpty()) { row.append(field); rows.append(row); }
    return true;
}
}

// Заключаем текстовые поля в кавычки и сохраняем весь каталог в CSV с кодировкой UTF-8.
void MainWindow::exportCsv()
{
    const auto path=QFileDialog::getSaveFileName(this,tr("Экспорт каталога"),{},tr("CSV (*.csv)"));
    if(path.isEmpty()) return;
    QByteArray bytes(CSV_HEADER);
    bytes += CSV_LINE_ENDING;
    for (const auto &b : catalogSnapshot()) {
        bytes+=(QStringList{csvCell(b.title),csvCell(b.author),csvCell(b.genre),QString::number(b.rating)}.join(u',')+QString::fromLatin1(CSV_LINE_ENDING)).toUtf8();
    }
    finishFileExport(path, bytes, tr("CSV сохранён"));
}

// Проверяем заголовок и все строки до передачи пакета в хранилище.
void MainWindow::importCsv()
{
    const auto path=QFileDialog::getOpenFileName(this,tr("Импорт каталога"),{},tr("CSV (*.csv)"));
    if(path.isEmpty()) return;
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly)) { QMessageBox::warning(this,tr("Ошибка чтения"),f.errorString()); return; }
    QString text=QString::fromUtf8(f.readAll());
    if (text.startsWith(QChar::ByteOrderMark))
        text.remove(0, 1);
    QList<QStringList> rows;
    if(!readCsv(text,rows) || rows.isEmpty() || rows.constFirst() != QString::fromLatin1(CSV_HEADER).split(u',')) {
        QMessageBox::warning(this,tr("Ошибка формата"),tr("Ожидается CSV с заголовком title,author,genre,rating.")); return;
    }
    QList<Book> books;
    for(qsizetype i=1;i<rows.size();++i) {
        const auto book = parseTextBook(rows.at(i));
        if (!book) {
            QMessageBox::warning(this,tr("Ошибка формата"),tr("Проверьте запись №%1. Каталог не изменён.").arg(i));
            return;
        }
        books.append(*book);
    }
    finishFileImport(books);
}

