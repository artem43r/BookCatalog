#include "mainwindow.h"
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
#include <QSortFilterProxyModel>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QCloseEvent>
#include <QDir>
#include <QSettings>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlTableModel>
#include <QStandardPaths>
#include <QTableView>
#include <QComboBox>
#include <QFormLayout>
#include <QFont>
#include <QFile>
#include <QFileInfo>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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
#include <QPainter>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>

class CatalogFilter : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    void setGenre(const QString &genre)
    {
        m_genre = genre;
        invalidate();
    }

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override
    {
        const auto genre = sourceModel()->index(row, 2, parent).data().toString();
        if (!m_genre.isEmpty() && genre != m_genre)
            return false;
        const auto query = filterRegularExpression();
        for (int column = 0; column < 3; ++column) {
            if (query.match(sourceModel()->index(row, column, parent).data().toString()).hasMatch())
                return true;
        }
        return false;
    }

private:
    QString m_genre;
};

class GenreChart : public QWidget
{
public:
    explicit GenreChart(QAbstractItemModel *model, QWidget *parent)
        : QWidget(parent), m_model(model)
    {
        setMinimumHeight(130);
        const auto redraw = [this] { update(); };
        connect(model, &QAbstractItemModel::dataChanged, this, redraw);
        connect(model, &QAbstractItemModel::rowsInserted, this, redraw);
        connect(model, &QAbstractItemModel::rowsRemoved, this, redraw);
        connect(model, &QAbstractItemModel::modelReset, this, redraw);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(8, 18, tr("Книги по жанрам"));

        QMap<QString, int> counts;
        int maximum = 1;
        for (int row = 0; row < m_model->rowCount(); ++row) {
            const QString genre = m_model->index(row, 2).data().toString();
            maximum = qMax(maximum, ++counts[genre]);
        }
        if (counts.isEmpty()) {
            painter.drawText(8, 42, tr("Нет книг"));
            return;
        }

        const int shown = qMin(5, int(counts.size()));
        const int lineHeight = (height() - 28) / shown;
        const int barStart = width() / 3;
        const int barWidth = qMax(1, width() - barStart - 45);
        int row = 0;
        for (auto it = counts.cbegin(); it != counts.cend() && row < shown; ++it, ++row) {
            const int y = 24 + row * lineHeight;
            painter.drawText(QRect(8, y, barStart - 14, lineHeight), Qt::AlignVCenter,
                             fontMetrics().elidedText(it.key(), Qt::ElideRight, barStart - 14));
            const int span = qMax(2, barWidth * it.value() / maximum);
            painter.fillRect(QRect(barStart, y + 3, span, lineHeight - 6),
                             palette().brush(QPalette::Highlight));
            painter.drawText(QRect(barStart + span + 5, y, 35, lineHeight),
                             Qt::AlignVCenter, QString::number(it.value()));
        }
    }

private:
    QAbstractItemModel *m_model;
};

MainWindow::MainWindow(QWidget *parent, const QString &databasePath)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Каталог книг"));
    resize(850, 600);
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

MainWindow::~MainWindow()
{
    m_proxy->setSourceModel(nullptr);
    delete m_books;
    QSqlDatabase::removeDatabase(QStringLiteral("book-catalog"));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    QSettings settings;
    settings.setValue(QStringLiteral("windowGeometry"), saveGeometry());
    settings.setValue(QStringLiteral("darkTheme"), m_dark);
    QMainWindow::closeEvent(event);
}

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
        QList<Book> books;
        for (int i=0; i<m_books->rowCount(); ++i) books.append(bookAt(i));
        syncCatalog(this, books, [this](const QList<Book> &incoming) { return appendBooks(incoming); });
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
    auto *bookLookup = service->addAction(tr("Найти книгу по ISBN…"), this, [this] { editBook(-1, true); });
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

void MainWindow::applyTheme(bool dark)
{
    m_dark = dark;
    QFile style(QStringLiteral(":/dark.qss"));
    setStyleSheet(dark && style.open(QIODevice::ReadOnly) ? QString::fromUtf8(style.readAll()) : QString());
}

void MainWindow::createToolBar()
{
    QToolBar *toolBar = addToolBar(QStringLiteral("Основные действия"));
    toolBar->setMovable(false);
    toolBar->addAction(m_newAction);
    toolBar->addAction(m_deleteAction);
    toolBar->addAction(m_searchAction);
}

void MainWindow::createCentralWidget()
{
    QWidget *central = new QWidget(this);
    setCentralWidget(central);

    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(18, 18, 18, 18);
    rootLayout->setSpacing(12);

    auto *heading = new QLabel(QStringLiteral("Каталог книг"), central);
    QFont headingFont = heading->font();
    headingFont.setPointSize(18);
    headingFont.setBold(true);
    heading->setFont(headingFont);
    rootLayout->addWidget(heading);

    m_search = new QLineEdit(central);
    m_search->setObjectName(QStringLiteral("catalogSearch"));
    m_search->setPlaceholderText(QStringLiteral("Поиск по названию, автору и жанру"));
    auto *filters = new QHBoxLayout;
    filters->addWidget(m_search, 1);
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

    const auto refreshGenres = [this] {
        const auto previous = m_filterGenre->currentData().toString();
        QSet<QString> distinct;
        for (int row = 0; row < m_books->rowCount(); ++row)
            distinct.insert(m_books->index(row, 2).data().toString());
        auto genres = distinct.values();
        genres.sort(Qt::CaseInsensitive);
        const QSignalBlocker guard(m_filterGenre);
        m_filterGenre->clear();
        m_filterGenre->addItem(tr("Все жанры"), QString());
        for (const auto &genre : genres)
            m_filterGenre->addItem(genre, genre);
        m_filterGenre->setCurrentIndex(qMax(0, m_filterGenre->findData(previous)));
        m_proxy->setGenre(m_filterGenre->currentData().toString());
    };
    connect(m_books, &QAbstractItemModel::modelReset, this, refreshGenres);
    connect(m_books, &QAbstractItemModel::rowsInserted, this, refreshGenres);
    connect(m_books, &QAbstractItemModel::rowsRemoved, this, refreshGenres);
    refreshGenres();

    m_table = new QTableView(central);
    m_table->setObjectName(QStringLiteral("catalogTable"));
    m_table->setModel(m_proxy);
    m_table->hideColumn(4);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    // Preserve the order loaded from SQLite until the user picks a column.
    m_table->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder);
    m_table->setSortingEnabled(true);

    connect(m_table, &QTableView::doubleClicked, this, [this](const QModelIndex &index) {
        editBook(m_proxy->mapToSource(index).row());
    });
    rootLayout->addWidget(m_table, 1);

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
    QSqlQuery schema(db);
    const bool ready = opened && schema.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS books (title TEXT NOT NULL, author TEXT NOT NULL, "
        "genre TEXT NOT NULL, rating INTEGER NOT NULL CHECK (rating BETWEEN 1 AND 5), "
        "id INTEGER PRIMARY KEY)"));
    auto *model = new QSqlTableModel(this, db);
    m_books = model;
    if (!ready) {
        qCritical("Не удалось открыть хранилище SQLite");
        const QString detail = opened ? schema.lastError().text() : db.lastError().text();
        QMessageBox::critical(this, tr("Хранилище недоступно"),
                              tr("Не удалось открыть базу каталога. %1").arg(detail));
        return;
    }
    model->setTable(QStringLiteral("books"));
    model->setHeaderData(0, Qt::Horizontal, tr("Название"));
    model->setHeaderData(1, Qt::Horizontal, tr("Автор"));
    model->setHeaderData(2, Qt::Horizontal, tr("Жанр"));
    model->setHeaderData(3, Qt::Horizontal, tr("Рейтинг"));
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

Book MainWindow::bookAt(int row) const
{
    return {m_books->index(row, 0).data().toString(), m_books->index(row, 1).data().toString(),
            m_books->index(row, 2).data().toString(), m_books->index(row, 3).data().toInt()};
}

bool MainWindow::storeBook(const Book &book, std::optional<qint64> bookId)
{
    return writeBooks({book}, bookId);
}

bool MainWindow::appendBooks(const QList<Book> &books)
{
    return writeBooks(books);
}

bool MainWindow::writeBooks(const QList<Book> &books, std::optional<qint64> bookId)
{
    if (books.isEmpty())
        return true;
    Q_ASSERT(m_books);
    for (const auto &book : books) {
        if (!BookValidation::isValid(book)) {
            qWarning("Проверка полей книги не пройдена");
            QMessageBox::warning(this,tr("Проверьте поля"),tr("Нужны название, автор и жанр в одну строку, рейтинг от 1 до 5."));
            return false;
        }
    }
    auto db = static_cast<QSqlTableModel *>(m_books)->database();
    if (!db.transaction()) {
        qWarning() << "Ошибка транзакции:" << db.lastError().text();
        QMessageBox::warning(this, tr("Ошибка записи"), db.lastError().text());
        return false;
    }

    QSqlQuery write(db);
    const bool prepared = write.prepare(!bookId
        ? QStringLiteral("INSERT INTO books(title, author, genre, rating) VALUES(?, ?, ?, ?)")
        : QStringLiteral("UPDATE books SET title=?, author=?, genre=?, rating=? WHERE id=?"));
    if (!prepared) {
        db.rollback();
        QMessageBox::warning(this, tr("Ошибка запроса"), write.lastError().text());
        return false;
    }

    for (const Book &book : books) {
        write.bindValue(0, book.title);
        write.bindValue(1, book.author);
        write.bindValue(2, book.genre);
        write.bindValue(3, book.rating);
        if (bookId)
            write.bindValue(4, QVariant::fromValue(*bookId));
        if (!write.exec()) {
            db.rollback();
            qWarning() << "Ошибка сохранения:" << write.lastError().text();
            QMessageBox::warning(this, tr("Ошибка сохранения"), write.lastError().text());
            return false;
        }
        if (bookId && write.numRowsAffected() != 1) {
            db.rollback();
            reloadBooks();
            QMessageBox::warning(this, tr("Ошибка сохранения"), tr("Этой книги больше нет в каталоге."));
            return false;
        }
    }

    if (!db.commit()) {
        const QString error = db.lastError().text();
        db.rollback();
        QMessageBox::warning(this, tr("Ошибка транзакции"), error);
        return false;
    }
    reloadBooks();
    qInfo() << "Сохранены книги:" << books.size();
    return true;
}

void MainWindow::editBook(int sourceRow, bool focusIsbn)
{
    std::optional<qint64> bookId;
    if (sourceRow >= 0) {
        bool ok = false;
        const qint64 id = m_books->index(sourceRow, 4).data().toLongLong(&ok);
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
    rating->setRange(1, 5);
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
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!BookValidation::isValid({title->text().trimmed(), author->text().trimmed(), genre->currentText().trimmed(), rating->value()})) {
            qWarning("Неверные поля в форме книги");
            QMessageBox::warning(&dialog, tr("Проверьте поля"), tr("Укажите название, автора и жанр."));
            return;
        }
        dialog.accept();
    });
    dialog.setWindowOpacity(0.0);
    QPropertyAnimation fade(&dialog, "windowOpacity");
    fade.setDuration(220);
    fade.setStartValue(0.0);
    fade.setEndValue(1.0);
    fade.start();
    if (dialog.exec() == QDialog::Accepted) {
        if (storeBook({title->text().trimmed(), author->text().trimmed(),
                       genre->currentText().trimmed(), rating->value()}, bookId))
            showTemporaryStatus(tr("Книга сохранена"), 3000);
    }
}

void MainWindow::deleteSelected()
{
    const auto index = m_proxy->mapToSource(m_table->currentIndex());
    if (!index.isValid())
        return;
    const QVariant id = m_books->index(index.row(), 4).data();
    if (QMessageBox::question(this, tr("Удаление"), tr("Удалить выбранную книгу?")) != QMessageBox::Yes)
        return;

    QSqlQuery query(static_cast<QSqlTableModel *>(m_books)->database());
    query.prepare(QStringLiteral("DELETE FROM books WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        qWarning() << "Ошибка удаления:" << query.lastError().text();
        QMessageBox::warning(this, tr("Ошибка удаления"), query.lastError().text());
        return;
    }
    if (query.numRowsAffected() != 1) {
        reloadBooks();
        QMessageBox::warning(this, tr("Ошибка удаления"), tr("Этой книги больше нет в каталоге."));
        return;
    }
    reloadBooks();
    qInfo() << "Книга удалена, ID:" << id;
    showTemporaryStatus(tr("Книга удалена"), 3000);
}

void MainWindow::clearForm()
{
    m_search->clear();
}

void MainWindow::showSearch()
{
    m_search->setFocus();
    m_search->selectAll();
}

void MainWindow::showTemporaryStatus(const QString &message, int durationMs)
{
    auto *bar = statusBar();
    bar->showMessage(message);
    auto *effect = new QGraphicsOpacityEffect(bar);
    bar->setGraphicsEffect(effect);
    auto *fade = new QPropertyAnimation(effect, "opacity", effect);
    fade->setDuration(220);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->start(QAbstractAnimation::DeleteWhenStopped);
    m_statusTimer.start(durationMs);
}

void MainWindow::showAbout()
{
    QMessageBox::about(this, QStringLiteral("О программе"),
        QStringLiteral("Каталог книг\nУчебный сквозной проект на Qt Widgets и C++.\n\nСписок книг с поиском и редактированием."));
}

namespace {
struct TextImport
{
    QList<Book> books;
    QString error;
};

void parseBooks(QPromise<TextImport> &promise, const QString &path)
{
    promise.setProgressRange(0, 100);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        promise.addResult(TextImport{{}, file.errorString()});
        return;
    }
    const qint64 size = qMax<qint64>(1, file.size());
    TextImport result;
    int previous = 0;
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
        bool validRating = false;
        const int rating = parts.size() == 4 ? parts[3].toInt(&validRating) : 0;
        if (parts.size() != 4 || parts[0].trimmed().isEmpty() || parts[1].trimmed().isEmpty()
            || parts[2].trimmed().isEmpty() || !validRating || rating < 1 || rating > 5) {
            promise.addResult(TextImport{{}, QObject::tr("Ошибка формата в строке %1").arg(line)});
            return;
        }
        result.books.append({parts[0].trimmed(), parts[1].trimmed(), parts[2].trimmed(), rating});
        const int progress = int(100.0 * file.pos() / size);
        if (progress != previous) {
            promise.setProgressValue(progress);
            previous = progress;
        }
    }
    promise.setProgressValue(100);
    promise.addResult(std::move(result));
}
}

void MainWindow::importText()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Импорт списка книг"), {},
                                                     tr("Табличный текст (*.tsv *.txt)"));
    if (path.isEmpty())
        return;

    auto *watcher = new QFutureWatcher<TextImport>(this);
    auto *progress = new QProgressDialog(tr("Чтение списка книг…"), tr("Отмена"), 0, 100, this);
    progress->setWindowModality(Qt::WindowModal);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    progress->setMinimumDuration(0);
    connect(progress, &QProgressDialog::canceled, watcher, &QFutureWatcher<TextImport>::cancel);
    connect(watcher, &QFutureWatcher<TextImport>::progressValueChanged, progress,
            &QProgressDialog::setValue);
    connect(watcher, &QFutureWatcher<TextImport>::finished, this, [this, watcher, progress] {
        progress->hide();
        if (!watcher->isCanceled() && watcher->future().resultCount()) {
            const TextImport result = watcher->result();
            if (!result.error.isEmpty())
                QMessageBox::warning(this, tr("Ошибка импорта"), result.error);
            else if (appendBooks(result.books))
                showTemporaryStatus(tr("Импортировано книг: %1").arg(result.books.size()), 4500);
        }
        progress->deleteLater();
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run(parseBooks, path));
    progress->show();
}

void MainWindow::exportJson()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("Экспорт каталога"), {},
                                                     tr("JSON (*.json)"));
    if (path.isEmpty())
        return;
    QJsonArray rows;
    for (int row = 0; row < m_books->rowCount(); ++row) {
        const Book book = bookAt(row);
        rows.append(QJsonObject{{"title", book.title}, {"author", book.author},
                                {"genre", book.genre}, {"rating", book.rating}});
    }
    const QByteArray contents = QJsonDocument(QJsonObject{{"version", 1}, {"books", rows}}).toJson();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(contents) != contents.size() || !file.commit()) {
        QMessageBox::warning(this, tr("Ошибка экспорта"), file.errorString());
        return;
    }
    showTemporaryStatus(tr("JSON сохранён"), 3000);
}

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
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    const auto object = document.object();
    const auto rows = object.value("books");
    if (error.error != QJsonParseError::NoError || object.value("version").toInt() != 1
        || !rows.isArray()) {
        QMessageBox::warning(this, tr("Ошибка формата"), tr("Ожидается JSON каталога версии 1."));
        return;
    }
    QList<Book> books;
    for (const auto &row : rows.toArray()) {
        const auto item = row.toObject();
        const Book book{item.value("title").toString().trimmed(), item.value("author").toString().trimmed(),
                        item.value("genre").toString().trimmed(), item.value("rating").toInt()};
        if (book.title.isEmpty() || book.author.isEmpty() || book.genre.isEmpty()
            || book.rating < 1 || book.rating > 5) {
            QMessageBox::warning(this, tr("Ошибка формата"), tr("Проверьте книгу №%1.").arg(books.size() + 1));
            return;
        }
        books.append(book);
    }
    if (appendBooks(books))
        showTemporaryStatus(tr("Импортировано книг: %1").arg(books.size()), 4500);
}

// CSV с двойными кавычками: запятые внутри поля не разделяют колонки.
namespace {
QString csvCell(QString value)
{
    value.replace(u'"', QStringLiteral("\"\""));
    return u'"' + value + u'"';
}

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

void MainWindow::exportCsv()
{
    const auto path=QFileDialog::getSaveFileName(this,tr("Экспорт каталога"),{},tr("CSV (*.csv)"));
    if(path.isEmpty()) return;
    QByteArray bytes("title,author,genre,rating\r\n");
    for(int i=0;i<m_books->rowCount();++i) {
        const auto b=bookAt(i);
        bytes+=(QStringList{csvCell(b.title),csvCell(b.author),csvCell(b.genre),QString::number(b.rating)}.join(u',')+QStringLiteral("\r\n")).toUtf8();
    }
    QSaveFile f(path);
    if(!f.open(QIODevice::WriteOnly) || f.write(bytes)!=bytes.size() || !f.commit()) {
        QMessageBox::warning(this,tr("Ошибка экспорта"),f.errorString()); return;
    }
    showTemporaryStatus(tr("CSV сохранён"),3000);
}

void MainWindow::importCsv()
{
    const auto path=QFileDialog::getOpenFileName(this,tr("Импорт каталога"),{},tr("CSV (*.csv)"));
    if(path.isEmpty()) return;
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly)) { QMessageBox::warning(this,tr("Ошибка чтения"),f.errorString()); return; }
    QString text=QString::fromUtf8(f.readAll());
    if(text.startsWith(QChar(0xFEFF))) text.remove(0,1);
    QList<QStringList> rows;
    if(!readCsv(text,rows) || rows.isEmpty() || rows[0]!=QStringList{"title","author","genre","rating"}) {
        QMessageBox::warning(this,tr("Ошибка формата"),tr("Ожидается CSV с заголовком title,author,genre,rating.")); return;
    }
    QList<Book> books;
    for(qsizetype i=1;i<rows.size();++i) {
        const auto &r=rows[i];
        bool ok=false;
        const int rating=r.size()==4 ? r[3].toInt(&ok) : 0;
        if(!ok || rating<1 || rating>5 || r[0].trimmed().isEmpty() || r[1].trimmed().isEmpty() || r[2].trimmed().isEmpty()) {
            QMessageBox::warning(this,tr("Ошибка формата"),tr("Проверьте запись №%1. Каталог не изменён.").arg(i)); return;
        }
        books.append({r[0].trimmed(),r[1].trimmed(),r[2].trimmed(),rating});
    }
    if(appendBooks(books)) showTemporaryStatus(tr("Импортировано книг: %1").arg(books.size()),4500);
}

