#include "ytdownloader/core/UrlValidator.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <QUrl>

namespace ytd::UrlValidator {
namespace {

const QStringList& mediaSuffixes()
{
    static const QStringList suffixes = {
        QStringLiteral("mp4"), QStringLiteral("m4v"), QStringLiteral("mkv"),
        QStringLiteral("webm"), QStringLiteral("mov"), QStringLiteral("avi"),
        QStringLiteral("flv"), QStringLiteral("ts"),
        QStringLiteral("mp3"), QStringLiteral("m4a"), QStringLiteral("aac"),
        QStringLiteral("ogg"), QStringLiteral("opus"), QStringLiteral("wav"),
        QStringLiteral("flac")
    };
    return suffixes;
}

bool isReservedName(const QString& baseName)
{
    static const QStringList reserved = {
        QStringLiteral("CON"), QStringLiteral("PRN"), QStringLiteral("AUX"),
        QStringLiteral("NUL"), QStringLiteral("COM1"), QStringLiteral("COM2"),
        QStringLiteral("COM3"), QStringLiteral("COM4"), QStringLiteral("COM5"),
        QStringLiteral("COM6"), QStringLiteral("COM7"), QStringLiteral("COM8"),
        QStringLiteral("COM9"), QStringLiteral("LPT1"), QStringLiteral("LPT2"),
        QStringLiteral("LPT3"), QStringLiteral("LPT4"), QStringLiteral("LPT5"),
        QStringLiteral("LPT6"), QStringLiteral("LPT7"), QStringLiteral("LPT8"),
        QStringLiteral("LPT9")
    };
    return reserved.contains(baseName.toUpper());
}

} // namespace

QString normalized(const QString& input)
{
    QString text = input.trimmed();
    if (text.isEmpty())
        return text;

    if (text.startsWith(QStringLiteral("//")))
        text.prepend(QStringLiteral("https:"));
    else if (!text.contains(QStringLiteral("://")))
        text.prepend(QStringLiteral("https://"));

    return text;
}

bool isValidHttpUrl(const QString& input)
{
    if (input.trimmed().isEmpty())
        return false;

    const QUrl url(normalized(input), QUrl::StrictMode);
    if (!url.isValid())
        return false;
    if (url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("https"))
        return false;
    if (url.host().trimmed().isEmpty())
        return false;
    if (url.host().contains(QLatin1Char(' ')))
        return false;
    return true;
}

bool looksLikeDirectMedia(const QString& url)
{
    const QUrl parsed(normalized(url));
    const QString path = parsed.path();
    const int dot = path.lastIndexOf(QLatin1Char('.'));
    if (dot < 0)
        return false;
    return mediaSuffixes().contains(path.mid(dot + 1).toLower());
}

QString fileNameFromUrl(const QString& url)
{
    const QUrl parsed(normalized(url));
    QString name = parsed.fileName(QUrl::FullyDecoded);
    if (name.trimmed().isEmpty()) {
        const QString path = parsed.path();
        const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        if (!parts.isEmpty())
            name = QUrl::fromPercentEncoding(parts.last().toUtf8());
    }
    if (name.trimmed().isEmpty())
        name = QStringLiteral("download");
    return sanitizeFileName(name);
}

QString sanitizeFileName(const QString& name)
{
    QString result;
    result.reserve(name.size());

    static const QRegularExpression invalid(
        QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1F]"));
    for (const QChar character : name) {
        if (invalid.match(QString(character)).hasMatch())
            result.append(QLatin1Char('_'));
        else
            result.append(character);
    }

    while (result.endsWith(QLatin1Char('.')) || result.endsWith(QLatin1Char(' ')))
        result.chop(1);
    result = result.trimmed();

    if (result.isEmpty())
        result = QStringLiteral("download");

    const int dot = result.indexOf(QLatin1Char('.'));
    const QString base = dot >= 0 ? result.left(dot) : result;
    if (isReservedName(base))
        result.prepend(QLatin1Char('_'));

    if (result.size() > 150) {
        const QFileInfo info(result);
        const QString suffix = info.suffix();
        const int keep = suffix.isEmpty() ? 150 : 140;
        result = result.left(keep);
        if (!suffix.isEmpty())
            result += QLatin1Char('.') + suffix;
    }

    return result;
}

QString uniqueFilePath(const QString& directory, const QString& fileName)
{
    const QDir dir(directory);
    QString candidate = dir.filePath(fileName);
    if (!QFileInfo::exists(candidate))
        return candidate;

    const QFileInfo info(fileName);
    const QString suffix = info.completeSuffix();
    const QString base = suffix.isEmpty()
        ? info.fileName()
        : info.fileName().left(info.fileName().size() - suffix.size() - 1);

    for (int index = 2; index < 1000; ++index) {
        const QString name = suffix.isEmpty()
            ? QStringLiteral("%1 (%2)").arg(base).arg(index)
            : QStringLiteral("%1 (%2).%3").arg(base).arg(index).arg(suffix);
        candidate = dir.filePath(name);
        if (!QFileInfo::exists(candidate))
            return candidate;
    }

    return dir.filePath(QStringLiteral("%1_%2").arg(QDateTime::currentMSecsSinceEpoch()).arg(fileName));
}

bool isWritableDirectory(const QString& directory)
{
    if (directory.trimmed().isEmpty())
        return false;

    QFileInfo info(directory);
    if (!info.exists() || !info.isDir())
        return false;

    QTemporaryFile probe(QDir(directory).filePath(QStringLiteral(".ytd-write-test-XXXXXX")));
    if (!probe.open())
        return false;
    probe.close();
    return true;
}

bool ensureWritableDirectory(const QString& directory)
{
    if (directory.trimmed().isEmpty())
        return false;

    QDir dir;
    if (!dir.exists(directory) && !dir.mkpath(directory))
        return false;

    return isWritableDirectory(directory);
}

} // namespace ytd::UrlValidator
