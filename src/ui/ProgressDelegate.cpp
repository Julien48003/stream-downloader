#include "ytdownloader/ui/ProgressDelegate.h"

#include "ytdownloader/core/Types.h"
#include "ytdownloader/ui/DownloadTableModel.h"

#include <QApplication>
#include <QPainter>
#include <QStyle>

namespace ytd {

ProgressDelegate::ProgressDelegate(QObject* parent)
    : QStyledItemDelegate(parent)
{
}

void ProgressDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                             const QModelIndex& index) const
{
    QStyleOptionViewItem viewOption(option);
    initStyleOption(&viewOption, index);
    const QString text = viewOption.text;
    viewOption.text.clear();

    QStyle* style = viewOption.widget ? viewOption.widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &viewOption, painter, viewOption.widget);

    const int percent = index.data(DownloadTableModel::ProgressRole).toInt();
    const auto state = static_cast<TaskState>(
        index.data(DownloadTableModel::StateRole).toInt());

    QRect bar = viewOption.rect.adjusted(6, 7, -6, -7);
    const int maxWidth = qMax(10, bar.width());
    bar.setWidth(maxWidth);

    QColor track(0xe9, 0xe9, 0xe9);
    QColor border(0xbe, 0xbe, 0xbe);
    QColor fill(0x7f, 0x95, 0xa6);

    if (viewOption.state & QStyle::State_Selected) {
        track = QColor(0xef, 0xf3, 0xf6);
        border = QColor(0xa9, 0xb7, 0xc2);
    }

    switch (state) {
    case TaskState::Completed:
        fill = QColor(0x7d, 0x99, 0x81);
        break;
    case TaskState::Failed:
        fill = QColor(0xb0, 0x84, 0x7f);
        break;
    case TaskState::Paused:
        fill = QColor(0xa8, 0x99, 0x78);
        break;
    case TaskState::Canceled:
        fill = QColor(0xad, 0xad, 0xad);
        break;
    default:
        break;
    }

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);

    const QRectF trackRect(bar);
    painter->fillRect(trackRect, track);
    painter->setPen(border);
    painter->setBrush(Qt::NoBrush);
    painter->drawRect(trackRect.adjusted(0.0, 0.0, -1.0, -1.0));

    if (percent > 0) {
        const qreal fraction = qBound(0.0, percent / 100.0, 1.0);
        QRectF fillRect = trackRect.adjusted(1.0, 1.0, -1.0, -1.0);
        fillRect.setWidth((fillRect.width()) * fraction);
        if (fillRect.width() >= 1.0) {
            painter->fillRect(fillRect, fill);
        }
    }

    painter->setPen(QColor(0x25, 0x2d, 0x33));
    QFont font = viewOption.font;
    font.setPointSizeF(qMax(7.5, font.pointSizeF() - 0.5));
    painter->setFont(font);
    painter->drawText(viewOption.rect, Qt::AlignCenter, text);
    painter->restore();
}

QSize ProgressDelegate::sizeHint(const QStyleOptionViewItem& option,
                                 const QModelIndex& index) const
{
    QSize size = QStyledItemDelegate::sizeHint(option, index);
    size.setHeight(qMax(size.height(), 22));
    return size;
}

} // namespace ytd
