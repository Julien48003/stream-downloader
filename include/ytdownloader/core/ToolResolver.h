#pragma once

#include <QString>

namespace ytd {

struct ToolStatus {
    QString path;
    QString version;
    QString error;

    bool available() const { return !path.isEmpty(); }
};

/// Locates the bundled external components without relying on the developer PATH.
class ToolResolver {
public:
    static QString applicationDirectory();
    static QStringList searchDirectories();

    static QString findYtDlp();
    static QString findFfmpeg();
    static QString findFfprobe();

    static ToolStatus queryYtDlp();
    static ToolStatus queryFfmpeg();
    static ToolStatus queryFfprobe();

    static QString ffmpegDirectory();
};

} // namespace ytd
