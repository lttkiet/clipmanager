#include "TextFormatDetector.h"

#include <QColor>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QRegularExpressionMatch>
#include <QStringList>
#include <QTextDocument>

namespace {

bool isRgbComponentText(const QString &tok)
{
    if (tok.isEmpty())
        return false;
    if (tok.endsWith(QLatin1Char('%'))) {
        const double v = tok.chopped(1).toDouble();
        return v >= 0.0 && v <= 100.0;
    }
    bool ok = false;
    const double v = tok.toDouble(&ok);
    return ok && v >= 0.0 && v <= 255.0;
}

bool isAlphaText(const QString &tok)
{
    if (tok.isEmpty())
        return true;
    if (tok.endsWith(QLatin1Char('%'))) {
        const double v = tok.chopped(1).toDouble();
        return v >= 0.0 && v <= 100.0;
    }
    bool ok = false;
    const double v = tok.toDouble(&ok);
    return ok && v >= 0.0 && v <= 1.0;
}

double rgbComponentValue(const QString &tok)
{
    const QString t = tok.trimmed();
    if (t.endsWith(QLatin1Char('%')))
        return t.chopped(1).toDouble() / 100.0;
    return t.toDouble() / 255.0;
}

double alphaValue(const QString &tok)
{
    const QString t = tok.trimmed();
    if (t.endsWith(QLatin1Char('%')))
        return t.chopped(1).toDouble() / 100.0;
    return t.toDouble();
}

QStringList splitFnArgs(const QString &inner)
{
    QStringList parts;
    QStringList toks;
    int depth = 0;
    bool inStr = false;
    for (const QChar ch : inner) {
        if (ch == QLatin1Char('\'') || ch == QLatin1Char('"'))
            inStr = !inStr;
        if (!inStr) {
            if (ch == QLatin1Char('('))
                ++depth;
            else if (ch == QLatin1Char(')'))
                --depth;
        }
        if (!inStr && depth == 0 && (ch == QLatin1Char(',') || ch == QLatin1Char(' '))) {
            toks.append(parts.join(QString()));
            parts.clear();
        } else {
            parts.append(QString(ch));
        }
    }
    toks.append(parts.join(QString()));
    QStringList out;
    for (QString t : toks) {
        t = t.trimmed();
        if (!t.isEmpty())
            out.append(t);
    }
    return out;
}

} // namespace

QColor TextFormatDetector::parseColor(const QString &s, bool *okOut)
{
    const QString trimmed = s.trimmed();
    if (okOut)
        *okOut = false;

    if (trimmed.isEmpty())
        return QColor();

    if (trimmed.startsWith(QLatin1Char('#'))) {
        const QRegularExpression hexRe(
            QStringLiteral(R"(^#([0-9a-fA-F]{3}|[0-9a-fA-F]{4}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$)"));
        const QRegularExpressionMatch m = hexRe.match(trimmed);
        if (!m.hasMatch())
            return QColor();
        const QString digits = m.captured(1);
        QColor result;
        if (digits.size() == 3 || digits.size() == 4) {
            QString expanded;
            for (const QChar c : digits)
                expanded.append(c).append(c);
            const quint32 v = expanded.toUInt(nullptr, 16);
            if (digits.size() == 3) {
                result = QColor::fromRgba(v | 0xFF000000u);
            } else {
                const quint8 a = quint8(v & 0xFF);
                result = QColor::fromRgba((v >> 8) | (a << 24));
            }
        } else {
            const quint32 v = digits.toUInt(nullptr, 16);
            if (digits.size() == 6) {
                result = QColor::fromRgba(v | 0xFF000000u);
            } else {
                const quint8 a = quint8(v & 0xFF);
                result = QColor::fromRgba((v >> 8) | (a << 24));
            }
        }
        if (okOut)
            *okOut = true;
        return result;
    }

    const QRegularExpression fnRe(
        QStringLiteral(R"(^(rgba|rgb|hsla|hsl)\((.*)\)$)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = fnRe.match(trimmed);
    if (m.hasMatch()) {
        const QString fn = m.captured(1).toLower();
        const QStringList args = splitFnArgs(m.captured(2));
        const bool hasAlpha = fn.endsWith(QLatin1Char('a'));
        const int minArgs = hasAlpha ? 4 : 3;
        if (args.size() < minArgs || args.size() > (hasAlpha ? 4 : 3))
            return QColor();

        if (fn.startsWith(QLatin1String("hsl"))) {
            bool hOk = false;
            const double h = args[0].trimmed().toDouble(&hOk);
            if (!hOk)
                return QColor();
            double s = -1, l = -1, a = 1.0;
            for (int i = 1; i <= 2; ++i) {
                const QString t = args[i].trimmed();
                if (!t.endsWith(QLatin1Char('%')))
                    return QColor();
                bool ok = false;
                const double v = t.chopped(1).toDouble(&ok);
                if (!ok || v < 0 || v > 100)
                    return QColor();
                if (i == 1)
                    s = v;
                else
                    l = v;
            }
            if (hasAlpha) {
                const QString t = args[3].trimmed();
                if (!isAlphaText(t))
                    return QColor();
                a = alphaValue(t);
            }
            if (okOut)
                *okOut = true;
            return QColor::fromHslF(h / 360.0, s / 100.0, l / 100.0, a);
        }

        for (int i = 0; i < 3; ++i) {
            if (!isRgbComponentText(args[i]))
                return QColor();
        }
        if (hasAlpha && !isAlphaText(args[3]))
            return QColor();

        const double r = rgbComponentValue(args[0]);
        const double g = rgbComponentValue(args[1]);
        const double b = rgbComponentValue(args[2]);
        const double a = hasAlpha ? alphaValue(args[3]) : 1.0;
        if (okOut)
            *okOut = true;
        return QColor::fromRgbF(r, g, b, a);
    }

    const QColor named(trimmed);
    if (named.isValid()) {
        if (okOut)
            *okOut = true;
        return named;
    }

    return QColor();
}

DetectedFormat TextFormatDetector::detect(const QString &text)
{
    DetectedFormat out;
    const QString trimmed = text.trimmed();
    out.plainText = text;

    if (trimmed.isEmpty())
        return out;

    if (trimmed.startsWith(QLatin1Char('#')) ||
        trimmed.startsWith(QLatin1String("rgb"), Qt::CaseInsensitive) ||
        trimmed.startsWith(QLatin1String("hsl"), Qt::CaseInsensitive) ||
        QColor::isValidColorName(trimmed)) {
        bool ok = false;
        const QColor c = parseColor(trimmed, &ok);
        if (ok && c.isValid()) {
            out.type = DetectedFormat::Color;
            out.colorValid = true;
            out.color = c;
            out.formatTag = QStringLiteral("color:%1").arg(
                c.alpha() < 255 ? c.name(QColor::HexArgb) : c.name(QColor::HexRgb));
            out.plainText = trimmed;
            out.preview = QStringLiteral("%1  (%2, %3, %4%5)")
                              .arg(c.name(c.alpha() < 255 ? QColor::HexArgb : QColor::HexRgb))
                              .arg(c.red())
                              .arg(c.green())
                              .arg(c.blue())
                              .arg(c.alpha() < 255 ? QStringLiteral(", a=%1").arg(c.alphaF()) : QString());
            return out;
        }
    }

    if (trimmed.startsWith(QLatin1Char('{')) || trimmed.startsWith(QLatin1Char('['))) {
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(trimmed.toUtf8(), &err);
        if (!doc.isNull() && err.error == QJsonParseError::NoError
            && (doc.isObject() || doc.isArray())) {
            out.type = DetectedFormat::Json;
            out.jsonValid = true;
            out.formatTag = QStringLiteral("json");
            out.preview = doc.toJson(QJsonDocument::Indented);
            return out;
        }
    }

    out.type = DetectedFormat::PlainText;
    out.formatTag = QStringLiteral("text");
    return out;
}

QString TextFormatDetector::extractPlainFromHtml(const QString &html)
{
    if (html.isEmpty())
        return QString();
    QTextDocument doc;
    doc.setHtml(html);
    QString text = doc.toPlainText();
    text.replace(QRegularExpression(QStringLiteral("[ \\t\\r\\f]+")), QStringLiteral(" "));
    text.replace(QRegularExpression(QStringLiteral("\n{3,}")), QStringLiteral("\n\n"));
    return text.trimmed();
}

QString TextFormatDetector::prettyPrintJson(const QString &json, bool *ok)
{
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || doc.isNull()) {
        if (ok)
            *ok = false;
        return json;
    }
    if (ok)
        *ok = true;
    return doc.toJson(QJsonDocument::Indented);
}