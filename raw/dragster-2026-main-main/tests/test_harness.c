#include "test_harness.h"

test_case_t *test_head = NULL;
int          test_failures = 0;
int          test_current_failures = 0;

void test_register(test_case_t *tc) {
    /* Append so tests execute in registration (source) order. */
    if (!test_head) {
        test_head = tc;
        return;
    }
    test_case_t *t = test_head;
    while (t->next) t = t->next;
    t->next = tc;
}

int test_summary(void) {
    if (test_failures == 0) {
        fprintf(stdout, "\nall tests passed\n");
        return 0;
    }
    fprintf(stdout, "\n%d test(s) failed\n", test_failures);
    return 1;
}
