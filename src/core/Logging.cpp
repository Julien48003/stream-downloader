#include "ytdownloader/core/Logging.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QStandardPaths>
#include <QTextStream>

#include <cstdio>
#include <cstdlib>

namespace ytd::Logging {
namespace {

QMutex g_mutex;
QFile* g_file = nullptr;
QString g_path;

QString levelName(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg:    return QStringLiteral("DEBUG");
    case QtInfoMsg:     return QStringLiteral("INFO");
    case QtWarningMsg:  return QStringLiteral("WARN");
    case QtCriticalMsg: return QStringLiteral("ERROR");
    case QtFatalMsg:    return QStringLiteral("FATAL");
    }
    return QStringLiteral("INFO");
}

void messageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    const QString formatted = QStringLiteral("%1 [%2] %3%4")
        .arg(QDateTime::currentDateTime().toString(Qt::ISODate),
             levelName(type),
             message,
             (context.file && type >= QtWarningMsg)
                 ? QStringLiteral(" (%1:%2)").arg(QString::fromUtf8(context.file)).arg(context.line)
                 : QString());

    QMutexLocker locker(&g_mutex);
    if (g_file && g_file->isOpen()) {
        QTextStream stream(g_file);
        stream.setEncoding(QStringConverter::Utf8);
        stream << formatted << '\n';
        stream.flush();
    }
    std::fprintf(stderr, "%s\n", formatted.toLocal8Bit().constData());
    std::fflush(stderr);

    if (type == QtFatalMsg)
        std::abort();
}

} // namespace

QString logDirectory()
{
    QString directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (directory.isEmpty())
        directory = QDir(QDir::homePath()).filePath(QStringLiteral(".stream-downloader"));
    directory = QDir(directory).filePath(QStringLiteral("logs"));
    QDir().mkpath(directory);
    return directory;
}

QString defaultLogPath()
{
    return QDir(logDirectory()).filePath(QStringLiteral("streamdownloader.log"));
}

bool install(const QString& logFilePath)
{
    QMutexLocker locker(&g_mutex);

    if (g_file) {
        g_file->close();
        delete g_file;
        g_file = nullptr;
    }

    g_path = logFilePath.isEmpty() ? defaultLogPath() : logFilePath;
    QDir().mkpath(QFileInfo(g_path).absolutePath());

    if (QFileInfo::exists(g_path) && QFileInfo(g_path).size() > 2 * 1024 * 1024) {
        const QString previous = g_path + QStringLiteral(".1");
        QFile::remove(previous);
        QFile::rename(g_path, previous);
    }

    g_file = new QFile(g_path);
    if (!g_file->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        delete g_file;
        g_file = nullptr;
        return false;
    }

    qInstallMessageHandler(messageHandler);
    return true;
}

void info(const QString& message)
{
    qInfo().noquote() << message;
}

void warning(const QString& message)
{
    qWarning().noquote() << message;
}

void critical(const QString& message)
{
    qCritical().noquote() << message;
}

} // namespace ytd::Logging
