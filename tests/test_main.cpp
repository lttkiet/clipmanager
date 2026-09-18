#include "test_util.h"

#include <QGuiApplication>
#include <cstdio>

int g_failures = 0;

int runFormatTests();
int runDatabaseTests();
int runMonitorTests();

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    runFormatTests();
    runDatabaseTests();
    runMonitorTests();

    if (g_failures == 0) {
        std::printf("ALL TESTS PASSED\n");
        return 0;
    }
    std::printf("\n%d CHECK(S) FAILED\n", g_failures);
    return 1;
}