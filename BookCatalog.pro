QT += widgets concurrent sql network
CONFIG += c++17
CONFIG -= app_bundle

TEMPLATE = app
TARGET = BookCatalog

SOURCES += \
    src/main.cpp \
    src/windows/mainwindow.cpp \
    src/windows/catalogsync.cpp

HEADERS += \
    src/windows/mainwindow.h \
    src/windows/catalogsync.h

INCLUDEPATH += src/windows

RESOURCES += resources/catalog.qrc
