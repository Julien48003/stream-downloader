#include "ytdownloader/ui/HelpDialog.h"

#include <QDialogButtonBox>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace ytd {

HelpDialog::HelpDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Stream Downloader Help"));
    resize(700, 560);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    auto* browser = new QTextBrowser(this);
    browser->setOpenExternalLinks(true);
    browser->setHtml(tr(
        "<h2>Stream Downloader</h2>"
        "<p>Stream Downloader manages downloads for video and live streams you "
        "own or are authorized to download. Supported sources include YouTube, "
        "Twitch, Kick and other sites handled by yt-dlp. The software does not "
        "bypass technical protection, DRM or access restrictions.</p>"

        "<h3>Add a download</h3>"
        "<ol>"
        "<li>Click <b>Add Task</b> (Ctrl+N) or use the toolbar button.</li>"
        "<li>Paste a video, VOD, clip or live channel address, then click "
        "<b>Analyze</b>.</li>"
        "<li>Choose a format and quality. Check the destination folder.</li>"
        "<li>Click <b>Download</b>. The task starts automatically, up to the "
        "maximum number of simultaneous downloads set in Settings.</li>"
        "</ol>"

        "<h3>Live streams</h3>"
        "<p>Live Twitch and Kick channels can be recorded. Recording starts when "
        "the task starts and continues until the stream ends or you cancel the "
        "task. Pausing is unavailable for live recordings. A fully saved live file "
        "is produced when the stream ends. Canceling or removing an active live "
        "task asks for confirmation and deletes its temporary recording.</p>"

        "<h3>Manage tasks</h3>"
        "<ul>"
        "<li><b>Start / Resume</b>: restart a paused, failed or canceled task.</li>"
        "<li><b>Pause</b>: stop a regular transfer cleanly. It can be resumed "
        "when the source supports it.</li>"
        "<li><b>Cancel</b>: stop the transfer and delete its temporary files.</li>"
        "<li><b>Open Folder</b>: reveal the file in Windows Explorer.</li>"
        "<li><b>Open File</b>: open a completed file that still exists.</li>"
        "<li><b>Remove</b>: remove the task from the list. A downloaded file is "
        "never deleted automatically.</li>"
        "</ul>"

        "<h3>Formats and components</h3>"
        "<p>The engine uses the free <b>yt-dlp</b> component. Merging video and "
        "audio and converting audio use <b>ffmpeg</b>. Both are supplied with "
        "the installed application. The menu <b>Tools &gt; Check Components</b> "
        "shows their status and version.</p>"

        "<h3>Settings and history</h3>"
        "<p>Settings are stored in an INI file and history in a JSON file, both "
        "in the user profile. They survive restarts and application updates.</p>"

        "<h3>Troubleshooting</h3>"
        "<p>Use <b>Tools &gt; Check Components</b>, then "
        "<b>Tools &gt; Open Log Folder</b>. Error messages in the interface "
        "describe the likely cause: network, write permissions, unavailable "
        "content or insufficient disk space.</p>"

        "<h3>Terms of use</h3>"
        "<p>You must respect copyright and the source site's terms of use. Use "
        "this software only for content you own or are explicitly authorized to "
        "download. Playlists are not supported. Stream Downloader is proprietary "
        "software; copying and redistribution are prohibited.</p>"
    ));

    layout->addWidget(browser, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->button(QDialogButtonBox::Close)->setText(tr("Close"));
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
}

} // namespace ytd
