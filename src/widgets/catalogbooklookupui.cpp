#include "catalogbooklookupui.h"
#include "catalogbooklookup.h"

#include <QCache>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPushButton>
#include <QTimer>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <functional>
#include <memory>
#include <optional>

namespace {
// Keeps Enter in the ISBN field from submitting the entire form.
class IsbnLineEdit final : public QLineEdit
{
public:
    using QLineEdit::QLineEdit;

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            // Do not forward Return to the dialog's default Save button.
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

template <typename Result>
struct CachedResult
{
    Result result;
    QElapsedTimer age;
};

template <typename Result>
QCache<QString, CachedResult<Result>> &cache()
{
    static QCache<QString, CachedResult<Result>> entries(32);
    return entries;
}

template <typename Result>
std::optional<Result> cached(const QString &key)
{
    const auto *entry = cache<Result>().object(key);
    if (entry && entry->age.elapsed() < 3600000)
        return entry->result;
    return std::nullopt;
}

template <typename Result>
void remember(const QString &key, const Result &result)
{
    auto *entry = new CachedResult<Result>{result, {}};
    entry->age.start();
    cache<Result>().insert(key, entry);
}

void requestData(QNetworkAccessManager *network, QDialog *dialog, const QUrl &url,
                 QLabel *status, const std::function<void(bool)> &setBusy,
                 const std::function<void(const QByteArray &)> &consume)
{
    static QElapsedTimer lastRequest;
    if (lastRequest.isValid() && lastRequest.elapsed() < 1000) {
        status->setText(QObject::tr("Подождите секунду перед следующим запросом."));
        return;
    }
    lastRequest.start();

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("BookCatalog/1.0"));
    request.setRawHeader("Accept", "application/json");
    setBusy(true);
    status->setText(QObject::tr("Ищем книги в Open Library…"));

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
        const auto data = error == QNetworkReply::NoError && http == 200 ? reply->readAll() : QByteArray();
        reply->deleteLater();
        setBusy(false);
        if (timedOut) {
            status->setText(QObject::tr("Open Library не ответила за 8 секунд. Заполните форму вручную или повторите поиск."));
        } else if (http == 429) {
            status->setText(QObject::tr("Слишком много запросов к Open Library. Попробуйте позже."));
        } else if (error != QNetworkReply::NoError || http != 200) {
            status->setText(QObject::tr("Не удалось связаться с Open Library. Данные можно ввести вручную."));
        } else {
            consume(data);
        }
    });
}

std::optional<BookSearchHit> chooseBook(QDialog *parent, const QList<BookSearchHit> &matches)
{
    QDialog picker(parent);
    picker.setObjectName(QStringLiteral("bookSearchResultDialog"));
    picker.setWindowTitle(QObject::tr("Результаты Open Library"));
    picker.resize(540, 310);
    auto *layout = new QVBoxLayout(&picker);
    auto *label = new QLabel(QObject::tr("Выберите нужную книгу, затем нажмите «Подставить»."), &picker);
    label->setWordWrap(true);
    layout->addWidget(label);
    auto *list = new QListWidget(&picker);
    list->setObjectName(QStringLiteral("bookSearchResults"));
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    for (const auto &hit : matches)
        list->addItem(QStringLiteral("%1 — %2").arg(hit.title, hit.author.isEmpty()
            ? QObject::tr("автор не указан") : hit.author));
    list->setCurrentRow(-1);
    layout->addWidget(list);

    auto *buttons = new QDialogButtonBox(&picker);
    auto *use = buttons->addButton(QObject::tr("Подставить"), QDialogButtonBox::AcceptRole);
    use->setObjectName(QStringLiteral("bookSearchUseButton"));
    use->setEnabled(false);
    auto *cancel = buttons->addButton(QObject::tr("Отмена"), QDialogButtonBox::RejectRole);
    cancel->setObjectName(QStringLiteral("bookSearchCancelButton"));
    layout->addWidget(buttons);
    cancel->setFocus();

    QObject::connect(list, &QListWidget::itemSelectionChanged, use, [list, use] {
        use->setEnabled(!list->selectedItems().isEmpty());
    });
    QObject::connect(list, &QListWidget::itemDoubleClicked, use, [use] { use->click(); });
    QObject::connect(buttons, &QDialogButtonBox::accepted, &picker, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &picker, &QDialog::reject);
    if (picker.exec() != QDialog::Accepted || list->selectedItems().isEmpty())
        return std::nullopt;
    return matches.at(list->row(list->selectedItems().constFirst()));
}
}

void addBookLookupFields(QDialog *dialog, QFormLayout *layout,
                         QLineEdit *title, QLineEdit *author, bool focusIsbn,
                         QNetworkAccessManager *networkOverride)
{
    auto *hint = new QLabel(QObject::tr("Введите название, автора или оба поля. Запустите поиск и выберите книгу из списка."), dialog);
    hint->setWordWrap(true);
    layout->addRow(hint);
    auto *textSearch = new QPushButton(QObject::tr("Найти по названию или автору"), dialog);
    textSearch->setObjectName(QStringLiteral("bookTextSearchButton"));
    textSearch->setAutoDefault(false);
    layout->addRow(textSearch);
    auto *textStatus = new QLabel(dialog);
    textStatus->setObjectName(QStringLiteral("bookTextSearchStatus"));
    textStatus->setWordWrap(true);
    layout->addRow(textStatus);
    textStatus->hide();
    QObject::connect(textSearch, &QPushButton::clicked, textStatus, &QWidget::show);

    auto *isbn = new IsbnLineEdit(dialog);
    isbn->setObjectName(QStringLiteral("bookIsbn"));
    isbn->setMinimumWidth(140);
    isbn->setPlaceholderText(QObject::tr("10 или 13 символов"));
    auto *isbnSearch = new QPushButton(QObject::tr("Найти по ISBN"), dialog);
    isbnSearch->setObjectName(QStringLiteral("bookLookupButton"));
    auto *row = new QHBoxLayout;
    row->addWidget(isbn, 1);
    row->addWidget(isbnSearch);
    layout->addRow(QObject::tr("ISBN"), row);
    auto *isbnStatus = new QLabel(QObject::tr("Если знаете ISBN, можно искать по нему."), dialog);
    isbnStatus->setObjectName(QStringLiteral("bookLookupStatus"));
    isbnStatus->setWordWrap(true);
    layout->addRow(isbnStatus);

    auto *network = networkOverride ? networkOverride : new QNetworkAccessManager(dialog);
    auto filled = std::make_shared<AutoFill>();
    const auto setBusy = [=](bool busy) {
        isbn->setEnabled(!busy);
        isbnSearch->setEnabled(!busy);
        textSearch->setEnabled(!busy);
    };

    const auto showMatches = [=](const BookSearchResult &result) {
        if (result.status != BookSearchStatus::Found) {
            textStatus->setText(result.status == BookSearchStatus::NotFound
                ? QObject::tr("Книги не найдены. Проверьте запрос или заполните форму вручную.")
                : QObject::tr("Open Library не вернула список книг. Заполните форму вручную."));
            return;
        }
        const auto picked = chooseBook(dialog, result.matches);
        if (!picked) {
            textStatus->setText(QObject::tr("Выбор отменён. Поля не изменились."));
            return;
        }
        title->setText(picked->title);
        if (!picked->author.isEmpty())
            author->setText(picked->author);
        *filled = {};
        textStatus->setText(picked->author.isEmpty()
            ? QObject::tr("Название подставлено. Проверьте автора и сохраните книгу вручную.")
            : QObject::tr("Название и автор подставлены. Проверьте данные и нажмите «Сохранить»."));
    };
    QObject::connect(textSearch, &QPushButton::clicked, dialog, [=] {
        const QUrl url = makeBookSearchUrl(title->text(), author->text());
        if (url.isEmpty()) {
            textStatus->setText(QObject::tr("Введите название или автора."));
            return;
        }
        const auto key = QString::fromLatin1(url.toEncoded());
        if (const auto result = cached<BookSearchResult>(key)) {
            showMatches(*result);
            return;
        }
        requestData(network, dialog, url, textStatus, setBusy, [=](const QByteArray &data) {
            const auto result = parseBookSearchResponse(data);
            if (result.status == BookSearchStatus::Found)
                remember(key, result);
            showMatches(result);
        });
    });

    QObject::connect(isbn, &QLineEdit::textChanged, dialog, [=] {
        // Remove previous ISBN auto-fill, not fields typed or explicitly selected by the user.
        if (!filled->title.isEmpty() && title->text() == filled->title)
            title->clear();
        if (!filled->author.isEmpty() && author->text() == filled->author)
            author->clear();
        *filled = {};
        isbnStatus->setText(QObject::tr("Если знаете ISBN, можно искать по нему."));
    });
    const auto showIsbn = [=](const BookLookupResult &result) {
        if (result.status != BookLookupStatus::Found) {
            isbnStatus->setText(result.status == BookLookupStatus::NotFound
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
        isbnStatus->setText(result.title.isEmpty() || result.author.isEmpty()
            ? QObject::tr("Найдена часть данных. Проверьте поля и заполните недостающие.")
            : QObject::tr("Книга найдена. Проверьте данные и нажмите «Сохранить»."));
    };
    QObject::connect(isbnSearch, &QPushButton::clicked, dialog, [=] {
        const auto key = normalizeBookIsbn(isbn->text());
        if (key.isEmpty()) {
            isbnStatus->setText(QObject::tr("Укажите правильный ISBN-10 или ISBN-13."));
            return;
        }
        if (const auto result = cached<BookLookupResult>(key)) {
            showIsbn(*result);
            return;
        }
        QUrl url(QStringLiteral("https://openlibrary.org/search.json"));
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("q"), QStringLiteral("isbn:") + key);
        query.addQueryItem(QStringLiteral("fields"), QStringLiteral("title,author_name,isbn"));
        query.addQueryItem(QStringLiteral("limit"), QStringLiteral("3"));
        url.setQuery(query);
        requestData(network, dialog, url, isbnStatus, setBusy, [=](const QByteArray &data) {
            const auto result = parseBookLookupResponse(data, key);
            if (result.status == BookLookupStatus::Found)
                remember(key, result);
            showIsbn(result);
        });
    });
    QObject::connect(isbn, &QLineEdit::returnPressed, isbnSearch, &QPushButton::click);
    if (focusIsbn)
        isbn->setFocus(Qt::OtherFocusReason);
}
