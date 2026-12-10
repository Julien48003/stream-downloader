#include "ytdownloader/core/Logging.h"
#include "ytdownloader/core/ToolResolver.h"
#include "ytdownloader/ui/IconFactory.h"
#include "ytdownloader/ui/MainWindow.h"
#include "ytdownloader/ui/Theme.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleFactory>
#include <QTimer>

#include <cstdio>

namespace {

void migrateLegacyData()
{
    const QString newDirectory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (newDirectory.isEmpty())
        return;

    QDir newDir(newDirectory);
    QDir parent = newDir;
    if (!parent.cdUp())
        return;

    const QString oldDirectory = parent.filePath(QStringLiteral("YT Downloader"));
    if (!QFileInfo(oldDirectory).isDir())
        return;

    QDir().mkpath(newDirectory);
    int copied = 0;
    for (const QString& fileName : { QStringLiteral("settings.ini"),
                                     QStringLiteral("history.json"),
                                     QStringLiteral("session.json") }) {
        const QString destination = newDir.filePath(fileName);
        const QString source = QDir(oldDirectory).filePath(fileName);
        if (!QFileInfo::exists(destination) && QFileInfo::exists(source)
            && QFile::copy(source, destination)) {
            ++copied;
        }
    }
    if (copied > 0) {
        qInfo().noquote() << QStringLiteral(
            "Migrated %1 legacy data file(s) from YT Downloader.").arg(copied);
    }
}

} // namespace

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("Julien48003"));
    QApplication::setOrganizationDomain(QStringLiteral("github.com/Julien48003"));
    QApplication::setApplicationName(QStringLiteral("Stream Downloader"));
    QApplication::setApplicationVersion(QStringLiteral(YTD_VERSION));
    QApplication::setApplicationDisplayName(QStringLiteral("Stream Downloader"));

    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));

    const QStringList availableStyles = QStyleFactory::keys();
    const QString preferredStyle = availableStyles.contains(QStringLiteral("windowsvista"),
                                                            Qt::CaseInsensitive)
        ? QStringLiteral("windowsvista")
        : (availableStyles.contains(QStringLiteral("Windows"), Qt::CaseInsensitive)
               ? QStringLiteral("Windows")
               : QString());
    if (!preferredStyle.isEmpty()) {
        if (QStyle* style = QStyleFactory::create(preferredStyle))
            QApplication::setStyle(style);
    }

    QFont applicationFont(QStringLiteral("Segoe UI"));
    applicationFont.setPointSizeF(9.0);
    QApplication::setFont(applicationFont);
    application.setStyleSheet(ytd::Theme::applicationStyleSheet());

    QApplication::setWindowIcon(ytd::IconFactory::appIcon());

    const QString logPath = ytd::Logging::defaultLogPath();
    if (!ytd::Logging::install(logPath))
        std::fprintf(stderr, "Could not open the log file: %s\n",
                     logPath.toLocal8Bit().constData());

    qInfo().noquote() << QStringLiteral("Stream Downloader %1 starting (%2)")
                             .arg(QStringLiteral(YTD_VERSION),
                                  ytd::ToolResolver::applicationDirectory());

    qInfo().noquote() << QStringLiteral("Interface: style %1, language English")
                             .arg(preferredStyle.isEmpty() ? QStringLiteral("native")
                                                           : preferredStyle);

    migrateLegacyData();

    ytd::MainWindow window;
    window.show();

    const QStringList arguments = application.arguments();
    if (arguments.contains(QStringLiteral("--smoke-test"))) {
        qInfo().noquote() << QStringLiteral("Startup test mode: automatic shutdown.");
        QTimer::singleShot(1500, &application, [&application] {
            qInfo().noquote() << QStringLiteral("Startup test succeeded.");
            application.exit(0);
        });
    }

    return application.exec();
}
