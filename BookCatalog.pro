QT += widgets concurrent sql network
CONFIG += c++17
DEFINES += QT_MESSAGELOGCONTEXT
CONFIG -= app_bundle

TEMPLATE = app
TARGET = BookCatalog

SOURCES += \
    src/main.cpp \
    src/windows/mainwindow.cpp \
    src/windows/catalogsync.cpp \
    src/windows/catalogweather.cpp \
    src/windows/cataloglog.cpp

HEADERS += \
    src/windows/mainwindow.h \
    src/windows/catalogsync.h \
    src/windows/catalogweather.h \
    src/windows/cataloglog.h

INCLUDEPATH += src/windows

RESOURCES += resources/catalog.qrc
