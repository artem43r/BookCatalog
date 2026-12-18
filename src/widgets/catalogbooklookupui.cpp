#include "catalogbooklookupui.h"
#include "catalogbooklookup.h"

#include <QCache>
#include <QDebug>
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
#include <QVBoxLayout>
#include <functional>
#include <memory>
#include <optional>

namespace {
constexpr int CACHE_MAX_ENTRIES = 32;
constexpr int CACHE_TTL_MS = 60 * 60 * 1000;
constexpr int REQUEST_INTERVAL_MS = 1000;
constexpr int REQUEST_TIMEOUT_MS = 8000;
constexpr int HTTP_OK = 200;
constexpr int HTTP_TOO_MANY_REQUESTS = 429;
constexpr int RESULT_DIALOG_WIDTH = 540;
constexpr int RESULT_DIALOG_HEIGHT = 310;
constexpr int ISBN_FIELD_MIN_WIDTH = 140;
constexpr int NO_RESULT_ROW = -1;
constexpr int ISBN_INPUT_STRETCH = 1;

// Нажатие Enter в поле ISBN не должно сохранять всю форму.
class IsbnLineEdit final : public QLineEdit
{
public:
    using QLineEdit::QLineEdit;

protected:
    // По Enter запускаем поиск ISBN, а не сохранение карточки.
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            // Не передаём Enter кнопке сохранения, выбранной по умолчанию.
            event->accept();
            if (!event->isAutoRepeat())
                emit returnPressed();
            return;
        }
        QLineEdit::keyPressEvent(event);
    }
};

// Запоминаем последнее автозаполнение, чтобы новый поиск по ISBN не затёр введённый текст.
struct AutoFill
{
    QString title;
    QString author;
};

// У каждой записи кэша свой срок жизни, независимый от других запросов.
template <typename Result>
struct CachedResult
{
    Result result;
    QElapsedTimer age;
};

// Результаты поиска ISBN и текстового поиска хранятся в отдельных кэшах.
template <typename Result>
QCache<QString, CachedResult<Result>> &cache()
{
    static QCache<QString, CachedResult<Result>> entries(CACHE_MAX_ENTRIES);
    return entries;
}

// Повторно используем результат, только пока он не устарел.
template <typename Result>
std::optional<Result> cached(const QString &key)
{
    const auto *entry = cache<Result>().object(key);
    if (entry && entry->age.elapsed() < CACHE_TTL_MS)
        return entry->result;
    return std::nullopt;
}

// QCache владеет записью и освобождает её при вытеснении.
template <typename Result>
void remember(const QString &key, const Result &result)
{
    auto *entry = new CachedResult<Result>{result, {}};
    entry->age.start();
    cache<Result>().insert(key, entry);
}

// Таймер привязан к запросу, а обработчики прекращают работу при закрытии диалога.
void requestData(QNetworkAccessManager *network, QDialog *dialog, const QUrl &url,
                 QLabel *status, const std::function<void(bool)> &setBusy,
                 const std::function<void(const QByteArray &)> &consume)
{
    static QElapsedTimer lastRequest;
    if (lastRequest.isValid() && lastRequest.elapsed() < REQUEST_INTERVAL_MS) {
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
    QTimer::singleShot(REQUEST_TIMEOUT_MS, Qt::PreciseTimer, reply, [reply] {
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
        const bool succeeded = error == QNetworkReply::NoError && http == HTTP_OK;
        const auto data = succeeded ? reply->readAll() : QByteArray();
        reply->deleteLater();
        setBusy(false);
        if (succeeded) {
            consume(data);
            return;
        }
        if (error == QNetworkReply::OperationCanceledError && !timedOut)
            return;

        // Записываем коды ошибок без URL: в адресе могут быть введённые пользователем слова.
        qWarning() << "Open Library request failed: HTTP" << http
                   << "network error" << int(error) << "timeout" << timedOut;
        if (timedOut || error == QNetworkReply::TimeoutError) {
            status->setText(QObject::tr("Open Library не ответила вовремя. Повторите поиск позже или заполните форму вручную."));
        } else if (http == HTTP_TOO_MANY_REQUESTS) {
            status->setText(QObject::tr("Слишком много запросов к Open Library. Попробуйте позже (HTTP %1).").arg(http));
        } else if (http > 0 && http != HTTP_OK) {
            status->setText(QObject::tr("Open Library вернула ошибку HTTP %1. Данные можно ввести вручную.").arg(http));
        } else if (error == QNetworkReply::SslHandshakeFailedError) {
            status->setText(QObject::tr("Не удалось установить защищённое соединение с Open Library (TLS). Данные можно ввести вручную."));
        } else if (error == QNetworkReply::HostNotFoundError) {
            status->setText(QObject::tr("Не удалось найти адрес Open Library (DNS). Проверьте подключение к интернету."));
        } else {
            status->setText(QObject::tr("Не удалось связаться с Open Library (ошибка сети %1). Данные можно ввести вручную.")
                                .arg(int(error)));
        }
    });
}

// Оба режима используют одно правило кэширования успешных ответов.
template <typename Result, typename Decode, typename Show>
void lookupWithCache(QNetworkAccessManager *network, QDialog *dialog,
                     const QUrl &url, const QString &cacheKey, QLabel *status,
                     const std::function<void(bool)> &setBusy, Decode decode, Show show)
{
    if (const auto result = cached<Result>(cacheKey)) {
        show(*result);
        return;
    }
    requestData(network, dialog, url, status, setBusy, [=](const QByteArray &data) {
        const Result result = decode(data);
        if (result.status == decltype(result.status)::Found)
            remember(cacheKey, result);
        show(result);
    });
}

// Возвращаем запись только после явного подтверждения выбора.
std::optional<BookSearchHit> chooseBook(QDialog *parent, const QList<BookSearchHit> &matches)
{
    QDialog picker(parent);
    picker.setObjectName(QStringLiteral("bookSearchResultDialog"));
    picker.setWindowTitle(QObject::tr("Результаты Open Library"));
    picker.resize(RESULT_DIALOG_WIDTH, RESULT_DIALOG_HEIGHT);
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
    list->setCurrentRow(NO_RESULT_ROW);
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

// Оба режима заполняют общие поля названия и автора, не сохраняя книгу.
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
    isbn->setMinimumWidth(ISBN_FIELD_MIN_WIDTH);
    isbn->setPlaceholderText(QObject::tr("10 или 13 символов"));
    auto *isbnSearch = new QPushButton(QObject::tr("Найти по ISBN"), dialog);
    isbnSearch->setObjectName(QStringLiteral("bookLookupButton"));
    auto *row = new QHBoxLayout;
    row->addWidget(isbn, ISBN_INPUT_STRETCH);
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

    // Выбор найденной книги не сохраняет запись в каталог.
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
        lookupWithCache<BookSearchResult>(network, dialog, url, key, textStatus,
                                         setBusy, parseBookSearchResponse, showMatches);
    });

    QObject::connect(isbn, &QLineEdit::textChanged, dialog, [=] {
        // Удаляем только прежнее автозаполнение ISBN, а не введённые или выбранные вручную значения.
        if (!filled->title.isEmpty() && title->text() == filled->title)
            title->clear();
        if (!filled->author.isEmpty() && author->text() == filled->author)
            author->clear();
        *filled = {};
        isbnStatus->setText(QObject::tr("Если знаете ISBN, можно искать по нему."));
    });
    // Заполняем только пустые поля или значения, подставленные предыдущим поиском ISBN.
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
        lookupWithCache<BookLookupResult>(network, dialog, makeIsbnSearchUrl(key), key,
                                         isbnStatus, setBusy, [key](const QByteArray &data) {
            return parseBookLookupResponse(data, key);
        }, showIsbn);
    });
    QObject::connect(isbn, &QLineEdit::returnPressed, isbnSearch, &QPushButton::click);
    if (focusIsbn)
        isbn->setFocus(Qt::OtherFocusReason);
}
