#include <QApplication>
#include "mainwindow.h"
#include "cataloglog.h"
#include <QDebug>

// Задаём имя приложения и включаем журнал до открытия SQLite главным окном.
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
