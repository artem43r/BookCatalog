#include "cataloglog.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMessageLogContext>
#include <QMutex>
#include <QStandardPaths>
#include <QRegularExpression>
#include <cstdio>

// Keep the journal beside the SQLite data, independent of how the app was launched.
QString catalogLogPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("log.txt");
}

namespace {
QMutex lock;
constexpr int LAST_PATH_COMPONENT = -1;
constexpr size_t BYTE_SIZE = sizeof(char);

// Keep each message whole when worker threads log concurrently; fall back to stderr if needed.
void writeLog(QtMsgType type,const QMessageLogContext &ctx,const QString &message)
{
    const char *level="DEBUG";
    switch(type) {
    case QtInfoMsg: level="INFO"; break;
    case QtWarningMsg: level="WARNING"; break;
    case QtCriticalMsg: level="CRITICAL"; break;
    case QtFatalMsg: level="FATAL"; break;
    case QtDebugMsg: break;
    }
    const auto now=QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
    const auto base=ctx.file ? QString::fromUtf8(ctx.file).section(QRegularExpression(QStringLiteral("[/\\\\]")),LAST_PATH_COMPONENT) : QStringLiteral("?");
    const auto line=QStringLiteral("%1 [%2] %3:%4 %5\n").arg(now,QString::fromLatin1(level),base).arg(ctx.line).arg(message).toUtf8();
    QMutexLocker hold(&lock);
    QFile file(catalogLogPath());
    if(file.open(QIODevice::WriteOnly|QIODevice::Append)) {
        if(file.write(line)==line.size() && file.flush()) return;
    }
    std::fwrite(line.constData(), BYTE_SIZE, size_t(line.size()), stderr);
    std::fflush(stderr);
}
}

// Create the directory before installing the writer, including on the first launch.
void installCatalogLog()
{
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    qInstallMessageHandler(writeLog);
}
