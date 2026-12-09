#include "ytdownloader/core/ToolResolver.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>

namespace ytd {
namespace {

QString findInDirectories(const QString& executable)
{
    for (const QString& directory : ToolResolver::searchDirectories()) {
        const QString candidate = QDir(directory).filePath(executable);
        if (QFileInfo::exists(candidate) && QFileInfo(candidate).isFile())
            return QDir::cleanPath(candidate);
    }
    return {};
}

ToolStatus query(const QString& executable, const QStringList& arguments)
{
    ToolStatus status;
    status.path = executable;
    if (executable.isEmpty()) {
        status.error = QStringLiteral("Component not found.");
        return status;
    }

    QProcess process;
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start(executable, arguments);
    if (!process.waitForStarted(5000)) {
        status.error = QStringLiteral("The component could not be started.");
        return status;
    }
    if (!process.waitForFinished(8000)) {
        process.kill();
        process.waitForFinished(1500);
        status.error = QStringLiteral("The component is not responding.");
        return status;
    }

    QString output = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    if (output.isEmpty())
        output = QString::fromUtf8(process.readAllStandardError()).trimmed();
    status.version = output.section(QLatin1Char('\n'), 0, 0).trimmed();
    if (process.exitCode() != 0 && status.version.isEmpty())
        status.error = QStringLiteral("The component reported an error.");
    return status;
}

} // namespace

QString ToolResolver::applicationDirectory()
{
    return QCoreApplication::applicationDirPath();
}

QStringList ToolResolver::searchDirectories()
{
    const QString app = applicationDirectory();
    QStringList directories;
    directories << app
                << QDir(app).filePath(QStringLiteral("tools"))
                << QDir(app).filePath(QStringLiteral("../tools"))
                << QDir(app).filePath(QStringLiteral("../../tools"))
                << QDir(app).filePath(QStringLiteral("../../../tools"));
    directories.removeDuplicates();
    return directories;
}

QString ToolResolver::findYtDlp()
{
    const QString bundled = findInDirectories(QStringLiteral("yt-dlp.exe"));
    if (!bundled.isEmpty())
        return bundled;

    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("yt-dlp"));
    if (!onPath.isEmpty())
        return QDir::cleanPath(onPath);

    return {};
}

QString ToolResolver::findFfmpeg()
{
    const QString bundled = findInDirectories(QStringLiteral("ffmpeg.exe"));
    if (!bundled.isEmpty())
        return bundled;

    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    if (!onPath.isEmpty())
        return QDir::cleanPath(onPath);

    return {};
}

QString ToolResolver::findFfprobe()
{
    const QString bundled = findInDirectories(QStringLiteral("ffprobe.exe"));
    if (!bundled.isEmpty())
        return bundled;

    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("ffprobe"));
    if (!onPath.isEmpty())
        return QDir::cleanPath(onPath);

    return {};
}

ToolStatus ToolResolver::queryYtDlp()
{
    return query(findYtDlp(), { QStringLiteral("--version") });
}

ToolStatus ToolResolver::queryFfmpeg()
{
    return query(findFfmpeg(), { QStringLiteral("-version") });
}

ToolStatus ToolResolver::queryFfprobe()
{
    return query(findFfprobe(), { QStringLiteral("-version") });
}

QString ToolResolver::ffmpegDirectory()
{
    const QString path = findFfmpeg();
    return path.isEmpty() ? QString() : QFileInfo(path).absolutePath();
}

} // namespace ytd
