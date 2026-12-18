#include "catalogsync.h"
#include "mainwindow.h"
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
QByteArray key(const Book &b)
{
    return QJsonDocument(QJsonArray{b.title,b.author,b.genre,b.rating}).toJson(QJsonDocument::Compact);
}
}

void syncCatalog(QWidget *parent, const QList<Book> &books,
                 const std::function<bool(const QList<Book>&)> &apply)
{
    QDialog d(parent);
    d.setWindowTitle(QObject::tr("Синхронизация по UDP"));
    QFormLayout form(&d);
    QSpinBox local, remote;
    local.setRange(1024, 65535); local.setValue(45454);
    remote.setRange(1024, 65535); remote.setValue(45456);
    QLineEdit host(QStringLiteral("127.0.0.1"));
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
    for (const auto &b : books) existing.insert(key(b));
    const auto sender = QUuid::createUuid().toString(QUuid::WithoutBraces);
    int revision = 0;
    QObject::connect(&listen, &QPushButton::clicked, &d, [&] {
        socket.close();
        status.setText(socket.bind(QHostAddress::AnyIPv4, quint16(local.value()), QUdpSocket::DontShareAddress)
                       ? QObject::tr("Приём запущен.") : socket.errorString());
    });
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
        for (const auto &b : books) rows.append(QJsonArray{b.title,b.author,b.genre,b.rating});
        const auto bytes = QJsonDocument(QJsonObject{{"type","book-catalog"},{"sender",sender},
            {"revision",++revision},{"books",rows}}).toJson(QJsonDocument::Compact);
        if (bytes.size() > MAX_DATAGRAM_BYTES) {
            status.setText(QObject::tr("Снимок больше 1200 байт. Для большого каталога используйте экспорт."));
            return;
        }
        status.setText(socket.writeDatagram(bytes,address,quint16(remote.value())) == bytes.size()
                       ? QObject::tr("Снимок отправлен. UDP не подтверждает доставку.") : socket.errorString());
    });
    QObject::connect(&socket, &QUdpSocket::readyRead, &d, [&] {
        while (socket.hasPendingDatagrams()) {
            if (socket.pendingDatagramSize() > MAX_DATAGRAM_BYTES) { socket.readDatagram(nullptr, 0); continue; }
            QByteArray bytes(int(socket.pendingDatagramSize()), Qt::Uninitialized);
            if (socket.readDatagram(bytes.data(), bytes.size()) < 0) continue;
            const auto o = QJsonDocument::fromJson(bytes).object();
            const auto id = o.value("sender").toString();
            const int v = o.value("revision").toInt();
            if (o.value("type") != QJsonValue("book-catalog") || QUuid(id).isNull()
                || id == sender || v <= last.value(id) || !o.value("books").isArray()) continue;
            const auto rows = o.value("books").toArray();
            QList<Book> ready;
            QSet<QByteArray> pending;
            bool valid = true;
            for (const auto &item : rows) {
                const auto a = item.toArray();
                if (a.size() != 4) { valid = false; break; }
                Book b{a[0].toString().trimmed(),a[1].toString().trimmed(),a[2].toString().trimmed(),a[3].toInt()};
                if (b.title.isEmpty() || b.author.isEmpty() || b.genre.isEmpty() || b.rating < 1 || b.rating > 5) { valid = false; break; }
                const auto k = key(b);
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
