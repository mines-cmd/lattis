#include "redact.h"

#include <QTest>

class RedactTest : public QObject
{
    Q_OBJECT
private slots:
    void text_data();
    void text();
    void mask_data();
    void mask();
};

void RedactTest::text_data()
{
    QTest::addColumn<QString>("in");
    QTest::addColumn<QString>("out");
    const auto row = [](const char *name, const char *in, const char *out) {
        QTest::newRow(name) << QString::fromUtf8(in) << QString::fromUtf8(out);
    };
    row("a URL's query", "Error transferring https://api.example/a/b?key=abc&x=1 - server replied: Forbidden",
        "Error transferring https://api.example/a/b?… - server replied: Forbidden");
    row("a path's query", "Max retries exceeded with url: /v1/file?f_token=abc (Caused by)",
        "Max retries exceeded with url: /v1/file?… (Caused by)");
    row("user and password", "https://me:pw@example.com/x", "https://example.com/x");
    row("a heroic URL", "heroic 'heroic://launch?appName=Foo&runner=legendary'", "heroic 'heroic://launch?…'");
    row("a variable", "API_KEY=abc123 GITHUB_TOKEN='a b' game", "API_KEY=… GITHUB_TOKEN=… game");
    row("Epic's password", "game.exe -AUTH_PASSWORD=abc -AUTH_TYPE=exchangecode",
        "game.exe -AUTH_PASSWORD=… -AUTH_TYPE=exchangecode");
    row("an option's value", "server +password hunter2 --token abc -windowed", "server +password … --token … -windowed");
    row("a JSON field", "{\"access_token\": \"abc\", \"expires_in\": 3600}", "{\"access_token\": …, \"expires_in\": 3600}");
    row("nothing secret", "launching tokyo with /usr/bin/foo --width=1920 /games/What?/rom.iso",
        "launching tokyo with /usr/bin/foo --width=1920 /games/What?/rom.iso");
}

void RedactTest::text()
{
    QFETCH(QString, in);
    QFETCH(QString, out);
    QCOMPARE(Redact::text(in), out);
}

void RedactTest::mask_data()
{
    QTest::addColumn<QString>("in");
    QTest::addColumn<QString>("out");
    const auto row = [](const char *name, const char *in, const char *out) {
        QTest::newRow(name) << QString::fromUtf8(in) << QString::fromUtf8(out);
    };
    row("Epic's password", "game.exe -AUTH_PASSWORD=abc -AUTH_TYPE=exchangecode",
        "game.exe -AUTH_PASSWORD=*** -AUTH_TYPE=exchangecode");
    row("a URL's query", "GET https://api.example/a?key=ab done", "GET https://api.example/a?****** done");
    row("user and password", "https://me:pw@example.com/x", "https://******example.com/x");
    row("a quoted value and a field", "TOKEN='a b' {\"secret\": \"x\"}", "TOKEN=***** {\"secret\": ***}");
    row("an option's value", "--token abc -windowed", "--token *** -windowed");
    row("nothing secret", "launching tokyo --width=1920", "launching tokyo --width=1920");
}

void RedactTest::mask()
{
    QFETCH(QString, in);
    QFETCH(QString, out);
    Redact::mask(in);
    QCOMPARE(in, out);
    Redact::mask(in);
    QCOMPARE(in, out);
}

QTEST_APPLESS_MAIN(RedactTest)
#include "redact_test.moc"
