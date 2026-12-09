#include "ytdownloader/core/DownloadEngine.h"

namespace ytd {

DownloadEngine::DownloadEngine(QObject* parent)
    : QObject(parent)
{
}

DownloadEngine::~DownloadEngine() = default;

void DownloadEngine::abortImmediately()
{
    cancel();
}

} // namespace ytd
