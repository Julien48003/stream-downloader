#include "ytdownloader/ui/IconFactory.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

#include <functional>

namespace ytd::IconFactory {
namespace {

const QColor kInk(0x3d, 0x48, 0x52);
const QColor kDisabled(0xb2, 0xb2, 0xb2);
const QColor kGreen(0x4d, 0x6f, 0x52);
const QColor kAmber(0x8a, 0x6a, 0x35);
const QColor kRed(0x8d, 0x46, 0x40);
const QColor kFolder(0x8a, 0x7a, 0x55);

QPen strokePen(const QColor& color, qreal width = 2.0)
{
    QPen pen(color);
    pen.setWidthF(width);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    return pen;
}

void drawAdd(QPainter& painter, const QColor& color)
{
    painter.setPen(strokePen(color));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QPointF(16, 16), 10.5, 10.5);
    painter.drawLine(QPointF(16, 10.5), QPointF(16, 21.5));
    painter.drawLine(QPointF(10.5, 16), QPointF(21.5, 16));
}

void drawStart(QPainter& painter, const QColor& color)
{
    QPainterPath path;
    path.moveTo(11, 7);
    path.lineTo(25, 16);
    path.lineTo(11, 25);
    path.closeSubpath();
    painter.setPen(strokePen(color, 1.4));
    painter.setBrush(color);
    painter.drawPath(path);
}

void drawPause(QPainter& painter, const QColor& color)
{
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawRoundedRect(QRectF(10, 8, 4.5, 16), 1.0, 1.0);
    painter.drawRoundedRect(QRectF(17.5, 8, 4.5, 16), 1.0, 1.0);
}

void drawStop(QPainter& painter, const QColor& color)
{
    painter.setPen(strokePen(color.darker(125), 1.2));
    painter.setBrush(color);
    painter.drawRect(QRectF(9.5, 9.5, 13, 13));
}

void drawFolder(QPainter& painter, const QColor& color)
{
    QPainterPath path;
    path.moveTo(4, 10);
    path.lineTo(4, 25);
    path.lineTo(28, 25);
    path.lineTo(28, 10);
    path.lineTo(15, 10);
    path.lineTo(12, 7);
    path.lineTo(4, 7);
    path.closeSubpath();
    painter.setPen(strokePen(color, 2.0));
    painter.setBrush(QColor(color.red(), color.green(), color.blue(), 70));
    painter.drawPath(path);
}

void drawSettings(QPainter& painter, const QColor& color)
{
    painter.setPen(strokePen(color, 1.8));
    for (int i = 0; i < 3; ++i) {
        const qreal y = 9.0 + i * 7.0;
        painter.drawLine(QPointF(6, y), QPointF(26, y));
        painter.setBrush(Qt::white);
        painter.drawEllipse(QPointF(i == 0 ? 20 : (i == 1 ? 12 : 22), y), 2.6, 2.6);
    }
}

void drawHistory(QPainter& painter, const QColor& color)
{
    painter.setPen(strokePen(color, 1.8));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QPointF(16, 16), 10.5, 10.5);
    painter.drawLine(QPointF(16, 16), QPointF(16, 9.5));
    painter.drawLine(QPointF(16, 16), QPointF(21, 18.5));
}

void drawRemove(QPainter& painter, const QColor& color)
{
    painter.setPen(strokePen(color, 1.7));
    painter.setBrush(Qt::NoBrush);
    painter.drawLine(QPointF(8, 10), QPointF(24, 10));
    painter.drawLine(QPointF(13, 10), QPointF(13, 7));
    painter.drawLine(QPointF(13, 7), QPointF(19, 7));
    painter.drawLine(QPointF(19, 7), QPointF(19, 10));
    painter.drawRoundedRect(QRectF(10, 10, 12, 15), 1.0, 1.0);
    painter.drawLine(QPointF(14, 14), QPointF(14, 21));
    painter.drawLine(QPointF(18, 14), QPointF(18, 21));
}

void drawDocument(QPainter& painter, const QColor& color)
{
    QPainterPath path;
    path.moveTo(8, 4);
    path.lineTo(19, 4);
    path.lineTo(24, 9);
    path.lineTo(24, 28);
    path.lineTo(8, 28);
    path.closeSubpath();
    painter.setPen(strokePen(color, 1.8));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(path);
    painter.drawLine(QPointF(19, 4), QPointF(19, 9));
    painter.drawLine(QPointF(19, 9), QPointF(24, 9));
    painter.drawLine(QPointF(12, 15), QPointF(20, 15));
    painter.drawLine(QPointF(12, 19), QPointF(20, 19));
    painter.drawLine(QPointF(12, 23), QPointF(17, 23));
}

void drawRefresh(QPainter& painter, const QColor& color)
{
    painter.setPen(strokePen(color, 1.8));
    painter.setBrush(Qt::NoBrush);
    painter.drawArc(QRectF(6, 6, 20, 20), 30 * 16, 285 * 16);
    QPainterPath arrow;
    arrow.moveTo(22, 4);
    arrow.lineTo(26, 9);
    arrow.lineTo(20, 10);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawPath(arrow);
}

void drawInfo(QPainter& painter, const QColor& color)
{
    painter.setPen(strokePen(color, 1.8));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QPointF(16, 16), 10.5, 10.5);
    painter.setBrush(color);
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(QPointF(16, 10.5), 1.4, 1.4);
    painter.setPen(strokePen(color, 2.0));
    painter.drawLine(QPointF(16, 14.5), QPointF(16, 22));
}

void drawLogs(QPainter& painter, const QColor& color)
{
    drawDocument(painter, color);
}

using DrawFunction = std::function<void(QPainter&, const QColor&)>;

DrawFunction drawFunction(Icon icon)
{
    switch (icon) {
    case Icon::Add:      return drawAdd;
    case Icon::Start:    return drawStart;
    case Icon::Pause:    return drawPause;
    case Icon::Stop:     return drawStop;
    case Icon::Folder:   return drawFolder;
    case Icon::Settings: return drawSettings;
    case Icon::History:  return drawHistory;
    case Icon::Remove:   return drawRemove;
    case Icon::OpenFile: return drawDocument;
    case Icon::Refresh:  return drawRefresh;
    case Icon::Info:     return drawInfo;
    case Icon::Logs:     return drawLogs;
    case Icon::App:      return drawFolder;
    }
    return drawInfo;
}

QPixmap render(Icon icon, int size, bool disabled)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.scale(size / 32.0, size / 32.0);

    QColor color = kInk;
    switch (icon) {
    case Icon::Start: color = kGreen; break;
    case Icon::Pause: color = kAmber; break;
    case Icon::Stop:  color = kRed; break;
    case Icon::Folder: color = kFolder; break;
    default: break;
    }
    if (disabled)
        color = kDisabled;

    const DrawFunction draw = drawFunction(icon);
    if (draw)
        draw(painter, color);
    painter.end();
    return pixmap;
}

} // namespace

QIcon icon(Icon iconId)
{
    QIcon result;
    for (const int size : { 16, 20, 24, 32, 48 }) {
        const QPixmap normal = render(iconId, size, false);
        result.addPixmap(normal, QIcon::Normal);
        result.addPixmap(normal, QIcon::Active);
        result.addPixmap(normal, QIcon::Selected);
        result.addPixmap(render(iconId, size, true), QIcon::Disabled);
    }
    return result;
}

QIcon appIcon()
{
    const QIcon resource(QStringLiteral(":/icons/app.png"));
    if (!resource.isNull())
        return resource;
    return icon(Icon::App);
}

} // namespace ytd::IconFactory
