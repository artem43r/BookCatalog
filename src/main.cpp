#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("QtLabs"));
    QCoreApplication::setApplicationName(QStringLiteral("BookCatalog"));

    MainWindow window;
    window.show();

    return app.exec();
}
