/*
 * test.c — Test-runner implementation for `gray test`.
 * See test.h. The failure hook (gray_test_active / gray_test_vfail) is
 * declared in runtime.h so the panic path (runtime.c) and assert
 * (stdlib/builtins.c) can redirect into it without a link on this file
 * in non-test builds.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#include "test.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Per-run nonce the `gray test` runner passes in via the environment. Every
 * protocol line is prefixed with it so a #test that prints "GRAYTEST ..." to
 * stdout (a logger, a formatter, or a hostile test) cannot forge a result.
 * Empty when the binary is run directly, so the raw protocol is still usable.
 * Captured once in gray_test_begin() so a test mutating the environment can't
 * change it under the runner. */
static char gray_test_nonce_buffer[128];

static const char *gray_test_nonce(void) {
    return gray_test_nonce_buffer;
}

/* The text of `gray test --filter`: only the tests whose name contains it run.
 * NULL runs every test. Copied once in gray_test_begin(), like the nonce. */
static char *gray_test_filter = NULL;

/* --- Failure hook (referenced from runtime.c and builtins.c) --- */

bool gray_test_active = false;
jmp_buf gray_test_env;
static pthread_t gray_test_runner_thread;

/* The running test's first failure. Spawned threads report here too, so every
 * access holds the lock. */
static pthread_mutex_t gray_test_fail_lock = PTHREAD_MUTEX_INITIALIZER;
static bool        gray_test_failed = false;
static char       *gray_test_fail_message;
static size_t      gray_test_fail_length;
static const char *gray_test_fail_file = NULL;
static int         gray_test_fail_line = 0;

bool gray_test_on_runner_thread(void) {
    return pthread_equal(pthread_self(), gray_test_runner_thread) != 0;
}

_Noreturn void gray_test_vfail(const char *file, int line, const char *prefix, GrayString value,
                               const char *format, va_list arguments) {
    pthread_mutex_lock(&gray_test_fail_lock);
    if (!gray_test_failed) {
        gray_test_failed = true;
        va_list copy;
        va_copy(copy, arguments);
        int suffix = vsnprintf(NULL, 0, format, copy);
        va_end(copy);
        size_t start = strlen(prefix);
        size_t offset = start + value.len;
        gray_test_fail_length = offset + (suffix > 0 ? (size_t)suffix : 0);
        gray_test_fail_message = malloc(gray_test_fail_length + 1);
        if (gray_test_fail_message) {
            memcpy(gray_test_fail_message, prefix, start);
            if (value.len) memcpy(gray_test_fail_message + start, value.data, value.len);
            if (suffix > 0) vsnprintf(gray_test_fail_message + offset, suffix + 1, format, arguments);
            /* Keep the tab-delimited result on one line, even after a NUL. */
            for (size_t i = 0; i < gray_test_fail_length; i++) {
                char *cursor = &gray_test_fail_message[i];
                if (*cursor == '\t' || *cursor == '\n' || *cursor == '\r') *cursor = ' ';
            }
        }
        gray_test_fail_file = file;
        gray_test_fail_line = line;
    }
    pthread_mutex_unlock(&gray_test_fail_lock);
    /* gray_test_env belongs to the runner's stack: jumping to it from another
     * thread would put two threads on one stack. */
    if (!gray_test_on_runner_thread()) pthread_exit(NULL);
    gray_test_active = false;
    longjmp(gray_test_env, 1);
}

_Noreturn void gray_test_fail(const char *code, const char *file, int line,
                              const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    (void)code;
    gray_test_vfail(file, line, "", (GrayString){0}, format, arguments);
}

/* --- Runner --- */

static int gray_test_pass_count = 0;
static int gray_test_fail_count = 0;

void gray_test_begin(void) {
    gray_test_runner_thread = pthread_self();
    gray_test_pass_count = 0;
    gray_test_fail_count = 0;

    const char *nonce = getenv("GRAY_TEST_PROTOCOL_NONCE");
    if (nonce) {
        snprintf(gray_test_nonce_buffer, sizeof(gray_test_nonce_buffer), "%s", nonce);
    } else {
        gray_test_nonce_buffer[0] = '\0';
    }

    const char *filter = getenv("GRAY_TEST_FILTER");
    gray_test_filter = filter ? strdup(filter) : NULL;
}

void gray_test_run(const char *name, void (*fn)(void), const char *file, int line) {
    if (gray_test_filter && !strstr(name, gray_test_filter)) return;

    pthread_mutex_lock(&gray_test_fail_lock);
    gray_test_failed = false;
    gray_test_fail_file = NULL;
    gray_test_fail_line = 0;
    pthread_mutex_unlock(&gray_test_fail_lock);

    /* A panicking test longjmps straight back here, so the pending
     * gray_exit_func() decrements on the unwound C frames never run and
     * gray_call_depth is left pinned wherever the panic hit it. Snapshot it
     * now and restore below so the next test starts from a clean baseline
     * instead of tripping the recursion guard on its first call.
     * Not modified after this point, so it survives the longjmp untouched. */
    int saved_call_depth = gray_call_depth;

    if (setjmp(gray_test_env) == 0) {
        gray_test_active = true;
        fn();
        gray_test_active = false;
    }
    /* gray_test_vfail clears gray_test_active before it jumps back here. */

    pthread_mutex_lock(&gray_test_fail_lock);
    if (!gray_test_failed) {
        printf("%sGRAYTEST PASS %s\n", gray_test_nonce(), name);
        gray_test_pass_count++;
    } else {
        printf("%sGRAYTEST FAIL %s\t%s:%d\t", gray_test_nonce(), name,
               gray_test_fail_file ? gray_test_fail_file : file,
               gray_test_fail_file ? gray_test_fail_line : line);
        if (gray_test_fail_message && gray_test_fail_length)
            fwrite(gray_test_fail_message, 1, gray_test_fail_length, stdout);
        else
            fputs("test failed", stdout);
        fputc('\n', stdout);
        free(gray_test_fail_message);
        gray_test_fail_message = NULL;
        gray_test_fail_count++;
    }
    pthread_mutex_unlock(&gray_test_fail_lock);
    gray_call_depth = saved_call_depth;
    fflush(stdout);
}

int gray_test_end(void) {
    printf("%sGRAYTEST DONE %d %d\n", gray_test_nonce(),
           gray_test_pass_count, gray_test_fail_count);
    fflush(stdout);
    return gray_test_fail_count > 0 ? 1 : 0;
}
