// SPDX-License-Identifier: GPL-3.0-only
#include "eval.h"

int cpu_errors(const int *data, int rows) {
    int errors = 0;
    for (int i = 0; i < rows; i++)
        errors += mismatch(data + i * WIDTH);
    return errors;
}
