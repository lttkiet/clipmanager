#pragma once

#include <QString>
#include <cstdio>

extern int g_failures;

#define CHECK(cond)                                                                      \
    do {                                                                                 \
        if (!(cond)) {                                                                   \
            ++g_failures;                                                                \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                 \
        }                                                                                \
    } while (false)

#define CHECK_EQ(actual, expected)                                                       \
    do {                                                                                 \
        const auto a_ = (actual);                                                        \
        const auto e_ = (expected);                                                      \
        if (a_ != e_) {                                                                  \
            ++g_failures;                                                                \
            std::printf("FAIL %s:%d  %s == %s  (got [", __FILE__, __LINE__, #actual,     \
                        #expected);                                                      \
            std::printf("%s", qPrintable(QString("%1").arg(QVariant::fromValue(a_).toString()))); \
            std::printf("], wanted [%s])\n",                                             \
                        qPrintable(QString("%1").arg(QVariant::fromValue(e_).toString()))); \
        }                                                                                \
    } while (false)
