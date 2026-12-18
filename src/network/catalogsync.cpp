#include "catalogsync.h"
#include "bookvalidation.h"
#include "catalogcolumns.h"
#include <QDialog>
#include <QFormLayout>
#include <QHostAddress>
#include <QLineEdit>
#include <QSpinBox>
#include <QLabel>
#include <QPushButton>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QHash>
#include <QSet>
#include <QUdpSocket>
#include <QUuid>

namespace {
constexpr int MAX_DATAGRAM_BYTES = 1200;
constexpr int MIN_PORT = 1024;
constexpr int MAX_PORT = 65535;
constexpr int DEFAULT_LISTEN_PORT = 45454;
constexpr int DEFAULT_PEER_PORT = 45456;
constexpr auto SNAPSHOT_TYPE = "book-catalog";
constexpr auto DEFAULT_PEER_ADDRESS = "127.0.0.1";
constexpr int NO_ACCEPTED_REVISION = 0;

// Формат отправки и ключ поиска дублей используют один порядок полей.
QJsonArray bookFields(const Book &book)
{
    return {book.title, book.author, book.genre, book.rating};
}

// Компактный JSON даёт стабильный ключ: разделители внутри текста не мешают сравнению.
QByteArray bookKey(const Book &book)
{
    return QJsonDocument(bookFields(book)).toJson(QJsonDocument::Compact);
}
}

// Сокет живёт вместе с диалогом; сохранение новых строк выполняет вызывающий код.
void syncCatalog(QWidget *parent, const QList<Book> &books,
                 const std::function<bool(const QList<Book>&)> &apply)
{
    QDialog d(parent);
    d.setWindowTitle(QObject::tr("Синхронизация по UDP"));
    QFormLayout form(&d);
    QSpinBox local, remote;
    local.setRange(MIN_PORT, MAX_PORT);
    local.setValue(DEFAULT_LISTEN_PORT);
    remote.setRange(MIN_PORT, MAX_PORT);
    remote.setValue(DEFAULT_PEER_PORT);
    QLineEdit host(QString::fromLatin1(DEFAULT_PEER_ADDRESS));
    QLabel status(QObject::tr("Сначала запустите приём на двух экземплярах. Не используйте открытый Интернет."));
    status.setWordWrap(true);
    QPushButton listen(QObject::tr("Начать приём")), send(QObject::tr("Отправить снимок каталога"));
    form.addRow(QObject::tr("Свой порт"), &local);
    form.addRow(QObject::tr("IPv4 получателя"), &host);
    form.addRow(QObject::tr("Порт получателя"), &remote);
    form.addRow(&listen, &send);
    form.addRow(&status);
    QUdpSocket socket;
    QHash<QString,int> last;
    QSet<QByteArray> existing;
    for (const auto &b : books) existing.insert(bookKey(b));
    const auto sender = QUuid::createUuid().toString(QUuid::WithoutBraces);
    int revision = NO_ACCEPTED_REVISION;
    QObject::connect(&listen, &QPushButton::clicked, &d, [&] {
        socket.close();
        status.setText(socket.bind(QHostAddress::AnyIPv4, quint16(local.value()), QUdpSocket::DontShareAddress)
                       ? QObject::tr("Приём запущен.") : socket.errorString());
    });
    // Отправляем небольшой снимок на IPv4-адрес получателя; доставку не подтверждаем.
    QObject::connect(&send, &QPushButton::clicked, &d, [&] {
        QHostAddress address;
        if (!address.setAddress(host.text().trimmed()) || address.protocol() != QAbstractSocket::IPv4Protocol || address == QHostAddress::Broadcast || address.isMulticast()) {
            status.setText(QObject::tr("Введите корректный IPv4 получателя."));
            return;
        }
        if (socket.state() != QAbstractSocket::BoundState) {
            status.setText(QObject::tr("Сначала запустите приём."));
            return;
        }
        QJsonArray rows;
        for (const auto &b : books) rows.append(bookFields(b));
        const auto bytes = QJsonDocument(QJsonObject{{"type",SNAPSHOT_TYPE},{"sender",sender},
            {"revision",++revision},{"books",rows}}).toJson(QJsonDocument::Compact);
        if (bytes.size() > MAX_DATAGRAM_BYTES) {
            status.setText(QObject::tr("Снимок больше %1 байт. Для большого каталога используйте экспорт.").arg(MAX_DATAGRAM_BYTES));
            return;
        }
        status.setText(socket.writeDatagram(bytes,address,quint16(remote.value())) == bytes.size()
                       ? QObject::tr("Снимок отправлен. UDP не подтверждает доставку.") : socket.errorString());
    });
    // Отклоняем неверные и повторные версии, прежде чем применить весь пакет.
    QObject::connect(&socket, &QUdpSocket::readyRead, &d, [&] {
        while (socket.hasPendingDatagrams()) {
            if (socket.pendingDatagramSize() > MAX_DATAGRAM_BYTES) { socket.readDatagram(nullptr, 0); continue; }
            QByteArray bytes(int(socket.pendingDatagramSize()), Qt::Uninitialized);
            if (socket.readDatagram(bytes.data(), bytes.size()) < 0) continue;
            const auto o = QJsonDocument::fromJson(bytes).object();
            const auto id = o.value("sender").toString();
            const int v = o.value("revision").toInt();
            if (o.value("type") != QJsonValue(SNAPSHOT_TYPE) || QUuid(id).isNull()
                || id == sender || v <= last.value(id, NO_ACCEPTED_REVISION) || !o.value("books").isArray()) continue;
            const auto rows = o.value("books").toArray();
            QList<Book> ready;
            QSet<QByteArray> pending;
            bool valid = true;
            for (const auto &item : rows) {
                const auto a = item.toArray();
                if (a.size() != CatalogColumns::BOOK_FIELD_COUNT) {
                    valid = false;
                    break;
                }
                const Book b{a[CatalogColumns::TITLE].toString().trimmed(),
                             a[CatalogColumns::AUTHOR].toString().trimmed(),
                             a[CatalogColumns::GENRE].toString().trimmed(),
                             a[CatalogColumns::RATING].toInt()};
                if (!BookValidation::isValid(b)) {
                    valid = false;
                    break;
                }
                const auto k = bookKey(b);
                if (!existing.contains(k) && !pending.contains(k)) { ready.append(b); pending.insert(k); }
            }
            if (!valid) { status.setText(QObject::tr("Повреждённый снимок отклонён.")); continue; }
            if (!ready.isEmpty() && !apply(ready)) continue;
            last.insert(id,v);
            existing.unite(pending);
            status.setText(QObject::tr("Снимок принят; добавлено книг: %1.").arg(ready.size()));
        }
    });
    d.exec();
}
