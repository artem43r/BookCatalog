#include "catalogbooklookupui.h"
#include "catalogbooklookup.h"

#include <QCache>
#include <QDialog>
#include <QElapsedTimer>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPushButton>
#include <QKeyEvent>
#include <QTimer>
#include <QUrlQuery>
#include <memory>

namespace {
class IsbnLineEdit final : public QLineEdit
{
public:
    using QLineEdit::QLineEdit;

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            // QLineEdit normally leaves Return for the dialog's default Save button.
            event->accept();
            if (!event->isAutoRepeat())
                emit returnPressed();
            return;
        }
        QLineEdit::keyPressEvent(event);
    }
};

struct AutoFill
{
    QString title;
    QString author;
};

struct CachedBook
{
    BookLookupResult result;
    QElapsedTimer age;
};
}

void addBookLookupFields(QDialog *dialog, QFormLayout *layout,
                         QLineEdit *title, QLineEdit *author, bool focusIsbn)
{
    auto *isbn = new IsbnLineEdit(dialog);
    isbn->setObjectName(QStringLiteral("bookIsbn"));
    isbn->setPlaceholderText(QObject::tr("10 или 13 символов"));
    auto *search = new QPushButton(QObject::tr("Найти в Open Library"), dialog);
    search->setObjectName(QStringLiteral("bookLookupButton"));
    auto *row = new QHBoxLayout;
    row->addWidget(isbn, 1);
    row->addWidget(search);
    layout->addRow(QObject::tr("ISBN"), row);

    auto *status = new QLabel(QObject::tr("Необязательно: поиск подставит название и автора."), dialog);
    status->setObjectName(QStringLiteral("bookLookupStatus"));
    status->setWordWrap(true);
    layout->addRow(status);

    auto *network = new QNetworkAccessManager(dialog);
    auto filled = std::make_shared<AutoFill>();
    QObject::connect(isbn, &QLineEdit::textChanged, dialog, [title, author, status, filled] {
        // Remove stale API values when the ISBN changes, but never erase manual edits.
        if (!filled->title.isEmpty() && title->text() == filled->title)
            title->clear();
        if (!filled->author.isEmpty() && author->text() == filled->author)
            author->clear();
        *filled = {};
        status->setText(QObject::tr("Необязательно: поиск подставит название и автора."));
    });
    const auto showResult = [title, author, status, filled](const BookLookupResult &result) {
        if (result.status != BookLookupStatus::Found) {
            status->setText(result.status == BookLookupStatus::NotFound
                ? QObject::tr("ISBN не найден. Данные можно ввести вручную.")
                : QObject::tr("Ответ Open Library не содержит данных книги. Заполните форму вручную."));
            return;
        }

        const auto fill = [](QLineEdit *field, QString &last, const QString &value) {
            if (field->text().trimmed().isEmpty() || field->text() == last) {
                field->setText(value);
                last = value;
            }
        };
        fill(title, filled->title, result.title);
        fill(author, filled->author, result.author);
        status->setText(result.title.isEmpty() || result.author.isEmpty()
            ? QObject::tr("Найдена часть данных. Проверьте поля и заполните недостающие.")
            : QObject::tr("Книга найдена. Проверьте данные и нажмите «Сохранить»."));
    };
    QObject::connect(search, &QPushButton::clicked, dialog, [=] {
        const auto key = normalizeBookIsbn(isbn->text());
        if (key.isEmpty()) {
            status->setText(QObject::tr("Укажите правильный ISBN-10 или ISBN-13."));
            return;
        }

        // Cache successful manual lookups in this session; keep within the public rate limit.
        static QCache<QString, CachedBook> cache(32);
        static QElapsedTimer lastRequest;
        if (const auto *cached = cache.object(key); cached && cached->age.elapsed() < 3600000) {
            showResult(cached->result);
            return;
        }
        if (lastRequest.isValid() && lastRequest.elapsed() < 1000) {
            status->setText(QObject::tr("Подождите секунду перед следующим запросом."));
            return;
        }
        lastRequest.start();

        QUrl url(QStringLiteral("https://openlibrary.org/search.json"));
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("q"), QStringLiteral("isbn:") + key);
        query.addQueryItem(QStringLiteral("fields"), QStringLiteral("title,author_name,isbn"));
        query.addQueryItem(QStringLiteral("limit"), QStringLiteral("3"));
        url.setQuery(query);
        QNetworkRequest request(url);
        request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("BookCatalog/1.0"));
        request.setRawHeader("Accept", "application/json");
        isbn->setEnabled(false);
        search->setEnabled(false);
        status->setText(QObject::tr("Ищем книгу в Open Library…"));

        auto *reply = network->get(request);
        QTimer::singleShot(8000, Qt::PreciseTimer, reply, [reply] {
            if (reply->isRunning()) {
                reply->setProperty("lookupTimedOut", true);
                reply->abort();
            }
        });
        QObject::connect(dialog, &QDialog::finished, reply, [reply] {
            if (reply->isRunning())
                reply->abort();
        });
        QObject::connect(reply, &QNetworkReply::finished, dialog, [=] {
            const auto error = reply->error();
            const auto http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const bool timedOut = reply->property("lookupTimedOut").toBool();
            isbn->setEnabled(true);
            search->setEnabled(true);
            reply->deleteLater();
            if (timedOut) {
                status->setText(QObject::tr("Open Library не ответила за 8 секунд. Заполните форму вручную или повторите поиск."));
            } else if (http == 429) {
                status->setText(QObject::tr("Слишком много запросов к Open Library. Попробуйте позже."));
            } else if (error != QNetworkReply::NoError || http != 200) {
                status->setText(QObject::tr("Не удалось связаться с Open Library. Данные можно ввести вручную."));
            } else {
                const auto result = parseBookLookupResponse(reply->readAll(), key);
                if (result.status == BookLookupStatus::Found) {
                    auto *entry = new CachedBook{result, {}};
                    entry->age.start();
                    cache.insert(key, entry);
                }
                showResult(result);
            }
        });
    });
    QObject::connect(isbn, &QLineEdit::returnPressed, search, &QPushButton::click);

    if (focusIsbn)
        isbn->setFocus(Qt::OtherFocusReason);
}
