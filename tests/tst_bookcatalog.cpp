#include "mainwindow.h"
#include "catalogjson.h"
#include "catalogcolumns.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTableView>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

namespace {
// Работаем с настоящим диалогом через его поля и при необходимости перехватываем предупреждение.
bool fillBookDialog(MainWindow &window, const Book &book, QAction *add,
                    QTableView *table = nullptr, const QModelIndex &editIndex = {},
                    QString *warning = nullptr)
{
    bool handled = false;
    QTimer::singleShot(0, &window, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto *title = dialog->findChild<QLineEdit *>(QStringLiteral("bookTitle"));
        auto *author = dialog->findChild<QLineEdit *>(QStringLiteral("bookAuthor"));
        auto *genre = dialog->findChild<QComboBox *>(QStringLiteral("bookGenre"));
        auto *rating = dialog->findChild<QSpinBox *>(QStringLiteral("bookRating"));
        auto *buttons = dialog->findChild<QDialogButtonBox *>();
        if (!title || !author || !genre || !rating || !buttons
            || !buttons->button(QDialogButtonBox::Save)) {
            dialog->reject();
            return;
        }
        title->setText(book.title);
        author->setText(book.author);
        genre->setEditText(book.genre);
        rating->setValue(book.rating);
        handled = true;
        if (warning) {
            QTimer::singleShot(0, &window, [warning] {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                    *warning = box->text();
                    box->accept();
                }
            });
        }
        buttons->button(QDialogButtonBox::Save)->click();
    });
    if (add)
        add->trigger();
    else if (!QMetaObject::invokeMethod(table, "doubleClicked", Qt::DirectConnection,
                                        Q_ARG(QModelIndex, editIndex)))
        return false;
    return handled;
}
}

// Проверяем сценарии каталога на временных базах SQLite.
class BookCatalogTest : public QObject
{
    Q_OBJECT

private slots:
    // До тестов интерфейса перенаправляем настройки и проверяем наличие драйвера SQLite.
    void initTestCase()
    {
        QVERIFY(m_settings.isValid());
        QCoreApplication::setOrganizationName(QStringLiteral("BookCatalogTests"));
        QCoreApplication::setApplicationName(QStringLiteral("BookCatalogTests"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, m_settings.path());
        QVERIFY(QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE")));
    }

    // Проверяем границы рейтинга, строки из пробелов и многострочный ввод.
    void validation_data()
    {
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("author");
        QTest::addColumn<QString>("genre");
        QTest::addColumn<int>("rating");
        QTest::addColumn<bool>("valid");

        const QString name = QStringLiteral("Книга");
        const QString person = QStringLiteral("Автор");
        const QString customGenre = QStringLiteral("Научпоп");
        QTest::newRow("minimum-rating") << name << person << customGenre << 1 << true;
        QTest::newRow("maximum-rating") << name << person << customGenre << 5 << true;
        QTest::newRow("empty-title") << QString() << person << customGenre << 3 << false;
        QTest::newRow("blank-author") << name << QStringLiteral(" \t ") << customGenre << 3 << false;
        QTest::newRow("blank-unicode-genre") << name << person << QString(QChar(0x00a0)) << 3 << false;
        QTest::newRow("multiline-title") << QStringLiteral("Line 1\nLine 2") << person << customGenre << 3 << false;
        QTest::newRow("zero-rating") << name << person << customGenre << 0 << false;
        QTest::newRow("high-rating") << name << person << customGenre << 6 << false;
    }

    void validation()
    {
        QFETCH(QString, title);
        QFETCH(QString, author);
        QFETCH(QString, genre);
        QFETCH(int, rating);
        QFETCH(bool, valid);
        QCOMPARE(BookValidation::isValid({title, author, genre, rating}), valid);
    }

    // Проверяем, какая запись стоит за строкой фильтра, и повторно открываем ту же базу.
    void crudSearchGenreAndPersistence()
    {
        QTemporaryDir dbDir;
        QVERIFY(dbDir.isValid());
        const QString path = dbDir.filePath(QStringLiteral("catalog.sqlite"));
        const Book original{QStringLiteral("Звёзды [А]"), QStringLiteral("Тестовый Автор"),
                            QStringLiteral("Авторский жанр"), 2};
        const Book edited{QStringLiteral("Звёзды [Б]"), QStringLiteral("Тестовый Автор"),
                          QStringLiteral("Фантастика"), 5};
        int baseline = -1;

        {
            MainWindow window(nullptr, path);
            auto *table = window.findChild<QTableView *>(QStringLiteral("catalogTable"));
            auto *search = window.findChild<QLineEdit *>(QStringLiteral("catalogSearch"));
            auto *genres = window.findChild<QComboBox *>(QStringLiteral("catalogGenreFilter"));
            auto *add = window.findChild<QAction *>(QStringLiteral("newBookAction"));
            QVERIFY(table && search && genres && add);
            auto *model = table->model();
            baseline = model->rowCount();
            QVERIFY(baseline > 0);
            QVERIFY(fillBookDialog(window, original, add));
            QCOMPARE(model->rowCount(), baseline + 1);

            search->setText(QStringLiteral("ТЕСТОВЫЙ АВТОР"));
            QCOMPARE(model->rowCount(), 1);
            search->setText(QStringLiteral("[А]")); // Буквальный поиск, а не регулярное выражение.
            QCOMPARE(model->rowCount(), 1);
            QCOMPARE(model->index(0, CatalogColumns::TITLE).data().toString(), original.title);
            const int customGenre = genres->findData(original.genre);
            QVERIFY(customGenre > 0);
            genres->setCurrentIndex(customGenre);
            search->clear();
            QCOMPARE(model->rowCount(), 1);

            // Первая видимая строка не совпадает с первой строкой SQLite.
            QVERIFY(fillBookDialog(window, edited, nullptr, table, model->index(0, CatalogColumns::TITLE)));
            QCOMPARE(genres->findData(original.genre), -1);
            QCOMPARE(genres->currentIndex(), 0);
            QCOMPARE(model->rowCount(), baseline + 1);
            search->setText(original.title);
            QCOMPARE(model->rowCount(), 0);
            search->setText(edited.title);
            QCOMPARE(model->rowCount(), 1);
            QCOMPARE(model->index(0, CatalogColumns::RATING).data().toInt(), edited.rating);
        }

        {
            MainWindow window(nullptr, path);
            auto *table = window.findChild<QTableView *>(QStringLiteral("catalogTable"));
            auto *search = window.findChild<QLineEdit *>(QStringLiteral("catalogSearch"));
            auto *remove = window.findChild<QAction *>(QStringLiteral("deleteBookAction"));
            QVERIFY(table && search && remove);
            search->setText(edited.title);
            auto *model = table->model();
            QCOMPARE(model->rowCount(), 1);
            QCOMPARE(model->index(0, CatalogColumns::AUTHOR).data().toString(), edited.author);
            QCOMPARE(model->index(0, CatalogColumns::GENRE).data().toString(), edited.genre);
            QCOMPARE(model->index(0, CatalogColumns::RATING).data().toInt(), edited.rating);
            table->setCurrentIndex(model->index(0, CatalogColumns::TITLE));

            QTimer::singleShot(0, &window, [] {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                    if (auto *button = box->button(QMessageBox::No))
                        button->click();
                    else
                        box->reject();
                }
            });
            remove->trigger();
            QCOMPARE(model->rowCount(), 1);

            QTimer::singleShot(0, &window, [] {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                    if (auto *button = box->button(QMessageBox::Yes))
                        button->click();
                    else
                        box->reject();
                }
            });
            remove->trigger();
            QCOMPARE(model->rowCount(), 0);
        }

        {
            MainWindow window(nullptr, path);
            auto *table = window.findChild<QTableView *>(QStringLiteral("catalogTable"));
            auto *search = window.findChild<QLineEdit *>(QStringLiteral("catalogSearch"));
            QVERIFY(table && search);
            QCOMPARE(table->model()->rowCount(), baseline);
            search->setText(edited.title);
            QCOMPARE(table->model()->rowCount(), 0);
        }
    }

    // Рейтинг сортируется как число, а исходные идентификаторы книг сохраняются.
    void sortsColumnsAndKeepsBookIdentity()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MainWindow window(nullptr, dir.filePath(QStringLiteral("sort.sqlite")));
        auto *table = window.findChild<QTableView *>(QStringLiteral("catalogTable"));
        auto *search = window.findChild<QLineEdit *>(QStringLiteral("catalogSearch"));
        auto *add = window.findChild<QAction *>(QStringLiteral("newBookAction"));
        QVERIFY(table && search && add);
        QVERIFY(table->isSortingEnabled());

        const Book alpha{QStringLiteral("SortCheck Alpha"), QStringLiteral("A"),
                         QStringLiteral("Test"), 5};
        const Book zulu{QStringLiteral("SortCheck Zulu"), QStringLiteral("Z"),
                        QStringLiteral("Test"), 1};
        QVERIFY(fillBookDialog(window, alpha, add));
        QVERIFY(fillBookDialog(window, zulu, add));
        search->setText(QStringLiteral("SortCheck"));
        auto *model = table->model();
        QCOMPARE(model->rowCount(), 2);

        table->sortByColumn(CatalogColumns::TITLE, Qt::AscendingOrder);
        QCOMPARE(model->index(0, CatalogColumns::TITLE).data().toString(), alpha.title);
        table->sortByColumn(CatalogColumns::TITLE, Qt::DescendingOrder);
        QCOMPARE(model->index(0, CatalogColumns::TITLE).data().toString(), zulu.title);
        table->sortByColumn(CatalogColumns::RATING, Qt::AscendingOrder);
        QCOMPARE(model->index(0, CatalogColumns::RATING).data().toInt(), 1);
        const auto zuluIndex = model->index(0, CatalogColumns::TITLE);
        const Book edited{zulu.title, zulu.author, zulu.genre, 3};
        QVERIFY(fillBookDialog(window, edited, nullptr, table, zuluIndex));
        QCOMPARE(model->rowCount(), 2);
        QCOMPARE(model->index(0, CatalogColumns::TITLE).data().toString(), zulu.title);
        QCOMPARE(model->index(0, CatalogColumns::RATING).data().toInt(), 3);
        QCOMPARE(model->index(1, CatalogColumns::RATING).data().toInt(), 5);
    }

    // Имитируем удаление записи извне: другая книга не должна быть случайно перезаписана.
    void staleEditReportsFailure()
    {
        QTemporaryDir dbDir;
        QVERIFY(dbDir.isValid());
        const QString path = dbDir.filePath(QStringLiteral("catalog.sqlite"));
        MainWindow window(nullptr, path);
        auto *table = window.findChild<QTableView *>(QStringLiteral("catalogTable"));
        QVERIFY(table);
        auto *model = table->model();
        const int baseline = model->rowCount();
        QVERIFY(baseline > 1);
        const auto staleIndex = model->index(baseline - 1, CatalogColumns::TITLE);
        {
            auto db = QSqlDatabase::database(QStringLiteral("book-catalog"), false);
            QCOMPARE(db.databaseName(), path);
            QSqlQuery query(db);
            QVERIFY(query.prepare(QStringLiteral("DELETE FROM books WHERE id = ?")));
            query.addBindValue(model->index(baseline - 1, CatalogColumns::ID).data());
            QVERIFY2(query.exec(), qPrintable(query.lastError().text()));
            QCOMPARE(query.numRowsAffected(), 1);
        }
        QCOMPARE(model->rowCount(), baseline);
        QString warning;
        QVERIFY(fillBookDialog(window,
                               {QStringLiteral("Replacement"), QStringLiteral("Writer"),
                                QStringLiteral("Test genre"), 3},
                               nullptr, table, staleIndex, &warning));
        QVERIFY(!warning.isEmpty());
        QCOMPARE(model->rowCount(), baseline - 1);
    }

    // Проверяем быстрые клики по заголовкам и неверные сохранения на временной базе.
    void rapidClicksAndEmptyFormsKeepCatalogIntact()
    {
        constexpr int HEADER_CLICKS = 100;
        constexpr int INVALID_SUBMITS = 10;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto dbPath = dir.filePath(QStringLiteral("stress.sqlite"));
        int initialCount = 0;
        {
            MainWindow window(nullptr, dbPath);
            window.show();
            auto *table = window.findChild<QTableView *>(QStringLiteral("catalogTable"));
            auto *search = window.findChild<QLineEdit *>(QStringLiteral("catalogSearch"));
            auto *add = window.findChild<QAction *>(QStringLiteral("newBookAction"));
            auto *remove = window.findChild<QAction *>(QStringLiteral("deleteBookAction"));
            QVERIFY(table && search && add && remove);
            initialCount = table->model()->rowCount();
            QVERIFY(initialCount > 0);
            QCoreApplication::processEvents();
            auto *header = table->horizontalHeader();
            QList<int> visibleColumns;
            for (int column = 0; column < header->count(); ++column) {
                if (!header->isSectionHidden(column))
                    visibleColumns.append(column);
            }
            QVERIFY(!visibleColumns.isEmpty());
            for (int i = 0; i < HEADER_CLICKS; ++i) {
                const int column = visibleColumns.at(i % visibleColumns.size());
                const int x = header->sectionViewportPosition(column) + header->sectionSize(column) / 2;
                QTest::mouseClick(header->viewport(), Qt::LeftButton, Qt::NoModifier,
                                  QPoint(x, header->height() / 2), 0);
                QCOMPARE(header->sortIndicatorSection(), column);
                search->setText(QStringLiteral("No match in the stress test"));
                QCOMPARE(table->model()->rowCount(), 0);
                remove->trigger();
                search->clear();
                QCOMPARE(table->model()->rowCount(), initialCount);
            }
            for (int i = 0; i < INVALID_SUBMITS; ++i) {
                bool warningSeen = false;
                QTimer::singleShot(0, &window, [&] {
                    auto *editor = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    if (!editor)
                        return;
                    auto *buttons = editor->findChild<QDialogButtonBox *>();
                    auto *save = buttons ? buttons->button(QDialogButtonBox::Save) : nullptr;
                    if (save && save->isEnabled()) {
                        QTimer::singleShot(0, editor, [&] {
                            auto *warning = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                            if (warning) {
                                warningSeen = true;
                                warning->accept();
                            }
                        });
                        QTest::mouseClick(save, Qt::LeftButton);
                    }
                    editor->reject();
                });
                add->trigger();
                QVERIFY(warningSeen);
                QCOMPARE(table->model()->rowCount(), initialCount);
            }
        }
        MainWindow reopened(nullptr, dbPath);
        auto *table = reopened.findChild<QTableView *>(QStringLiteral("catalogTable"));
        QVERIFY(table);
        QCOMPARE(table->model()->rowCount(), initialCount);
    }

    // CSV с кавычками и фоновый TSV проверяют одинаковые поля книги.
    void importsQuotedCsvAndBackgroundTsv()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MainWindow window(nullptr, dir.filePath(QStringLiteral("text-import.sqlite")));
        auto *table = window.findChild<QTableView *>(QStringLiteral("catalogTable"));
        auto *search = window.findChild<QLineEdit *>(QStringLiteral("catalogSearch"));
        QVERIFY(table && search);
        const int baseline = table->model()->rowCount();
        const auto importFile = [&](const QString &fileName, const QByteArray &contents,
                                    const char *slot) {
            QFile fixture(dir.filePath(fileName));
            if (!fixture.open(QIODevice::WriteOnly) || fixture.write(contents) != contents.size())
                return false;
            fixture.close();
            bool selected = false;
            QTimer::singleShot(0, &window, [&] {
                auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
                if (!dialog)
                    return;
                dialog->setDirectory(dir.path());
                dialog->selectFile(fileName);
                selected = QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
            });
            return QMetaObject::invokeMethod(&window, slot, Qt::DirectConnection) && selected;
        };
        QVERIFY(importFile(QStringLiteral("sample.csv"),
                           "title,author,genre,rating\r\n\"CSV check, \"\"quoted\"\"\",Writer,Drama,4\r\n",
                           "importCsv"));
        QCOMPARE(table->model()->rowCount(), baseline + 1);
        QVERIFY(importFile(QStringLiteral("sample.tsv"), "TSV check\tOther Writer\tDrama\t2",
                           "importText"));
        QTRY_COMPARE(table->model()->rowCount(), baseline + 2);
        search->setText(QStringLiteral("CSV check"));
        QCOMPARE(table->model()->rowCount(), 1);
        QCOMPARE(table->model()->index(0, CatalogColumns::TITLE).data().toString(),
                 QStringLiteral("CSV check, \"quoted\""));
        search->setText(QStringLiteral("TSV check"));
        QCOMPARE(table->model()->rowCount(), 1);
        QCOMPARE(table->model()->index(0, CatalogColumns::RATING).data().toInt(), 2);
    }

    void jsonRoundTripRejectsWholeInvalidBatch()
    {
        const QList<Book> books = {{QStringLiteral("  Book of stars  "),
                                    QStringLiteral("Ada, Bob"), QStringLiteral("Science"), 5},
                                   {QStringLiteral("Another book"), QStringLiteral("Author"),
                                    QStringLiteral("Fiction"), 1}};
        auto decoded = CatalogJson::decode(CatalogJson::encode(books));
        QVERIFY(decoded.status == CatalogJson::Status::Ok);
        QCOMPARE(decoded.books.size(), books.size());
        for (qsizetype i = 0; i < books.size(); ++i) {
            QCOMPARE(decoded.books.at(i).title, books.at(i).title);
            QCOMPARE(decoded.books.at(i).author, books.at(i).author);
            QCOMPARE(decoded.books.at(i).genre, books.at(i).genre);
            QCOMPARE(decoded.books.at(i).rating, books.at(i).rating);
        }
        auto doc = QJsonDocument::fromJson(CatalogJson::encode(books)).object();
        auto rows = doc.value(QStringLiteral("books")).toArray();
        auto invalid = rows.at(1).toObject();
        invalid.insert(QStringLiteral("rating"), 3.5);
        rows.replace(1, invalid);
        doc.insert(QStringLiteral("books"), rows);
        decoded = CatalogJson::decode(QJsonDocument(doc).toJson());
        QVERIFY(decoded.status == CatalogJson::Status::InvalidBook);
        QCOMPARE(decoded.failedRow, qsizetype(2));
        QVERIFY(decoded.books.isEmpty());
    }

    // Проверяем, что экспорт не зависит от фильтра и включает весь каталог.
    void exportsFullCatalogToJson()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MainWindow window(nullptr, dir.filePath(QStringLiteral("catalog.sqlite")));
        auto *search = window.findChild<QLineEdit *>(QStringLiteral("catalogSearch"));
        auto *table = window.findChild<QTableView *>(QStringLiteral("catalogTable"));
        QVERIFY(table && search);
        const int total = table->model()->rowCount();
        QVERIFY(total > 0);
        const auto firstTitle = table->model()->index(0, CatalogColumns::TITLE).data().toString();
        search->setText(QStringLiteral("no match for this test"));
        QCOMPARE(table->model()->rowCount(), 0);

        QTimer::singleShot(0, &window, [&] {
            auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            dialog->setDirectory(dir.path());
            dialog->selectFile(QStringLiteral("export.json"));
            QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
        });
        QVERIFY(QMetaObject::invokeMethod(&window, "exportJson", Qt::DirectConnection));

        QFile file(dir.filePath(QStringLiteral("export.json")));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto json = QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(json.value(QStringLiteral("version")).toInt(), 1);
        const auto books = json.value(QStringLiteral("books")).toArray();
        QCOMPARE(books.size(), total);
        QCOMPARE(books.at(0).toObject().value(QStringLiteral("title")).toString(), firstTitle);
    }

private:
    QTemporaryDir m_settings;
};

// Используем диалоги Qt вместо системных, чтобы тест мог выбрать файл автоматически.
int main(int argc, char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    BookCatalogTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_bookcatalog.moc"
