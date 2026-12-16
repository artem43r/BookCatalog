#include "catalogbooklookup.h"

#include <QTest>

class BookLookupTest : public QObject
{
    Q_OBJECT

private slots:
    void normalizeIsbn_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<QString>("expected");

        QTest::newRow("empty") << QString() << QString();
        QTest::newRow("isbn-10-with-hyphens")
            << QStringLiteral("0-306-40615-2") << QStringLiteral("0306406152");
        QTest::newRow("isbn-10-check-x")
            << QStringLiteral("0-8044-2957-x") << QStringLiteral("080442957X");
        QTest::newRow("isbn-13-with-spaces")
            << QStringLiteral(" 978 0-306-40615 7 ") << QStringLiteral("9780306406157");
        QTest::newRow("isbn-13-prefix-979")
            << QStringLiteral("9791090636071") << QStringLiteral("9791090636071");
        QTest::newRow("isbn-10-wrong-checksum")
            << QStringLiteral("0306406153") << QString();
        QTest::newRow("isbn-13-wrong-checksum")
            << QStringLiteral("9780306406158") << QString();
        QTest::newRow("non-book-prefix-valid-checksum")
            << QStringLiteral("9770306406158") << QString();
        QTest::newRow("isbn-13-check-x")
            << QStringLiteral("978030640615X") << QString();
        QTest::newRow("isbn-10-interior-x")
            << QStringLiteral("03X6406152") << QString();
        QTest::newRow("non-ascii-digit")
            << QStringLiteral(u"\uff19780306406157")
            << QString();
        QTest::newRow("incorrect-length")
            << QStringLiteral("978030640615") << QString();
        QTest::newRow("reject-arbitrary-punctuation")
            << QStringLiteral("978/0/306/40615/7") << QString();
    }

    void normalizeIsbn()
    {
        QFETCH(QString, input);
        QFETCH(QString, expected);
        QCOMPARE(normalizeBookIsbn(input), expected);
    }

    void parseResponse_data()
    {
        QTest::addColumn<QByteArray>("json");
        QTest::addColumn<QString>("isbn");
        QTest::addColumn<int>("status");
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("author");

        const QString isbn13 = QStringLiteral("9780306406157");
        const QString isbn10 = QStringLiteral("080442957X");
        const int found = int(BookLookupStatus::Found);
        const int notFound = int(BookLookupStatus::NotFound);
        const int invalid = int(BookLookupStatus::InvalidResponse);

        QTest::newRow("skip-other-isbn-and-preserve-authors")
            << QByteArray(R"json({"docs":[
                 {"isbn":["9780141439518"],"title":"Wrong hit","author_name":["Wrong author"]},
                 {"isbn":["0306406152","9780306406157"],"title":"The Right Book","author_name":["Ada","Grace"]}
               ]})json")
            << isbn13 << found << QStringLiteral("The Right Book") << QStringLiteral("Ada, Grace");
        QTest::newRow("isbn-10-match")
            << QByteArray(R"json({"docs":[
                 {"isbn":["080442957X"],"title":"ISBN-10 book","author_name":["An Author"]}
               ]})json")
            << isbn10 << found << QStringLiteral("ISBN-10 book") << QStringLiteral("An Author");
        QTest::newRow("valid-title-only")
            << QByteArray(R"json({"docs":[{"isbn":["9780306406157"],"title":" Only a title "}]})json")
            << isbn13 << found << QStringLiteral("Only a title") << QString();
        QTest::newRow("valid-author-only")
            << QByteArray(R"json({"docs":[{"isbn":["9780306406157"],"author_name":[null," ",5," An Author "]}]})json")
            << isbn13 << found << QString() << QStringLiteral("An Author");
        QTest::newRow("empty-result-list")
            << QByteArray(R"json({"numFound":0,"docs":[]})json")
            << isbn13 << notFound << QString() << QString();
        QTest::newRow("different-edition-is-not-a-match")
            << QByteArray(R"json({"docs":[{"isbn":["9780141439518"],"title":"Nearby edition"}]})json")
            << isbn13 << notFound << QString() << QString();
        QTest::newRow("matching-record-with-no-valid-fields")
            << QByteArray(R"json({"docs":[{"isbn":["9780306406157"],"title":"  ","author_name":[null,3," "]}]})json")
            << isbn13 << invalid << QString() << QString();
        QTest::newRow("malformed-json")
            << QByteArray("{this is not valid JSON")
            << isbn13 << invalid << QString() << QString();
        QTest::newRow("document-without-docs")
            << QByteArray("{}")
            << isbn13 << invalid << QString() << QString();
        QTest::newRow("wrong-docs-type")
            << QByteArray(R"json({"docs":{"title":"not a search response"}})json")
            << isbn13 << invalid << QString() << QString();
    }

    void parseResponse()
    {
        QFETCH(QByteArray, json);
        QFETCH(QString, isbn);
        QFETCH(int, status);
        QFETCH(QString, title);
        QFETCH(QString, author);

        const BookLookupResult result = parseBookLookupResponse(json, isbn);
        QCOMPARE(int(result.status), status);
        QCOMPARE(result.title, title);
        QCOMPARE(result.author, author);
    }
};

QTEST_GUILESS_MAIN(BookLookupTest)

#include "tst_booklookup.moc"
