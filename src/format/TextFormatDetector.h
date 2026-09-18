#pragma once

#include <QColor>
#include <QString>

struct DetectedFormat
{
    enum Type { PlainText, Json, Color, Html };
    Type type = PlainText;
    QString formatTag;
    QString plainText;
    QString preview;
    QColor color;
    bool jsonValid = false;
    bool colorValid = false;
};

class TextFormatDetector
{
public:
    static DetectedFormat detect(const QString &text);

    static QString extractPlainFromHtml(const QString &html);
    static QString prettyPrintJson(const QString &json, bool *ok = nullptr);
    static QColor parseColor(const QString &s, bool *ok = nullptr);
};