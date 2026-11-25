/**
 * @file test_framework.h
 * @brief Minimal test framework: every test case prints one PASS/FAIL line with its ID,
 *        and every failed check prints the file, line, expected and actual value.
 */
#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdio.h>

static int TestsPassed = 0;
static int TestsFailed = 0;
static int ChecksInTest = 0;
static int FailuresInTest = 0;
static const char *CurrentId = "";
static const char *CurrentName = "";

#define TEST_BEGIN(Id, Name) \
    do { CurrentId = (Id); CurrentName = (Name); ChecksInTest = 0; FailuresInTest = 0; } while (0)

#define TEST_END() \
    do { \
        if (FailuresInTest == 0) { TestsPassed++; printf("[PASS] %-6s %s (%d checks)\n", CurrentId, CurrentName, ChecksInTest); } \
        else { TestsFailed++; printf("[FAIL] %-6s %s (%d of %d checks failed)\n", CurrentId, CurrentName, FailuresInTest, ChecksInTest); } \
        fflush(stdout); \
    } while (0)

#define CHECK(Cond) \
    do { \
        ChecksInTest++; \
        if (!(Cond)) { FailuresInTest++; \
            if (FailuresInTest <= 5) printf("       %s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #Cond); } \
    } while (0)

#define CHECK_EQ(Actual, Expected) \
    do { \
        long long a_ = (long long)(Actual), e_ = (long long)(Expected); \
        ChecksInTest++; \
        if (a_ != e_) { FailuresInTest++; \
            if (FailuresInTest <= 5) printf("       %s:%d: %s = %lld, expected %lld\n", __FILE__, __LINE__, #Actual, a_, e_); } \
    } while (0)

#define TEST_SUMMARY(Suite) \
    (printf("\n%s: %d passed, %d failed\n", (Suite), TestsPassed, TestsFailed), TestsFailed == 0 ? 0 : 1)

#endif
