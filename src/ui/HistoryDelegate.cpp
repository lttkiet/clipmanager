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
#include <QHelpEvent>
#include <QToolTip>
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

QString sectionTitle(const QModelIndex &index)
{
    const Item item = index.data(HistoryModel::ItemRole).value<Item>();
    if (index.row() == 0)
        return item.pinned ? QStringLiteral("Pinned") : QStringLiteral("Recent");
    const Item previous = index.siblingAtRow(index.row() - 1).data(HistoryModel::ItemRole).value<Item>();
    return previous.pinned != item.pinned ? QStringLiteral("Recent") : QString();
}

constexpr int kSectionHeight = 28;

QRect rowRect(const QStyleOptionViewItem &option, const QModelIndex &index)
{
    return option.rect.adjusted(0, sectionTitle(index).isEmpty() ? 0 : kSectionHeight, 0, 0);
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

QString elide(const QFontMetrics &fm, const QString &text, int width)
{
    return fm.elidedText(text, Qt::ElideRight, qMax(10, width));
}

void drawPin(QPainter *p, const QRect &r, bool active, const QColor &foreground)
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    const QColor color = foreground;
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
        p->setPen(QPen(foreground, 1));
        p->setBrush(Qt::NoBrush);
        p->drawRect(r.adjusted(0, 0, -1, -1));
    }
    p->restore();
}

void drawDelete(QPainter *p, const QRect &r, const QColor &foreground)
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setPen(QPen(foreground, 1.2));
    p->setBrush(Qt::NoBrush);
    p->drawEllipse(r.adjusted(0, 0, -1, -1));
    p->setPen(QPen(foreground, 1.6, Qt::SolidLine, Qt::RoundCap));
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

QSize HistoryDelegate::sizeHint(const QStyleOptionViewItem &, const QModelIndex &index) const
{
    return QSize(0, kRowHeight + (sectionTitle(index).isEmpty() ? 0 : kSectionHeight));
}

void HistoryDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const Item item = index.data(HistoryModel::ItemRole).value<Item>();
    if (item.id <= 0)
        return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRect r = rowRect(option, index);
    const QString section = sectionTitle(index);
    if (!section.isEmpty()) {
        const QRect heading(option.rect.left(), option.rect.top(), option.rect.width(), kSectionHeight);
        painter->fillRect(heading, option.palette.window());
        painter->setPen(option.palette.color(QPalette::WindowText));
        QFont font = option.font;
        font.setBold(true);
        painter->setFont(font);
        painter->drawText(heading.adjusted(8, 0, 0, 0), Qt::AlignVCenter, section);
    }
    const bool selected = option.state & QStyle::State_Selected;
    if (selected)
        painter->fillRect(r, option.palette.highlight());
    else
        painter->fillRect(r, option.palette.base().color());

    constexpr int margin = 8;
    const QRect iconLane(r.left() + margin, r.top() + margin, kIconLane, kRowHeight - 2 * margin);
    constexpr int x2 = kIconLane + margin + 8;
    const QRect textRect(r.left() + x2, r.top() + 4, r.width() - x2 - 44, kRowHeight - 8);

    const QColor fg = selected ? option.palette.color(QPalette::HighlightedText)
                               : option.palette.color(QPalette::WindowText);
    const QColor secondaryFg = fg;
    const QColor timestampFg = fg;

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
        painter->setBrush(accentColor());
        painter->drawRoundedRect(iconLane.adjusted(2, 10, -2, -10), 4, 4);
        painter->drawRoundedRect(QRect(iconLane.left() + 2, iconLane.top() + 5, 24, 14), 3, 3);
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
        if (item.format == QLatin1String("json")) {
            badge = QStringLiteral("{}");
        } else if (item.format == QLatin1String("html")) {
            badge = QStringLiteral("<H>");
        }
        QFont badgeFont = option.font;
        badgeFont.setPixelSize(11);
        badgeFont.setBold(true);
        const QRect badgeRect = iconLane.adjusted(8, 10, -8, -10);
        painter->setFont(badgeFont);
        painter->setPen(Qt::NoPen);
        painter->setBrush(option.palette.alternateBase());
        painter->drawRoundedRect(badgeRect, 5, 5);
        painter->setPen(option.palette.color(QPalette::Text));
        painter->drawText(badgeRect, Qt::AlignCenter, badge);

    }

    QString title;
    QString subtitle;
    if (item.kind == ItemKind::Image) {
        title = item.text.isEmpty() ? QStringLiteral("Image") : item.text;
        subtitle = QStringLiteral("Image");
    } else if (item.kind == ItemKind::Files) {
        title = item.files.isEmpty() ? QStringLiteral("Files") : item.files.first();
        subtitle = QStringLiteral("Files (%1)").arg(item.files.size());
    } else if (item.format == QLatin1String("json")) {
        title = singleLine(item.text);
        subtitle = QStringLiteral("JSON");
    } else if (item.format.startsWith(QLatin1String("color:"))) {
        title = singleLine(item.text);
        subtitle = QStringLiteral("Color");
    } else if (item.format == QLatin1String("html")) {
        title = singleLine(item.text);
        subtitle = QStringLiteral("Rich text (HTML)");
    } else {
        title = firstLine(item.text);
        subtitle = QStringLiteral("Text");
    }

    const int timeWidth = option.fontMetrics.horizontalAdvance(QStringLiteral("00:00"));
    const QRect titleRect = textRect.adjusted(0, 0, -timeWidth - 6, 0);
    if (item.pinned) subtitle.prepend(QStringLiteral("Pinned · "));

    QFont titleFont = option.font;
    titleFont.setWeight(QFont::DemiBold);
    painter->setFont(titleFont);
    painter->setPen(fg);
    painter->drawText(titleRect.adjusted(0, 5, 0, -textRect.height() / 2),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      elide(painter->fontMetrics(), title, titleRect.width()));

    painter->setFont(option.font);
    painter->setPen(secondaryFg);
    painter->drawText(textRect.adjusted(0, textRect.height() / 2, 0, 0),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      elide(painter->fontMetrics(), subtitle, textRect.width() - timeWidth - 4));

    painter->setFont(option.font);
    painter->setPen(timestampFg);
    const QString timeStr = QDateTime::fromMSecsSinceEpoch(item.updatedAt, QTimeZone::systemTimeZone())
                                .toString(QStringLiteral("HH:mm"));
    painter->drawText(textRect, Qt::AlignRight | Qt::AlignBottom, timeStr);

    if (selected || (option.state & QStyle::State_MouseOver)) {
        drawPin(painter, QRect(r.right() - 30, r.top() + 5, 24, 24), item.pinned, fg);
        drawDelete(painter, QRect(r.right() - 30, r.top() + 35, 24, 24), fg);
    }

    painter->setPen(QPen(option.palette.color(QPalette::Mid), 1));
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
    const QRect r = rowRect(option, index);
    const QRect pinRect(r.right() - 30, r.top() + 5, 24, 24);
    const QRect delRect(r.right() - 30, r.top() + 35, 24, 24);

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

bool HistoryDelegate::helpEvent(QHelpEvent *event, QAbstractItemView *view,
                               const QStyleOptionViewItem &option, const QModelIndex &index)
{
    const QRect r = rowRect(option, index);
    const Item item = index.data(HistoryModel::ItemRole).value<Item>();
    QString hint;
    if (QRect(r.right() - 30, r.top() + 5, 24, 24).contains(event->pos()))
        hint = item.pinned ? QStringLiteral("Unpin (Ctrl+P)") : QStringLiteral("Pin (Ctrl+P)");
    else if (QRect(r.right() - 30, r.top() + 35, 24, 24).contains(event->pos()))
        hint = QStringLiteral("Delete item (Delete)");
    if (!hint.isEmpty()) {
        QToolTip::showText(event->globalPos(), hint);
        return true;
    }
    return QStyledItemDelegate::helpEvent(event, view, option, index);
}
