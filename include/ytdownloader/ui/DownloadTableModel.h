#pragma once

#include <QAbstractTableModel>
#include <QVector>
#include <QUuid>

namespace ytd {

class DownloadManager;

class DownloadTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column {
        NameColumn = 0,
        FormatColumn,
        QualityColumn,
        SizeColumn,
        ProgressColumn,
        SpeedColumn,
        StateColumn,
        ColumnCount
    };

    enum Role {
        IdRole = Qt::UserRole + 1,
        ProgressRole,
        StateRole,
        FilePathRole
    };

    explicit DownloadTableModel(DownloadManager* manager, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;

private:
    void syncRows();
    void handleTaskAdded(const QUuid& id);
    void handleTaskUpdated(const QUuid& id);
    void handleTaskRemoved(const QUuid& id);
    int rowForId(const QUuid& id) const;

    DownloadManager* m_manager = nullptr;
    QVector<QUuid> m_ids;
};

} // namespace ytd
