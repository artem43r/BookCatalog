#include "catalogbooklookupui.h"

#include <QApplication>
#include <QDialog>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QTest>
#include <QTimer>
#include <QUrlQuery>
#include <cstring>
#include <utility>

namespace {
// Simulates an asynchronous Qt reply with deterministic status and body.
class FixtureReply final : public QNetworkReply
{
public:
    FixtureReply(QNetworkAccessManager::Operation operation, const QNetworkRequest &request,
                 QByteArray body, int httpStatus, NetworkError error, QObject *parent)
        : QNetworkReply(parent), m_body(std::move(body))
    {
        setOperation(operation);
        setRequest(request);
        setUrl(request.url());
        if (httpStatus > 0)
            setAttribute(QNetworkRequest::HttpStatusCodeAttribute, httpStatus);
        if (error != NoError)
            setError(error, QStringLiteral("Fixture network failure"));
        setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        QTimer::singleShot(0, this, [this] {
            if (!isFinished()) {
                setFinished(true);
                if (!m_body.isEmpty())
                    emit readyRead();
                emit finished();
            }
        });
    }

    // Complete a cancelled request once and expose cancellation to the client.
    void abort() override
    {
        if (!isFinished()) {
            setError(QNetworkReply::OperationCanceledError, QStringLiteral("Fixture cancelled"));
            setFinished(true);
            emit finished();
        }
    }

    qint64 bytesAvailable() const override
    {
        return m_body.size() - m_offset + QNetworkReply::bytesAvailable();
    }

protected:
    // Supply remaining fixture bytes in the chunks requested by Qt.
    qint64 readData(char *data, qint64 maxSize) override
    {
        const qint64 n = qMin(maxSize, qint64(m_body.size()) - m_offset);
        if (n <= 0)
            return -1;
        std::memcpy(data, m_body.constData() + m_offset, size_t(n));
        m_offset += n;
        return n;
    }

private:
    QByteArray m_body;
    qint64 m_offset = 0;
};

// Records outgoing requests and feeds queued replies without internet access.
class FixtureNetwork final : public QNetworkAccessManager
{
public:
    QList<QByteArray> fixtures;
    QList<int> statusCodes;
    QList<QNetworkReply::NetworkError> errors;
    QList<QNetworkRequest> requests;
    int completed = 0;

protected:
    QNetworkReply *createRequest(Operation operation, const QNetworkRequest &request,
                                 QIODevice *) override
    {
        requests.append(request);
        auto *reply = new FixtureReply(operation, request,
                                       fixtures.isEmpty() ? QByteArray() : fixtures.takeFirst(),
                                       statusCodes.isEmpty() ? 200 : statusCodes.takeFirst(),
                                       errors.isEmpty() ? QNetworkReply::NoError : errors.takeFirst(),
                                       this);
        connect(reply, &QNetworkReply::finished, this, [this] { ++completed; });
        return reply;
    }
};

// Hosts the production lookup controls inside a real test dialog.
class LookupEditor final : public QDialog
{
public:
    explicit LookupEditor(FixtureNetwork *network)
    {
        auto *form = new QFormLayout(this);
        title = new QLineEdit(this);
        author = new QLineEdit(this);
        form->addRow(QStringLiteral("Title"), title);
        form->addRow(QStringLiteral("Author"), author);
        addBookLookupFields(this, form, title, author, false, network);
        show();
    }

    QPushButton *textSearch() const
    {
        return findChild<QPushButton *>(QStringLiteral("bookTextSearchButton"));
    }

    QLabel *textStatus() const
    {
        return findChild<QLabel *>(QStringLiteral("bookTextSearchStatus"));
    }

    QLineEdit *title = nullptr;
    QLineEdit *author = nullptr;
};

struct ChoiceObservation {
    bool seen = false;
    bool startsUnselected = false;
    bool useEnabledAfterSelection = false;
    int count = 0;
    QString initialTitle;
    QString initialAuthor;
};

void driveChooser(QTimer &driver, LookupEditor &editor, ChoiceObservation &observation, int row)
{
    driver.setInterval(5);
    QObject::connect(&driver, &QTimer::timeout, &editor, [&driver, &editor, &observation, row] {
        auto *chooser = editor.findChild<QDialog *>(QStringLiteral("bookSearchResultDialog"));
        if (!chooser || !chooser->isVisible())
            return;
        driver.stop();
        auto *list = chooser->findChild<QListWidget *>(QStringLiteral("bookSearchResults"));
        auto *apply = chooser->findChild<QPushButton *>(QStringLiteral("bookSearchUseButton"));
        auto *cancel = chooser->findChild<QPushButton *>(QStringLiteral("bookSearchCancelButton"));
        observation.seen = true;
        observation.initialTitle = editor.title->text();
        observation.initialAuthor = editor.author->text();
        if (!list || !apply || !cancel) {
            chooser->reject();
            return;
        }

        observation.count = list->count();
        observation.startsUnselected = list->currentRow() < 0 && !apply->isEnabled();
        if (row < 0) {
            cancel->click();
            return;
        }
        list->setCurrentRow(row);
        observation.useEnabledAfterSelection = apply->isEnabled();
        if (apply->isEnabled())
            apply->click();
        else
            chooser->reject();
    });
    driver.start();
    QTimer::singleShot(2200, &driver, [&editor] {
        if (auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            modal && modal != &editor && editor.isAncestorOf(modal))
            modal->reject();
    });
}
}

// Verifies how live lookup controls react to fixed responses and network errors.
class BookLookupUiTest : public QObject
{
    Q_OBJECT

private slots:
    void blankTextAndWrongIsbnNeverSendRequests()
    {
        FixtureNetwork network;
        LookupEditor editor(&network);
        auto *textSearch = editor.textSearch();
        auto *isbn = editor.findChild<QLineEdit *>(QStringLiteral("bookIsbn"));
        auto *isbnSearch = editor.findChild<QPushButton *>(QStringLiteral("bookLookupButton"));
        QVERIFY(textSearch && isbn && isbnSearch);
        textSearch->click();
        isbn->setText(QStringLiteral("9780306406158")); // Bad checksum.
        isbnSearch->click();
        QVERIFY(network.requests.isEmpty());
    }

    // Choosing fills the editor; dismissing the picker leaves the previous input intact.
    void multipleResultsRequiresSelectionAndSupportsCancel()
    {
        const QByteArray payload =
            "{\"docs\":[{\"title\":\"First Result\",\"author_name\":[\"Alice\"]},"
            "{\"title\":\"Chosen Result\",\"author_name\":[\"Bob\",\"Grace\"]},"
            "{\"title\":\"Third Result\",\"author_name\":[\"Charles\"]}]}";
        FixtureNetwork network;
        network.fixtures << payload << payload;
        LookupEditor editor(&network);
        auto *search = editor.textSearch();
        QVERIFY(search);
        const auto typedTitle = QStringLiteral("Entered title");
        const auto typedAuthor = QStringLiteral("Entered author");
        editor.title->setText(typedTitle);
        editor.author->setText(typedAuthor);

        ChoiceObservation chosen;
        QTimer chooseSecond;
        driveChooser(chooseSecond, editor, chosen, 1);
        search->click();
        QTRY_VERIFY_WITH_TIMEOUT(chosen.seen, 2500);
        QTRY_COMPARE_WITH_TIMEOUT(editor.title->text(), QStringLiteral("Chosen Result"), 2500);
        QCOMPARE(editor.author->text(), QStringLiteral("Bob, Grace"));
        QCOMPARE(chosen.initialTitle, typedTitle);
        QCOMPARE(chosen.initialAuthor, typedAuthor);
        QCOMPARE(chosen.count, 3);
        QVERIFY(chosen.startsUnselected);
        QVERIFY(chosen.useEnabledAfterSelection);
        QCOMPARE(network.requests.size(), 1);
        const QUrlQuery query(network.requests.constFirst().url());
        QCOMPARE(query.queryItemValue(QStringLiteral("title"), QUrl::FullyDecoded), typedTitle);
        QCOMPARE(query.queryItemValue(QStringLiteral("author"), QUrl::FullyDecoded), typedAuthor);

        // A distinct request respects the same one-second limiter as real Open Library calls.
        QTest::qWait(1100);
        editor.title->setText(typedTitle);
        editor.author->setText(QString());
        ChoiceObservation dismissed;
        QTimer cancel;
        driveChooser(cancel, editor, dismissed, -1);
        search->click();
        QTRY_VERIFY_WITH_TIMEOUT(dismissed.seen, 2500);
        QVERIFY(dismissed.startsUnselected);
        QCOMPARE(dismissed.count, 3);
        QCOMPARE(editor.title->text(), typedTitle);
        QVERIFY(editor.author->text().isEmpty());
        QCOMPARE(network.requests.size(), 2);
    }

    // A missing or unreadable result must not clear user-entered values.
    void emptyAndMalformedResponsesKeepTypedText()
    {
        QTest::qWait(1100);
        FixtureNetwork network;
        network.fixtures << QByteArray("{\"docs\":[]}") << QByteArray("{\"docs\":\"invalid\"}");
        LookupEditor editor(&network);
        auto *search = editor.textSearch();
        auto *status = editor.textStatus();
        QVERIFY(search && status);
        editor.author->setText(QStringLiteral("Typed author"));

        search->click();
        QTRY_COMPARE_WITH_TIMEOUT(network.completed, 1, 2000);
        const QString noResultsStatus = status->text();
        QVERIFY(!noResultsStatus.trimmed().isEmpty());
        QVERIFY(!editor.findChild<QDialog *>(QStringLiteral("bookSearchResultDialog")));
        QCOMPARE(editor.author->text(), QStringLiteral("Typed author"));
        QVERIFY(editor.title->text().isEmpty());

        QTest::qWait(1100);
        editor.author->setText(QStringLiteral("Second author"));
        search->click();
        QTRY_COMPARE_WITH_TIMEOUT(network.completed, 2, 2000);
        QVERIFY(!status->text().trimmed().isEmpty());
        QVERIFY(status->text() != noResultsStatus);
        QVERIFY(!editor.findChild<QDialog *>(QStringLiteral("bookSearchResultDialog")));
        QCOMPARE(editor.author->text(), QStringLiteral("Second author"));
        QVERIFY(editor.title->text().isEmpty());
    }

    // Exercise distinct HTTP, DNS and TLS errors with deterministic fixtures.
    void networkFailuresGiveUsefulStatusAndKeepInput_data()
    {
        QTest::addColumn<int>("httpStatus");
        QTest::addColumn<int>("networkError");
        QTest::addColumn<QString>("expectedCode");
        QTest::newRow("HTTP rate limit")
            << 429 << int(QNetworkReply::UnknownContentError) << QStringLiteral("HTTP 429");
        QTest::newRow("HTTP unavailable")
            << 503 << int(QNetworkReply::ServiceUnavailableError) << QStringLiteral("HTTP 503");
        QTest::newRow("TLS")
            << 0 << int(QNetworkReply::SslHandshakeFailedError) << QStringLiteral("TLS");
        QTest::newRow("DNS")
            << 0 << int(QNetworkReply::HostNotFoundError) << QStringLiteral("DNS");
    }

    void networkFailuresGiveUsefulStatusAndKeepInput()
    {
        QFETCH(int, httpStatus);
        QFETCH(int, networkError);
        QFETCH(QString, expectedCode);
        // The global per-second limiter is shared with earlier cases.
        QTest::qWait(1100);
        FixtureNetwork network;
        network.statusCodes << httpStatus;
        network.errors << static_cast<QNetworkReply::NetworkError>(networkError);
        LookupEditor editor(&network);
        QVERIFY(editor.textSearch() && editor.textStatus());
        editor.title->setText(QStringLiteral("Do not overwrite this title"));
        editor.author->setText(QStringLiteral("Do not overwrite this author"));
        editor.textSearch()->click();

        QTRY_COMPARE_WITH_TIMEOUT(network.completed, 1, 2000);
        QVERIFY2(editor.textStatus()->text().contains(expectedCode), qPrintable(editor.textStatus()->text()));
        QVERIFY(editor.textSearch()->isEnabled());
        QCOMPARE(editor.title->text(), QStringLiteral("Do not overwrite this title"));
        QCOMPARE(editor.author->text(), QStringLiteral("Do not overwrite this author"));
        QVERIFY(!editor.findChild<QDialog *>(QStringLiteral("bookSearchResultDialog")));
    }

    // Protect the ISBN workflow while testing the new title/author search.
    void isbnLookupStillFillsTitleAndAuthor()
    {
        QTest::qWait(1100);
        FixtureNetwork network;
        network.fixtures << QByteArray("{\"docs\":[{\"isbn\":[\"9780306406157\"],"
                                       "\"title\":\"ISBN Book\",\"author_name\":[\"ISBN Writer\"]}]}");
        LookupEditor editor(&network);
        auto *isbn = editor.findChild<QLineEdit *>(QStringLiteral("bookIsbn"));
        auto *isbnSearch = editor.findChild<QPushButton *>(QStringLiteral("bookLookupButton"));
        QVERIFY(isbn && isbnSearch);
        isbn->setText(QStringLiteral("978-0-306-40615-7"));
        isbnSearch->click();
        QTRY_COMPARE_WITH_TIMEOUT(editor.title->text(), QStringLiteral("ISBN Book"), 2500);
        QCOMPARE(editor.author->text(), QStringLiteral("ISBN Writer"));
        QCOMPARE(network.requests.size(), 1);
        const QUrlQuery query(network.requests.constFirst().url());
        QCOMPARE(query.queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded),
                 QStringLiteral("isbn:9780306406157"));
    }
};

QTEST_MAIN(BookLookupUiTest)

#include "tst_booklookupui.moc"
