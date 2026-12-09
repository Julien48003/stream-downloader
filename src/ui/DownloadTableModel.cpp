#include "ytdownloader/ui/DownloadTableModel.h"

#include "ytdownloader/core/DownloadManager.h"
#include "ytdownloader/core/DownloadTask.h"
#include "ytdownloader/core/Formatting.h"

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QStringList>

namespace ytd {

DownloadTableModel::DownloadTableModel(DownloadManager* manager, QObject* parent)
    : QAbstractTableModel(parent)
    , m_manager(manager)
{
    syncRows();
    if (m_manager) {
        connect(m_manager, &DownloadManager::taskAdded,
                this, &DownloadTableModel::handleTaskAdded);
        connect(m_manager, &DownloadManager::taskUpdated,
                this, &DownloadTableModel::handleTaskUpdated);
        connect(m_manager, &DownloadManager::taskRemoved,
                this, &DownloadTableModel::handleTaskRemoved);
    }
}

void DownloadTableModel::syncRows()
{
    m_ids.clear();
    if (!m_manager)
        return;
    const QList<DownloadTask*> tasks = m_manager->tasks();
    m_ids.reserve(tasks.size());
    for (const DownloadTask* task : tasks)
        m_ids.append(task->id);
}

int DownloadTableModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_ids.size();
}

int DownloadTableModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant DownloadTableModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || !m_manager)
        return {};
    DownloadTask* task = m_manager->task(m_ids.value(index.row()));
    if (!task)
        return {};

    if (role == IdRole)
        return task->id;
    if (role == ProgressRole)
        return task->progressPercent();
    if (role == StateRole)
        return static_cast<int>(task->state);
    if (role == FilePathRole)
        return task->filePath;

    if (role == Qt::TextAlignmentRole) {
        switch (index.column()) {
        case SizeColumn:
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        case FormatColumn:
        case QualityColumn:
        case ProgressColumn:
        case SpeedColumn:
        case StateColumn:
            return static_cast<int>(Qt::AlignCenter);
        default:
            return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
        }
    }

    if (role == Qt::ToolTipRole) {
        switch (index.column()) {
        case NameColumn: {
            QString text = task->url;
            if (!task->filePath.isEmpty())
                text += QStringLiteral("\nFile: %1").arg(task->filePath);
            if (!task->errorMessage.isEmpty())
                text += QStringLiteral("\nError: %1").arg(task->errorMessage);
            return text;
        }
        case FormatColumn:
            return task->extension;
        case QualityColumn:
            if (!task->selector.isEmpty())
                return QStringLiteral("Selector: %1").arg(task->selector);
            return task->quality;
        case SizeColumn:
            if (task->totalBytes > 0)
                return QStringLiteral("%1 bytes").arg(task->totalBytes);
            return QStringLiteral("Unknown size");
        case ProgressColumn:
            if (task->totalBytes > 0) {
                return QStringLiteral("%1 of %2")
                    .arg(Formatting::bytes(task->downloadedBytes),
                         Formatting::bytes(task->totalBytes));
            }
            return QStringLiteral("Progress is being determined");
        case StateColumn:
            return task->errorMessage.isEmpty() ? task->url : task->errorMessage;
        default:
            break;
        }
    }

    if (role == Qt::ForegroundRole && index.column() == StateColumn) {
        switch (task->state) {
        case TaskState::Completed: return QBrush(QColor(0x2f, 0x66, 0x38));
        case TaskState::Failed:    return QBrush(QColor(0x9a, 0x32, 0x2d));
        case TaskState::Canceled:  return QBrush(QColor(0x77, 0x77, 0x77));
        case TaskState::Paused:    return QBrush(QColor(0x80, 0x64, 0x2d));
        case TaskState::Finalizing: return QBrush(QColor(0x4f, 0x5f, 0x6b));
        default: break;
        }
    }

    if (role == Qt::FontRole && index.column() == NameColumn) {
        QFont font;
        if (task->state == TaskState::Completed)
            font.setBold(false);
        return font;
    }

    if (role != Qt::DisplayRole)
        return {};

    switch (index.column()) {
    case NameColumn:
        return task->displayName();
    case FormatColumn:
        return task->displayFormat();
    case QualityColumn:
        return task->quality.isEmpty() ? QStringLiteral("—") : task->quality;
    case SizeColumn:
        return task->displaySize();
    case ProgressColumn:
        return task->displayProgress();
    case SpeedColumn:
        if (task->state == TaskState::Downloading && task->speedBytesPerSecond >= 0.5)
            return Formatting::speed(task->speedBytesPerSecond);
        return QStringLiteral("—");
    case StateColumn:
        return taskStateText(task->state);
    default:
        return {};
    }
}

QVariant DownloadTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::TextAlignmentRole) {
        if (section == NameColumn)
            return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
        if (section == SizeColumn)
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        return static_cast<int>(Qt::AlignCenter);
    }

    if (role != Qt::DisplayRole)
        return {};

    if (orientation == Qt::Horizontal) {
        switch (section) {
        case NameColumn:     return tr("Name");
        case FormatColumn:   return tr("Format");
        case QualityColumn:  return tr("Quality");
        case SizeColumn:     return tr("Size");
        case ProgressColumn: return tr("Progress");
        case SpeedColumn:    return tr("Speed");
        case StateColumn:    return tr("Status");
        default:             return {};
        }
    }
    return QString::number(section + 1);
}

Qt::ItemFlags DownloadTableModel::flags(const QModelIndex& index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

void DownloadTableModel::handleTaskAdded(const QUuid& id)
{
    if (!m_manager)
        return;
    const int row = m_manager->rowOf(id);
    if (row < 0 || m_ids.contains(id))
        return;

    beginInsertRows(QModelIndex(), row, row);
    m_ids.insert(row, id);
    endInsertRows();
}

void DownloadTableModel::handleTaskUpdated(const QUuid& id)
{
    const int row = rowForId(id);
    if (row < 0)
        return;
    emit dataChanged(index(row, 0), index(row, ColumnCount - 1));
}

void DownloadTableModel::handleTaskRemoved(const QUuid& id)
{
    const int row = rowForId(id);
    if (row < 0)
        return;
    beginRemoveRows(QModelIndex(), row, row);
    m_ids.removeAt(row);
    endRemoveRows();
}

int DownloadTableModel::rowForId(const QUuid& id) const
{
    return m_ids.indexOf(id);
}

} // namespace ytd
