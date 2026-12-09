#include "HotkeyParser.h"

#include <QStringList>

QString Hotkey::toString() const
{
    QStringList parts;
    if (modifiers.testFlag(Qt::ControlModifier))
        parts << QStringLiteral("Ctrl");
    if (modifiers.testFlag(Qt::AltModifier))
        parts << QStringLiteral("Alt");
    if (modifiers.testFlag(Qt::ShiftModifier))
        parts << QStringLiteral("Shift");
    if (modifiers.testFlag(Qt::MetaModifier))
        parts << QStringLiteral("Super");

    if (key >= Qt::Key_A && key <= Qt::Key_Z)
        parts << QString(QChar(u'A' + (key - Qt::Key_A)));
    else if (key >= Qt::Key_0 && key <= Qt::Key_9)
        parts << QString(QChar(u'0' + (key - Qt::Key_0)));
    else if (key == Qt::Key_Space)
        parts << QStringLiteral("Space");
    else if (key == Qt::Key_Return)
        parts << QStringLiteral("Enter");
    else if (key == Qt::Key_Tab)
        parts << QStringLiteral("Tab");
    else if (key == Qt::Key_Insert)
        parts << QStringLiteral("Insert");
    else if (key == Qt::Key_Delete)
        parts << QStringLiteral("Delete");
    else if (key == Qt::Key_Home)
        parts << QStringLiteral("Home");
    else if (key == Qt::Key_End)
        parts << QStringLiteral("End");
    else if (key >= Qt::Key_F1 && key <= Qt::Key_F35)
        parts << QStringLiteral("F%1").arg(key - Qt::Key_F1 + 1);
    else
        parts << QString::number(key);

    return parts.join(QLatin1Char('+'));
}

Hotkey HotkeyParser::defaultHotkey()
{
    Hotkey hk;
    hk.modifiers = Qt::ControlModifier | Qt::AltModifier;
    hk.key = Qt::Key_V;
    return hk;
}

bool HotkeyParser::parse(const QString &spec, Hotkey *out)
{
    if (!out)
        return false;

    Hotkey hk;
    const QStringList tokens = spec.split(QLatin1Char('+'), Qt::SkipEmptyParts);
    if (tokens.isEmpty())
        return false;

    for (int i = 0; i < tokens.size() - 1; ++i) {
        const QString tok = tokens.at(i).trimmed().toLower();
        if (tok == QLatin1String("ctrl") || tok == QLatin1String("control"))
            hk.modifiers |= Qt::ControlModifier;
        else if (tok == QLatin1String("alt"))
            hk.modifiers |= Qt::AltModifier;
        else if (tok == QLatin1String("shift"))
            hk.modifiers |= Qt::ShiftModifier;
        else if (tok == QLatin1String("super") || tok == QLatin1String("win") || tok == QLatin1String("meta"))
            hk.modifiers |= Qt::MetaModifier;
        else
            return false;
    }

    const QString last = tokens.last().trimmed();

    if (last.length() > 1 && (last.at(0) == QLatin1Char('F') || last.at(0) == QLatin1Char('f'))) {
        bool ok = false;
        const int n = last.sliced(1).toInt(&ok);
        if (ok && n >= 1 && n <= 35) {
            hk.key = Qt::Key_F1 + n - 1;
            *out = hk;
            return true;
        }
    }

    if (last.length() == 1) {
        const QChar c = last.at(0);
        if (c.toUpper() >= QLatin1Char('A') && c.toUpper() <= QLatin1Char('Z')) {
            hk.key = Qt::Key_A + (c.toUpper().unicode() - 'A');
            *out = hk;
            return true;
        }
        if (c.isDigit()) {
            hk.key = Qt::Key_0 + (c.unicode() - '0');
            *out = hk;
            return true;
        }
        switch (c.unicode()) {
        case ' ': hk.key = Qt::Key_Space; break;
        case '-': hk.key = Qt::Key_Minus; break;
        case ',': hk.key = Qt::Key_Comma; break;
        case '.': hk.key = Qt::Key_Period; break;
        case ';': hk.key = Qt::Key_Semicolon; break;
        default: return false;
        }
        *out = hk;
        return true;
    }

    const QString named = last.toLower();
    if (named == QLatin1String("space")) hk.key = Qt::Key_Space;
    else if (named == QLatin1String("enter") || named == QLatin1String("return")) hk.key = Qt::Key_Return;
    else if (named == QLatin1String("tab")) hk.key = Qt::Key_Tab;
    else if (named == QLatin1String("insert")) hk.key = Qt::Key_Insert;
    else if (named == QLatin1String("delete") || named == QLatin1String("del")) hk.key = Qt::Key_Delete;
    else if (named == QLatin1String("home")) hk.key = Qt::Key_Home;
    else if (named == QLatin1String("end")) hk.key = Qt::Key_End;
    else if (named == QLatin1String("pageup")) hk.key = Qt::Key_PageUp;
    else if (named == QLatin1String("pagedown")) hk.key = Qt::Key_PageDown;
    else if (named == QLatin1String("left")) hk.key = Qt::Key_Left;
    else if (named == QLatin1String("right")) hk.key = Qt::Key_Right;
    else if (named == QLatin1String("up")) hk.key = Qt::Key_Up;
    else if (named == QLatin1String("down")) hk.key = Qt::Key_Down;
    else {
        hk.key = 0;
        return false;
    }

    *out = hk;
    return true;
}