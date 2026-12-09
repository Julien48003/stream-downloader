#include "ytdownloader/core/Types.h"

#include <QCoreApplication>

namespace ytd {

QString taskStateText(TaskState state)
{
    switch (state) {
    case TaskState::Queued:      return QCoreApplication::translate("TaskState", "Queued");
    case TaskState::Preparing:   return QCoreApplication::translate("TaskState", "Preparing");
    case TaskState::Downloading: return QCoreApplication::translate("TaskState", "Downloading");
    case TaskState::Paused:      return QCoreApplication::translate("TaskState", "Paused");
    case TaskState::Finalizing:  return QCoreApplication::translate("TaskState", "Finalizing");
    case TaskState::Completed:   return QCoreApplication::translate("TaskState", "Completed");
    case TaskState::Failed:      return QCoreApplication::translate("TaskState", "Failed");
    case TaskState::Canceled:    return QCoreApplication::translate("TaskState", "Canceled");
    }
    return {};
}

QString taskStateKey(TaskState state)
{
    switch (state) {
    case TaskState::Queued:      return QStringLiteral("queued");
    case TaskState::Preparing:   return QStringLiteral("preparing");
    case TaskState::Downloading: return QStringLiteral("downloading");
    case TaskState::Paused:      return QStringLiteral("paused");
    case TaskState::Finalizing:  return QStringLiteral("finalizing");
    case TaskState::Completed:   return QStringLiteral("completed");
    case TaskState::Failed:      return QStringLiteral("failed");
    case TaskState::Canceled:    return QStringLiteral("canceled");
    }
    return QStringLiteral("queued");
}

TaskState taskStateFromKey(const QString& key, TaskState fallback)
{
    const QString normalized = key.trimmed().toLower();
    if (normalized == QLatin1String("queued"))      return TaskState::Queued;
    if (normalized == QLatin1String("preparing"))   return TaskState::Preparing;
    if (normalized == QLatin1String("downloading")) return TaskState::Downloading;
    if (normalized == QLatin1String("paused"))      return TaskState::Paused;
    if (normalized == QLatin1String("finalizing"))  return TaskState::Finalizing;
    if (normalized == QLatin1String("completed"))   return TaskState::Completed;
    if (normalized == QLatin1String("failed"))      return TaskState::Failed;
    if (normalized == QLatin1String("canceled"))    return TaskState::Canceled;
    return fallback;
}

bool isActiveState(TaskState state)
{
    return state == TaskState::Preparing
        || state == TaskState::Downloading
        || state == TaskState::Finalizing;
}

bool isTerminalState(TaskState state)
{
    return state == TaskState::Completed
        || state == TaskState::Failed
        || state == TaskState::Canceled;
}

} // namespace ytd
