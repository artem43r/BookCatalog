#include "catalogplatform.h"
#include <QAction>
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QIcon>
#include <QKeySequence>
#include <QMainWindow>
#include <QMenu>
#include <QStandardPaths>
#include <QStatusBar>
#include <QSystemTrayIcon>
#ifdef Q_OS_LINUX
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#endif

namespace {
constexpr int PATH_DISPLAY_MS = 7000;
#ifdef Q_OS_WIN
constexpr int TRAY_UNAVAILABLE_DISPLAY_MS = 5000;
#endif
constexpr int NOTICE_DISPLAY_MS = 4000;
#ifdef Q_OS_LINUX
constexpr int DBUS_TIMEOUT_MS = 2500;
constexpr uint DBUS_NEW_NOTIFICATION_ID = 0;
#endif

// Fall back to the same status message if either notification service is unavailable.
void showNoticeInStatusBar(QMainWindow *window, const QString &message)
{
    qInfo().noquote() << message;
    window->statusBar()->showMessage(message, NOTICE_DISPLAY_MS);
}
}

// Install the platform-specific actions; Linux does not depend on a Windows tray.
void setupCatalogPlatform(QMainWindow *window, QMenu *menu)
{
    auto *paths=menu->addAction(QObject::tr("Пути данных"));
    QObject::connect(paths,&QAction::triggered,window,[window] {
        const auto path=QDir::toNativeSeparators(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
        window->statusBar()->showMessage(path, PATH_DISPLAY_MS);
        qInfo() << "Каталог данных:" << path;
    });

#ifdef Q_OS_WIN
    QSystemTrayIcon *tray=nullptr;
    auto *toggle=menu->addAction(QObject::tr("Свернуть в трей"));
    toggle->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T));
    if(QSystemTrayIcon::isSystemTrayAvailable()) {
        tray=new QSystemTrayIcon(QIcon(QStringLiteral(":/book.png")),window);
        tray->setToolTip(QObject::tr("Каталог книг"));
        auto *items=new QMenu(window);
        items->addAction(QObject::tr("Показать каталог"),window,&QWidget::showNormal);
        items->addAction(QObject::tr("Выход"),qApp,&QApplication::quit);
        tray->setContextMenu(items);
        QObject::connect(tray,&QSystemTrayIcon::activated,window,[window](auto reason) {
            if(reason==QSystemTrayIcon::Trigger || reason==QSystemTrayIcon::DoubleClick) { window->showNormal(); window->raise(); window->activateWindow(); }
        });
        tray->show();
    }
    QObject::connect(toggle,&QAction::triggered,window,[window,tray] {
        if(tray && tray->isVisible()) window->hide();
        else window->statusBar()->showMessage(QObject::tr("Системный трей недоступен."), TRAY_UNAVAILABLE_DISPLAY_MS);
    });
#endif

    auto *notice=menu->addAction(QObject::tr("Проверить уведомление"));
    notice->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_M));
    QObject::connect(notice,&QAction::triggered,window,[window
#ifdef Q_OS_WIN
        ,tray
#endif
    ]{
        const auto title=QObject::tr("Каталог книг");
        const auto message=QObject::tr("Уведомление BookCatalog");
#ifdef Q_OS_WIN
        if(tray && tray->isVisible() && QSystemTrayIcon::supportsMessages()) {
            tray->showMessage(title,message,QSystemTrayIcon::Information, NOTICE_DISPLAY_MS);
            return;
        }
#elif defined(Q_OS_LINUX)
        auto bus=QDBusConnection::sessionBus();
        if(bus.isConnected()) {
            auto msg=QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.Notifications"),
                QStringLiteral("/org/freedesktop/Notifications"),QStringLiteral("org.freedesktop.Notifications"),QStringLiteral("Notify"));
            msg.setArguments({QStringLiteral("BookCatalog"),QVariant::fromValue(DBUS_NEW_NOTIFICATION_ID),QString(),title,message,QStringList(),QVariantMap(),NOTICE_DISPLAY_MS});
            auto *watcher=new QDBusPendingCallWatcher(bus.asyncCall(msg, DBUS_TIMEOUT_MS),window);
            // The desktop bus may answer asynchronously after the window is shown.
            QObject::connect(watcher,&QDBusPendingCallWatcher::finished,window,[window,message](QDBusPendingCallWatcher *w) {
                if (w->isError())
                    showNoticeInStatusBar(window, message);
                w->deleteLater();
            });
            return;
        }
#endif
        showNoticeInStatusBar(window, message);
    });
}
