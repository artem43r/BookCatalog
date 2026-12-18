#include <QApplication>
#include "mainwindow.h"
#include "cataloglog.h"
#include <QDebug>

// Initialize application identity and logging before the main window opens SQLite.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("QtLabs"));
    QCoreApplication::setApplicationName(QStringLiteral("BookCatalog"));

    installCatalogLog();
    qInfo("Открытие BookCatalog");
    MainWindow window;
    window.show();

    return app.exec();
}
