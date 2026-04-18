#ifndef TEST_HARNESS_H
#define TEST_HARNESS_H

/* Minimal host-side test harness. No dependencies beyond libc.
 *
 * Usage:
 *   TEST(name_of_test) { TEST_ASSERT(condition); }
 *   int main(void) { TEST_RUN_ALL(); return test_summary(); }
 *
 * A "test" is just a function registered via the TEST macro. Assertions
 * increment a failure counter instead of aborting, so one bad test
 * doesn't mask subsequent ones.
 */

#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include <string.h>

typedef struct test_case {
    const char *name;
    void (*fn)(void);
    struct test_case *next;
} test_case_t;

extern test_case_t *test_head;
extern int          test_failures;
extern int          test_current_failures;

void test_register(test_case_t *tc);
int  test_summary(void);

#define TEST_REGISTER(test_name)                                              \
    static test_case_t _tc_##test_name = { #test_name, test_name, NULL };     \
    __attribute__((constructor))                                              \
    static void _register_##test_name(void) { test_register(&_tc_##test_name); }

#define TEST(test_name)                                                       \
    static void test_name(void);                                              \
    TEST_REGISTER(test_name)                                                  \
    static void test_name(void)

#define TEST_ASSERT(cond)                                                     \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "    FAIL %s:%d: %s\n",                           \
                    __FILE__, __LINE__, #cond);                               \
            test_current_failures++;                                          \
        }                                                                     \
    } while (0)

#define TEST_ASSERT_EQ_INT(a, b)                                              \
    do {                                                                      \
        long long _a = (long long)(a), _b = (long long)(b);                   \
        if (_a != _b) {                                                       \
            fprintf(stderr, "    FAIL %s:%d: %s == %s  (got %lld, want %lld)\n", \
                    __FILE__, __LINE__, #a, #b, _a, _b);                      \
            test_current_failures++;                                          \
        }                                                                     \
    } while (0)

#define TEST_ASSERT_EQ_UINT(a, b)                                             \
    do {                                                                      \
        unsigned long long _a = (unsigned long long)(a),                      \
                           _b = (unsigned long long)(b);                      \
        if (_a != _b) {                                                       \
            fprintf(stderr, "    FAIL %s:%d: %s == %s  (got %llu, want %llu)\n", \
                    __FILE__, __LINE__, #a, #b, _a, _b);                      \
            test_current_failures++;                                          \
        }                                                                     \
    } while (0)

#define TEST_ASSERT_EQ_FLOAT(a, b, eps)                                       \
    do {                                                                      \
        double _a = (double)(a), _b = (double)(b), _e = (double)(eps);        \
        if (fabs(_a - _b) > _e) {                                             \
            fprintf(stderr, "    FAIL %s:%d: %s == %s  (got %f, want %f, eps %f)\n", \
                    __FILE__, __LINE__, #a, #b, _a, _b, _e);                  \
            test_current_failures++;                                          \
        }                                                                     \
    } while (0)

#define TEST_ASSERT_STR_EQ(a, b)                                              \
    do {                                                                      \
        const char *_a = (a), *_b = (b);                                      \
        if (strcmp(_a, _b) != 0) {                                            \
            fprintf(stderr, "    FAIL %s:%d: \"%s\" == \"%s\"\n",             \
                    __FILE__, __LINE__, _a, _b);                              \
            test_current_failures++;                                          \
        }                                                                     \
    } while (0)

#define TEST_RUN_ALL()                                                        \
    do {                                                                      \
        int total = 0;                                                        \
        for (test_case_t *_tc = test_head; _tc; _tc = _tc->next) total++;     \
        fprintf(stdout, "running %d tests\n", total);                         \
        for (test_case_t *_tc = test_head; _tc; _tc = _tc->next) {            \
            test_current_failures = 0;                                        \
            _tc->fn();                                                        \
            fprintf(stdout, "  %s  %s\n",                                     \
                    test_current_failures == 0 ? "ok  " : "FAIL",             \
                    _tc->name);                                               \
            if (test_current_failures) test_failures++;                       \
        }                                                                     \
    } while (0)

#endif
