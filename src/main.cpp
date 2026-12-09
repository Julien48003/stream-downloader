#include "ytdownloader/core/Logging.h"
#include "ytdownloader/core/ToolResolver.h"
#include "ytdownloader/ui/IconFactory.h"
#include "ytdownloader/ui/MainWindow.h"
#include "ytdownloader/ui/Theme.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QStyle>
#include <QStyleFactory>
#include <QTimer>

#include <cstdio>

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("Julien48003"));
    QApplication::setOrganizationDomain(QStringLiteral("github.com/Julien48003"));
    QApplication::setApplicationName(QStringLiteral("YT Downloader"));
    QApplication::setApplicationVersion(QStringLiteral(YTD_VERSION));
    QApplication::setApplicationDisplayName(QStringLiteral("YT Downloader"));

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

    qInfo().noquote() << QStringLiteral("YT Downloader %1 starting (%2)")
                             .arg(QStringLiteral(YTD_VERSION),
                                  ytd::ToolResolver::applicationDirectory());

    qInfo().noquote() << QStringLiteral("Interface: style %1, language English")
                             .arg(preferredStyle.isEmpty() ? QStringLiteral("native")
                                                           : preferredStyle);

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
