#pragma once

#include <QIcon>

namespace ytd::IconFactory {

enum class Icon {
    App,
    Add,
    Start,
    Pause,
    Stop,
    Folder,
    Settings,
    History,
    Remove,
    OpenFile,
    Refresh,
    Info,
    Logs
};

QIcon icon(Icon icon);
QIcon appIcon();

} // namespace ytd::IconFactory
