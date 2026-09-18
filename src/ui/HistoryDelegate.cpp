#include "HistoryDelegate.h"
#include "HistoryModel.h"
#include "../format/TextFormatDetector.h"

#include <QAbstractItemModel>
#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <QRegularExpression>
#include <QStyle>
#include <QTimeZone>

namespace {

QColor accentColor()
{
    return QColor(42, 157, 143);
}

QColor timeColor()
{
    return QColor(160, 160, 160);
}

QString singleLine(const QString &text)
{
    QString t = text;
    t.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    return t.trimmed();
}

QString firstLine(const QString &text)
{
    const QString t = text.trimmed();
    const int nl = t.indexOf(QLatin1Char('\n'));
    return nl < 0 ? t : t.left(nl);
}

QString secondLine(const QString &text)
{
    const QString t = text.trimmed();
    const int nl = t.indexOf(QLatin1Char('\n'));
    if (nl < 0)
        return QString();
    const QString rest = t.mid(nl + 1).trimmed();
    if (rest.isEmpty())
        return QString();
    const int nl2 = rest.indexOf(QLatin1Char('\n'));
    return nl2 < 0 ? rest : rest.left(nl2);
}

QString elide(const QFontMetrics &fm, const QString &text, int width)
{
    return fm.elidedText(text, Qt::ElideRight, qMax(10, width));
}

void drawPin(QPainter *p, const QRect &r, bool active)
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    const QColor color = active ? accentColor() : QColor(170, 170, 170);
    const QPoint head(r.center() + QPoint(0, -3));
    p->setPen(Qt::NoPen);
    p->setBrush(color);
    p->drawEllipse(head, 3, 3);

    QPainterPath body;
    body.moveTo(r.center() + QPoint(-3, -3));
    body.lineTo(r.center() + QPoint(3, -3));
    body.lineTo(r.center() + QPoint(0, 5));
    body.closeSubpath();
    p->setBrush(color);
    p->drawPath(body);

    if (!active) {
        p->setPen(QPen(QColor(210, 210, 210), 1));
        p->setBrush(Qt::NoBrush);
        p->drawRect(r.adjusted(0, 0, -1, -1));
    }
    p->restore();
}

void drawDelete(QPainter *p, const QRect &r)
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setPen(QPen(QColor(190, 190, 190), 1.2));
    p->setBrush(Qt::NoBrush);
    p->drawEllipse(r.adjusted(0, 0, -1, -1));
    p->setPen(QPen(QColor(150, 150, 150), 1.6, Qt::SolidLine, Qt::RoundCap));
    p->drawLine(r.topLeft() + QPoint(6, 6), r.bottomRight() + QPoint(-6, -6));
    p->drawLine(r.topRight() + QPoint(-6, 6), r.bottomLeft() + QPoint(6, -6));
    p->restore();
}

} // namespace

HistoryDelegate::HistoryDelegate(const QString &imagesDir, QObject *parent)
    : QStyledItemDelegate(parent)
    , m_imagesDir(imagesDir)
{
}

QSize HistoryDelegate::sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const
{
    return QSize(0, kRowHeight);
}

void HistoryDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const Item item = index.data(HistoryModel::ItemRole).value<Item>();
    if (item.id <= 0)
        return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRect r = option.rect;
    if (option.state & QStyle::State_Selected)
        painter->fillRect(r, option.palette.highlight().color().lighter(115));
    else
        painter->fillRect(r, option.palette.base().color());

    constexpr int margin = 8;
    const QRect iconLane(r.left() + margin, r.top() + margin, kIconLane, kRowHeight - 2 * margin);
    constexpr int x2 = kIconLane + margin + 8;
    const QRect textRect(r.left() + x2, r.top() + 4, r.width() - x2 - 44, kRowHeight - 8);

    const QColor fg = option.palette.color(QPalette::WindowText);

    if (item.kind == ItemKind::Image) {
        const QString thumb = QDir(m_imagesDir).filePath(item.thumbnailPath);
        QPixmap pm;
        if (!QPixmapCache::find(thumb, &pm) && QFile::exists(thumb)) {
            if (pm.load(thumb))
                QPixmapCache::insert(thumb, pm);
        }
        if (!pm.isNull()) {
            const QPixmap scaled = pm.scaled(iconLane.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
            painter->drawPixmap(iconLane.center().x() - scaled.width() / 2,
                                iconLane.center().y() - scaled.height() / 2, scaled);
        } else {
            painter->fillRect(iconLane, QColor(232, 232, 232));
            painter->setPen(QPen(QColor(180, 180, 180), 1));
            painter->drawRect(iconLane.adjusted(0, 0, -1, -1));
        }
    } else if (item.kind == ItemKind::Files) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(accentColor().lighter(150));
        QPainterPath folder;
        folder.moveTo(iconLane.left(), iconLane.top() + 8);
        folder.lineTo(iconLane.left(), iconLane.bottom() - 8);
        folder.lineTo(iconLane.right(), iconLane.bottom() - 8);
        folder.lineTo(iconLane.right(), iconLane.top());
        folder.closeSubpath();
        painter->drawPath(folder);
    } else if (item.format.startsWith(QLatin1String("color:"))) {
        bool ok = false;
        QColor color = TextFormatDetector::parseColor(item.text, &ok);
        if (!ok) {
            color = QColor(item.format.mid(6));
            ok = color.isValid();
        }
        painter->setPen(QPen(QColor(200, 200, 200), 1));
        painter->setBrush(ok ? color : QColor(240, 240, 240));
        painter->drawRoundedRect(iconLane.adjusted(0, 0, -1, -1), 4, 4);
    } else {
        QString badge = QStringLiteral("T");
        QColor badgeBg(205, 205, 205);
        if (item.format == QLatin1String("json")) {
            badge = QStringLiteral("{}");
            badgeBg = QColor(247, 201, 93);
        } else if (item.format == QLatin1String("html")) {
            badge = QStringLiteral("<H>");
            badgeBg = QColor(147, 183, 226);
        }
        QFont badgeFont = option.font;
        badgeFont.setPixelSize(11);
        badgeFont.setBold(true);
        const QFontMetrics bfm(badgeFont);
        const QRect badgeRect = bfm.boundingRect(badge).adjusted(-5, -2, 5, 3);

        painter->setFont(badgeFont);
        painter->setPen(QPen(QColor(60, 60, 60), 1));
        painter->setBrush(badgeBg);
        painter->drawRoundedRect(badgeRect.translated(iconLane.left() + 4,
                                                      iconLane.top() + iconLane.height() - badgeRect.height() - 2),
                                 3, 3);
        painter->drawText(badgeRect.translated(iconLane.left() + 4,
                                               iconLane.top() + iconLane.height() - badgeRect.height() - 2),
                          Qt::AlignCenter, badge);
    }

    QString title;
    QString subtitle;
    if (item.kind == ItemKind::Image) {
        title = item.text.isEmpty() ? QStringLiteral("Image") : item.text;
    } else if (item.kind == ItemKind::Files) {
        title = QStringLiteral("Files (%1)").arg(item.files.size());
        subtitle = item.files.isEmpty() ? QString() : item.files.first();
    } else if (item.format == QLatin1String("json")) {
        title = QStringLiteral("JSON");
        subtitle = singleLine(item.text);
    } else if (item.format.startsWith(QLatin1String("color:"))) {
        bool okColor = false;
        const QColor color = TextFormatDetector::parseColor(item.text, &okColor);
        const QString hex = okColor
            ? color.name(color.alpha() < 255 ? QColor::HexArgb : QColor::HexRgb)
            : item.format.mid(6);
        title = QStringLiteral("Color  ") + hex;
        QString alpha;
        if (okColor && color.alpha() < 255)
            alpha = QStringLiteral(", a=%1").arg(color.alphaF());
        subtitle = QStringLiteral("rgb(%1, %2, %3)%4").arg(color.red()).arg(color.green()).arg(color.blue()).arg(alpha);
    } else if (item.format == QLatin1String("html")) {
        title = QStringLiteral("Rich text (HTML)");
        subtitle = singleLine(item.text);
    } else {
        title = firstLine(item.text);
        subtitle = singleLine(secondLine(item.text));
    }

    const int timeWidth = option.fontMetrics.horizontalAdvance(QStringLiteral("00:00"));
    const QRect titleRect = textRect.adjusted(0, 0, -timeWidth - 6, 0);

    QFont titleFont = option.font;
    titleFont.setWeight(QFont::DemiBold);
    painter->setFont(titleFont);
    painter->setPen(fg);
    painter->drawText(titleRect.adjusted(0, 5, 0, -textRect.height() / 2),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      elide(painter->fontMetrics(), title, titleRect.width()));

    painter->setFont(option.font);
    painter->setPen(QColor(140, 140, 140));
    painter->drawText(textRect.adjusted(0, textRect.height() / 2, 0, 0),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      elide(painter->fontMetrics(), subtitle, textRect.width() - timeWidth - 4));

    painter->setFont(option.font);
    painter->setPen(timeColor());
    const QString timeStr = QDateTime::fromMSecsSinceEpoch(item.updatedAt, QTimeZone::systemTimeZone())
                                .toString(QStringLiteral("HH:mm"));
    painter->drawText(textRect, Qt::AlignRight | Qt::AlignBottom, timeStr);

    drawPin(painter, QRect(r.right() - 26, r.top() + 5, 18, 18), item.pinned);
    drawDelete(painter, QRect(r.right() - 26, r.top() + 30, 18, 18));

    painter->setPen(QPen(QColor(235, 235, 235), 1));
    painter->drawLine(r.left() + 4, r.bottom() - 1, r.right() - 4, r.bottom() - 1);

    painter->restore();
}

bool HistoryDelegate::editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                                  const QModelIndex &index)
{
    Q_UNUSED(model);
    if (event->type() != QEvent::MouseButtonRelease)
        return false;
    auto *me = static_cast<QMouseEvent *>(event);
    if (me->button() != Qt::LeftButton)
        return false;

    const Item item = index.data(HistoryModel::ItemRole).value<Item>();
    const QRect r = option.rect;
    const QRect pinRect(r.right() - 26, r.top() + 5, 18, 18);
    const QRect delRect(r.right() - 26, r.top() + 30, 18, 18);

    if (pinRect.contains(me->pos())) {
        emit pinToggled(item.id);
        return true;
    }
    if (delRect.contains(me->pos())) {
        emit deleteRequested(item.id);
        return true;
    }
    return false;
}