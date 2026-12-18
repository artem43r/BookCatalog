#include "catalogbooklookup.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>
#include <QUrlQuery>

// Exercises the network-independent ISBN and search response logic.
class BookLookupTest : public QObject
{
    Q_OBJECT

private slots:
    // Cover formatting, checksums and unsupported book identifiers.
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

    // Cover exact ISBN matches, missing works and malformed upstream fields.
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
    // The shared endpoint keeps the ISBN query and its exact-match response fields intact.
    void makeIsbnSearchUrlKeepsRequestContract()
    {
        const auto url = makeIsbnSearchUrl(QStringLiteral("9780141439518"));
        QCOMPARE(url.scheme(), QStringLiteral("https"));
        QCOMPARE(url.host(), QStringLiteral("openlibrary.org"));
        QCOMPARE(url.path(), QStringLiteral("/search.json"));
        const QUrlQuery query(url);
        QCOMPARE(query.queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded),
                 QStringLiteral("isbn:9780141439518"));
        QCOMPARE(query.queryItemValue(QStringLiteral("fields")),
                 QStringLiteral("title,author_name,isbn"));
        QCOMPARE(query.queryItemValue(QStringLiteral("limit")), QStringLiteral("3"));
    }

    // Verify title and author are encoded separately in the HTTPS query.
    void makeTextSearchUrl()
    {
        QVERIFY(makeBookSearchUrl(QString(), QStringLiteral(" \t ")).isEmpty());

        const QUrl titleOnly = makeBookSearchUrl(QStringLiteral("  Война и мир  "), QString());
        QCOMPARE(titleOnly.scheme(), QStringLiteral("https"));
        QCOMPARE(titleOnly.host(), QStringLiteral("openlibrary.org"));
        QCOMPARE(titleOnly.path(), QStringLiteral("/search.json"));
        const QUrlQuery titleQuery(titleOnly);
        QCOMPARE(titleQuery.queryItemValue(QStringLiteral("title"), QUrl::FullyDecoded),
                 QStringLiteral("Война и мир"));
        QVERIFY(!titleQuery.hasQueryItem(QStringLiteral("author")));
        QVERIFY(!titleQuery.hasQueryItem(QStringLiteral("isbn")));
        QCOMPARE(titleQuery.queryItemValue(QStringLiteral("limit")), QStringLiteral("8"));

        const QUrlQuery authorQuery(makeBookSearchUrl(QString(), QStringLiteral(" Jane Austen ")));
        QVERIFY(!authorQuery.hasQueryItem(QStringLiteral("title")));
        QCOMPARE(authorQuery.queryItemValue(QStringLiteral("author"), QUrl::FullyDecoded),
                 QStringLiteral("Jane Austen"));

        const QUrl both = makeBookSearchUrl(QStringLiteral("C++ & Qt 100%"), QStringLiteral("A = B"));
        const QUrlQuery bothQuery(both);
        QCOMPARE(bothQuery.queryItemValue(QStringLiteral("title"), QUrl::FullyDecoded),
                 QStringLiteral("C++ & Qt 100%"));
        QCOMPARE(bothQuery.queryItemValue(QStringLiteral("author"), QUrl::FullyDecoded),
                 QStringLiteral("A = B"));
        QVERIFY(both.toEncoded().contains("C%2B%2B"));
        QVERIFY(both.toEncoded().contains("100%25"));
        QVERIFY(!bothQuery.hasQueryItem(QStringLiteral("Qt 100%")));
    }

    // Keep provider ordering while normalizing fields and removing repeat works.
    void parseRankedTextSearchResults()
    {
        const QJsonArray rows{
            QJsonObject{{"title", " First   Book "}, {"author_name", QJsonArray{" Alice ", "Bob"}}},
            QJsonObject{{"title", "First Book"}, {"author_name", QJsonArray{"Alice", "Bob"}}},
            QJsonObject{{"title", "First Book"}, {"author_name", QJsonArray{"Another Author"}}},
            QJsonObject{{"title", " "}, {"author_name", QJsonArray{"Skip this"}}},
            QJsonObject{{"title", "Title Only"}, {"author_name", QJsonArray{7, QJsonValue(), " "}}}
        };
        const auto result = parseBookSearchResponse(QJsonDocument(QJsonObject{{"docs", rows}}).toJson());
        QCOMPARE(int(result.status), int(BookSearchStatus::Found));
        QCOMPARE(result.matches.size(), 3);
        QCOMPARE(result.matches.at(0).title, QStringLiteral("First Book"));
        QCOMPARE(result.matches.at(0).author, QStringLiteral("Alice, Bob"));
        QCOMPARE(result.matches.at(1).title, QStringLiteral("First Book"));
        QCOMPARE(result.matches.at(1).author, QStringLiteral("Another Author"));
        QCOMPARE(result.matches.at(2).title, QStringLiteral("Title Only"));
        QVERIFY(result.matches.at(2).author.isEmpty());
    }

    // Apply the cap to distinct works, not to the raw provider rows.
    void capTextSearchAtEightUniqueResults()
    {
        QJsonArray rows;
        for (int i = 1; i <= 12; ++i) {
            const QJsonObject row{{"title", QStringLiteral("Book %1").arg(i)}};
            rows.append(row);
            rows.append(row);
        }
        const auto result = parseBookSearchResponse(QJsonDocument(QJsonObject{{"docs", rows}}).toJson());
        QCOMPARE(int(result.status), int(BookSearchStatus::Found));
        QCOMPARE(result.matches.size(), 8);
        QCOMPARE(result.matches.constFirst().title, QStringLiteral("Book 1"));
        QCOMPARE(result.matches.constLast().title, QStringLiteral("Book 8"));
    }

    // Pin the distinction between an empty result and an invalid response.
    void badTextSearchResponses_data()
    {
        QTest::addColumn<QByteArray>("json");
        QTest::addColumn<int>("status");
        const int notFound = int(BookSearchStatus::NotFound);
        const int invalid = int(BookSearchStatus::InvalidResponse);
        QTest::newRow("valid-empty-results") << QByteArray("{\"numFound\":0,\"docs\":[]}") << notFound;
        QTest::newRow("empty-body") << QByteArray() << invalid;
        QTest::newRow("broken-json") << QByteArray("{not JSON") << invalid;
        QTest::newRow("wrong-root-type") << QByteArray("[]") << invalid;
        QTest::newRow("docs-key-missing") << QByteArray("{}") << invalid;
        QTest::newRow("wrong-docs-type") << QByteArray("{\"docs\":{}}") << invalid;
        QTest::newRow("no-usable-title")
            << QByteArray("{\"docs\":[{\"title\":56},{\"title\":\"   \",\"author_name\":[\"Writer\"]}]}")
            << invalid;
    }

    void badTextSearchResponses()
    {
        QFETCH(QByteArray, json);
        QFETCH(int, status);
        const auto result = parseBookSearchResponse(json);
        QCOMPARE(int(result.status), status);
        QVERIFY(result.matches.isEmpty());
    }

};

QTEST_GUILESS_MAIN(BookLookupTest)

#include "tst_booklookup.moc"
