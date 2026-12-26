// SPDX-License-Identifier: GPL-3.0-only
#define TEST_TRACE_SCOPE
#include "trace_scope.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

struct trace_hooks trace_hooks;
static bool enabled;
static int begins, ends;
static bool recording(void) { return enabled; }
static void begin(const char *label) {
    assert(!strcmp(label, "GlassyAss/test"));
    begins++;
}
static void end(void) { ends++; }

static int early(bool stop) {
    TRACE_SCOPE("test");
    if (stop) { enabled = false; return 0; }
    return 1;
}

int main(void) {
    assert(early(false) == 1);
    trace_hooks = (struct trace_hooks){recording, begin, end};
    assert(early(false) == 1 && !begins && !ends);
    enabled = true;
    assert(!early(true) && begins == 1 && ends == 1);
    enabled = true;
    {
        TRACE_SCOPE("test");
        assert(early(false) == 1 && begins == 3 && ends == 2);
    }
    assert(ends == 3);
    puts("Trace scopes balance nested calls, early returns and disabled recording");
}
