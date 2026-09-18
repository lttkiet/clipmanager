#include "test_util.h"

#include <format/TextFormatDetector.h>

#include <QColor>
#include <QtMath>

void testHexParsing()
{
    bool ok = false;
    // #RGB
    CHECK(TextFormatDetector::parseColor(QStringLiteral("#f00"), &ok).isValid() && ok);
    CHECK(TextFormatDetector::parseColor(QStringLiteral("#f00"), nullptr) == QColor(Qt::red));
    // #RRGGBB
    CHECK(TextFormatDetector::parseColor(QStringLiteral("#2a9d8f")) == QColor(0x2a, 0x9d, 0x8f));
    // #RRGGBBAA
    const QColor rgba = TextFormatDetector::parseColor(QStringLiteral("#2a9d8f80"));
    CHECK(rgba.isValid() && rgba.red() == 0x2a && rgba.alpha() == 0x80);
    // invalid
    CHECK(!TextFormatDetector::parseColor(QStringLiteral("#12"), nullptr).isValid());
    CHECK(!TextFormatDetector::parseColor(QStringLiteral("#zzzzzz"), nullptr).isValid());
}

void testFunctionParsing()
{
    bool ok = false;
    CHECK(TextFormatDetector::parseColor(QStringLiteral("rgb(255,0,0)"), &ok) == QColor(255, 0, 0) && ok);
    CHECK(TextFormatDetector::parseColor(QStringLiteral("rgb(100%,0%,0%)")) == QColor(255, 0, 0));
    const QColor semi = TextFormatDetector::parseColor(QStringLiteral("rgba(0, 0, 0, 0.5)"), &ok);
    CHECK(ok && qRound(semi.alphaF() * 255.0) == 128);

    const QColor green = TextFormatDetector::parseColor(QStringLiteral("hsl(120, 100%, 50%)"), &ok);
    CHECK(ok && green.isValid() && qAbs(green.greenF() - 1.0) < 0.02);

    CHECK(!TextFormatDetector::parseColor(QStringLiteral("rgb(999,0,0)"), nullptr).isValid());
    CHECK(!TextFormatDetector::parseColor(QStringLiteral("hsl(120, 50, 50%)"), nullptr).isValid());
    CHECK(!TextFormatDetector::parseColor(QStringLiteral("rgb(a,b,c)"), nullptr).isValid());
}

void testNamedColors()
{
    bool ok = false;
    CHECK(TextFormatDetector::parseColor(QStringLiteral("red"), &ok) == QColor(Qt::red) && ok);
    CHECK(TextFormatDetector::parseColor(QStringLiteral("cornflowerblue")) == QColor(QStringLiteral("cornflowerblue")));
    CHECK(!TextFormatDetector::parseColor(QStringLiteral("nonsensecolor"), nullptr).isValid());
}

void testDetectColor()
{
    DetectedFormat d = TextFormatDetector::detect(QStringLiteral("  #2a9d8f  "));
    CHECK(d.type == DetectedFormat::Color);
    CHECK(d.colorValid);
    CHECK(d.color == QColor(0x2a, 0x9d, 0x8f));
    CHECK(d.formatTag == QLatin1String("color:#2a9d8f"));

    d = TextFormatDetector::detect(QStringLiteral("red"));
    CHECK(d.type == DetectedFormat::Color);
    CHECK(d.formatTag == QLatin1String("color:#ff0000"));

    d = TextFormatDetector::detect(QStringLiteral("not a color is this"));
    CHECK(d.type == DetectedFormat::PlainText);
}

void testDetectJson()
{
    DetectedFormat d = TextFormatDetector::detect(QStringLiteral("{\"a\":1,\"b\":[1,2]}"));
    CHECK(d.type == DetectedFormat::Json);
    CHECK(d.jsonValid);
    CHECK(d.formatTag == QLatin1String("json"));
    CHECK(d.preview.contains(QLatin1Char('\n'))); // pretty printed

    bool ok = false;
    QString pretty = TextFormatDetector::prettyPrintJson(QStringLiteral("[1, 2]"), &ok);
    CHECK(ok && pretty == QStringLiteral("[\n    1,\n    2\n]\n"));

    // invalid JSON
    d = TextFormatDetector::detect(QStringLiteral("{not json"));
    CHECK(d.type == DetectedFormat::PlainText);
    CHECK(!d.jsonValid);

    // scalar JSON stays plain text
    d = TextFormatDetector::detect(QStringLiteral("42"));
    CHECK(d.type == DetectedFormat::PlainText);

    // pretty vs minified detect to the same canonical preview
    const QString a = TextFormatDetector::detect(QStringLiteral("{\"x\":1}")).preview;
    const QString b = TextFormatDetector::detect(QStringLiteral("{\n \"x\": 1\n}")).preview;
    CHECK(a == b);
}

void testHtmlExtraction()
{
    const QString plain = TextFormatDetector::extractPlainFromHtml(
        QStringLiteral("<b>Hello</b> <i>World</i><p style='color:red'>Second line</p>"));
    CHECK(plain == QStringLiteral("Hello World\nSecond line"));

    CHECK(TextFormatDetector::extractPlainFromHtml(QString()) == QString());
}

int runFormatTests()
{
    std::printf("== format detection ==\n");
    testHexParsing();
    testFunctionParsing();
    testNamedColors();
    testDetectColor();
    testDetectJson();
    testHtmlExtraction();
    return g_failures;
}