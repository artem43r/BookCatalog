#include "mainwindow.h"

#include <QAction>
#include <QApplication>
#include <QKeyEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTableView>
#include <QComboBox>
#include <QFormLayout>
#include <QFont>
#include <QFile>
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

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Каталог книг"));
    resize(850, 600);
    createActions();
    createMenus();
    createToolBar();
    createModel();
    createCentralWidget();
    qApp->installEventFilter(this);

    m_statusTimer.setSingleShot(true);
    connect(&m_statusTimer, &QTimer::timeout, this, [this] {
        statusBar()->clearMessage();
    });

    statusBar()->showMessage(QStringLiteral("Каталог готов."));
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
    connect(m_newAction, &QAction::triggered, this, [this] { editBook(); });
    m_newAction->setToolTip(tr("Новая книга (Ctrl+N)"));
    m_deleteAction = new QAction(QStringLiteral("Удалить книгу"), this);
    m_deleteAction->setToolTip(tr("Удалить книгу (Ctrl+D)"));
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
    fileMenu->addAction(tr("Экспорт JSON…"), this, &MainWindow::exportJson);
    fileMenu->addSeparator();
    fileMenu->addAction(m_exitAction);

    QMenu *editMenu = menuBar()->addMenu(QStringLiteral("Правка"));
    editMenu->addAction(m_deleteAction);
    editMenu->addAction(m_clearAction);
    editMenu->addAction(m_searchAction);

    QMenu *helpMenu = menuBar()->addMenu(QStringLiteral("Справка"));
    helpMenu->addAction(m_aboutAction);
    auto *theme = menuBar()->addMenu(tr("Вид"))->addAction(tr("Тёмная тема"));
    theme->setCheckable(true);
    connect(theme, &QAction::toggled, this, [this](bool dark) {
        QFile style(QStringLiteral(":/dark.qss"));
        setStyleSheet(dark && style.open(QIODevice::ReadOnly) ? QString::fromUtf8(style.readAll()) : QString());
    });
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
    m_search->setPlaceholderText(QStringLiteral("Поиск по названию, автору и жанру"));
    rootLayout->addWidget(m_search);
    m_proxy = new QSortFilterProxyModel(this);
    m_proxy->setSourceModel(m_books);
    m_proxy->setFilterKeyColumn(-1);
    m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    connect(m_search, &QLineEdit::textChanged, m_proxy, &QSortFilterProxyModel::setFilterFixedString);

    m_table = new QTableView(central);
    m_table->setModel(m_proxy);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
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

void MainWindow::createModel()
{
    auto *model = new QStandardItemModel(0, 4, this);
    model->setHorizontalHeaderLabels({tr("Название"), tr("Автор"), tr("Жанр"), tr("Рейтинг")});
    m_books = model;
    appendBooks({
        {tr("Дюна"), tr("Фрэнк Герберт"), tr("Фантастика"), 5},
        {tr("Солярис"), tr("Станислав Лем"), tr("Фантастика"), 5},
        {tr("Хоббит"), tr("Джон Толкин"), tr("Фэнтези"), 5},
        {tr("Десять негритят"), tr("Агата Кристи"), tr("Детектив"), 4},
        {tr("Отцы и дети"), tr("Иван Тургенев"), tr("Роман"), 4}
    });
}

Book MainWindow::bookAt(int row) const
{
    return {m_books->index(row, 0).data().toString(), m_books->index(row, 1).data().toString(),
            m_books->index(row, 2).data().toString(), m_books->index(row, 3).data().toInt()};
}

void MainWindow::storeBook(const Book &book, int row)
{
    if (row < 0) {
        appendBooks({book});
        return;
    }
    m_books->setData(m_books->index(row, 0), book.title);
    m_books->setData(m_books->index(row, 1), book.author);
    m_books->setData(m_books->index(row, 2), book.genre);
    m_books->setData(m_books->index(row, 3), book.rating);
}

bool MainWindow::appendBooks(const QList<Book> &books)
{
    auto *model = static_cast<QStandardItemModel *>(m_books);
    for (const auto &book : books) {
        auto *rating = new QStandardItem;
        rating->setData(book.rating, Qt::DisplayRole);
        model->appendRow({new QStandardItem(book.title), new QStandardItem(book.author),
                          new QStandardItem(book.genre), rating});
    }
    return true;
}

void MainWindow::editBook(int sourceRow)
{
    const Book book = sourceRow < 0 ? Book{} : bookAt(sourceRow);
    QDialog dialog(this);
    dialog.setWindowTitle(sourceRow < 0 ? tr("Новая книга") : tr("Редактирование книги"));
    auto *layout = new QFormLayout(&dialog);
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto *title = new QLineEdit(book.title, &dialog);
    auto *author = new QLineEdit(book.author, &dialog);
    auto *genre = new QComboBox(&dialog);
    genre->setEditable(true);
    genre->addItems({tr("Фантастика"), tr("Фэнтези"), tr("Роман"), tr("Детектив"), tr("Другое")});
    if (!book.genre.isEmpty())
        genre->setCurrentText(book.genre);
    auto *rating = new QSpinBox(&dialog);
    rating->setRange(1, 5);
    rating->setValue(book.rating);
    layout->addRow(tr("Название"), title);
    layout->addRow(tr("Автор"), author);
    layout->addRow(tr("Жанр"), genre);
    layout->addRow(tr("Рейтинг"), rating);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (title->text().trimmed().isEmpty() || author->text().trimmed().isEmpty()
            || genre->currentText().trimmed().isEmpty()) {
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
        storeBook({title->text().trimmed(), author->text().trimmed(),
                   genre->currentText().trimmed(), rating->value()}, sourceRow);
        showTemporaryStatus(tr("Книга сохранена"), 3000);
    }
}

void MainWindow::deleteSelected()
{
    const auto index = m_proxy->mapToSource(m_table->currentIndex());
    if (!index.isValid())
        return;
    if (QMessageBox::question(this, tr("Удаление"), tr("Удалить выбранную книгу?")) == QMessageBox::Yes)
        m_books->removeRow(index.row());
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
