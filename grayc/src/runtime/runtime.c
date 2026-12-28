/*
 * runtime.c — Core runtime implementation for the Grayscale compiler.
 * Provides arena-based memory allocation, string construction, panic
 * handling, and scope lifecycle management used by all generated C code.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

/* The stack-bounds calls are extensions that _POSIX_C_SOURCE hides. */
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#elif defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif

#include "runtime.h"
#include "map.h"
#include "platform_rt.h"
#include "atomic.h"
#include "util/colors.h"
#include <stdarg.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>
#include <pthread.h>
#if GRAY_RUNTIME_WINDOWS
#include "win32.h"
#endif

static inline int panic_use_color(void) {
    return gray_runtime_isatty(gray_runtime_stderr_fileno()) && !getenv("NO_COLOR");
}

#if defined(__TINYC__)
/* One GrayThreadState per thread (see runtime.h), created on first use and
 * released when the thread exits. */
static pthread_key_t gray_thread_state_key;
static pthread_once_t gray_thread_state_once = PTHREAD_ONCE_INIT;
/* Set by gray_runtime_init before any thread is spawned, so a thread that
 * reads it set also sees the key; pthread_once on every access is what made
 * this accessor expensive. */
static int gray_thread_state_key_ready = 0;

static void gray_thread_state_make_key(void) {
    pthread_key_create(&gray_thread_state_key, free);
}

GrayThreadState *gray_thread_state(void) {
    if (!gray_thread_state_key_ready) pthread_once(&gray_thread_state_once, gray_thread_state_make_key);
    GrayThreadState *state = (GrayThreadState *)pthread_getspecific(gray_thread_state_key);
    if (!state) {
        state = (GrayThreadState *)calloc(1, sizeof(GrayThreadState));
        if (!state) abort();
        state->stack_floor = UINTPTR_MAX;
        pthread_setspecific(gray_thread_state_key, state);
    }
    return state;
}
#else
/* --- Per-thread default arena --- */

_Thread_local GrayArena *gray_default_arena = NULL;

/* --- Persistent heap arena (used by new()) --- */

_Thread_local GrayArena *gray_heap_arena = NULL;

_Thread_local size_t gray_total_alloc_count = 0;

/* --- Stdlib call site, for locating panics raised from stdlib C code --- */

_Thread_local const char *gray_panic_call_file = NULL;
_Thread_local int gray_panic_call_line = 0;
#endif

/* --- Arena Allocator --- */

#define ALIGN_UP(x, a) (((x) + (a) - 1) & ~((a) - 1))

static GrayArenaBlock *gray_arena_block_create(size_t size) {
    GrayArenaBlock *block = (GrayArenaBlock *)malloc(sizeof(GrayArenaBlock) + size);
    if (!block) {
        fprintf(stderr, "Grayscale runtime: out of memory\n");
        exit(1);
    }
    block->next = NULL;
    block->size = size;
    block->used = 0;
    return block;
}

GrayArena *gray_arena_create(size_t initial_size) {
    GrayArena *arena = (GrayArena *)malloc(sizeof(GrayArena));
    if (!arena) {
        fprintf(stderr, "Grayscale runtime: out of memory\n");
        exit(1);
    }
    arena->default_block_size = initial_size;
    arena->first = gray_arena_block_create(initial_size);
    arena->current = arena->first;
    arena->maximum_bytes = 0;
    arena->total_allocated = initial_size;
    arena->peak_bytes = initial_size;
    arena->alloc_count = 0;
    arena->is_destroyed = false;
    arena->reset_count = 0;
    arena->counts_toward_total = true;
    return arena;
}

/* The --arena-limit cap, remembered so the arenas that function bodies,
 * blocks, loop iterations, threads and server connections create are held to
 * it like the root arenas. */
static size_t gray_arena_cap = 0;

/* --- Recoverable threads ---
 * A thread that serves one unit of work, such as a server connection, marks
 * itself recoverable. A panic on it then ends that thread instead of the
 * process. The capped arenas it creates are tracked until destroyed, so the
 * ones a panic leaves behind can be released. */
typedef struct {
    GrayArena **arenas;
    int32_t count;
    int32_t capacity;
} GrayRecoverableThread;

static pthread_key_t gray_recoverable_key;
static pthread_once_t gray_recoverable_once = PTHREAD_ONCE_INIT;
/* Zero until some thread is recoverable, so other programs skip the lookup. */
static int32_t gray_recoverable_used = 0;

static void gray_recoverable_make_key(void) {
    pthread_key_create(&gray_recoverable_key, NULL);
}

static GrayRecoverableThread *gray_recoverable_current(void) {
    if (!gray_atomic_load32(&gray_recoverable_used)) return NULL;
    return (GrayRecoverableThread *)pthread_getspecific(gray_recoverable_key);
}

void gray_recoverable_thread_begin(void) {
    pthread_once(&gray_recoverable_once, gray_recoverable_make_key);
    gray_atomic_store32(&gray_recoverable_used, 1);
    /* Without memory for the record, a panic keeps ending the process. */
    pthread_setspecific(gray_recoverable_key, calloc(1, sizeof(GrayRecoverableThread)));
}

void gray_recoverable_thread_release(void) {
    GrayRecoverableThread *thread = gray_recoverable_current();
    if (!thread) return;
    pthread_setspecific(gray_recoverable_key, NULL);
    for (int32_t i = thread->count - 1; i >= 0; i--) {
        gray_arena_destroy(thread->arenas[i], __FILE__, __LINE__);
        free(thread->arenas[i]);
    }
    free(thread->arenas);
    free(thread);
}

void gray_end_recoverable_thread(void) {
    if (gray_recoverable_current()) pthread_exit(NULL);
}

static void gray_recoverable_track(GrayArena *arena) {
    GrayRecoverableThread *thread = gray_recoverable_current();
    if (!thread) return;
    if (thread->count == thread->capacity) {
        int32_t capacity = thread->capacity ? thread->capacity * 2 : 16;
        GrayArena **arenas = (GrayArena **)realloc(thread->arenas, sizeof(GrayArena *) * (size_t)capacity);
        if (!arenas) return; /* untracked: a panic would leak it */
        thread->arenas = arenas;
        thread->capacity = capacity;
    }
    thread->arenas[thread->count++] = arena;
}

static void gray_recoverable_untrack(const GrayArena *arena) {
    GrayRecoverableThread *thread = gray_recoverable_current();
    if (!thread) return;
    /* Arenas are destroyed in roughly the reverse order of creation. */
    for (int32_t i = thread->count - 1; i >= 0; i--) {
        if (thread->arenas[i] != arena) continue;
        thread->arenas[i] = thread->arenas[--thread->count];
        return;
    }
}

GrayArena *gray_capped_arena_create(size_t initial_size) {
    GrayArena *arena = gray_arena_create(initial_size);
    arena->maximum_bytes = gray_arena_cap;
    gray_recoverable_track(arena);
    return arena;
}

void *gray_arena_alloc_uninitialized(GrayArena *arena, size_t size) {
    if (arena->is_destroyed)
        gray_panic_code("P0001", "cannot allocate from a destroyed arena; mem.destroy() was already called on this arena");
    arena->alloc_count++;
    if (arena->counts_toward_total) gray_total_alloc_count++;
    size = ALIGN_UP(size, 8);
    if (size > arena->current->size - arena->current->used) {
        size_t block_size = arena->default_block_size;
        if (size > block_size) block_size = size;
        if (arena->maximum_bytes > 0 &&
            arena->total_allocated + block_size > arena->maximum_bytes) {
            gray_panic_code("P0104",
                "arena memory limit exceeded: attempted to grow beyond the maximum of %zu bytes",
                arena->maximum_bytes);
        }
        GrayArenaBlock *block = gray_arena_block_create(block_size);
        arena->current->next = block;
        arena->current = block;
        arena->total_allocated += block_size;
        if (arena->total_allocated > arena->peak_bytes)
            arena->peak_bytes = arena->total_allocated;
    }
    void *allocation = arena->current->data + arena->current->used;
    arena->current->used += size;
    return allocation;
}

void *gray_arena_alloc(GrayArena *arena, size_t size) {
    void *allocation = gray_arena_alloc_uninitialized(arena, size);
    memset(allocation, 0, ALIGN_UP(size, 8));
    return allocation;
}

void gray_arena_reset(GrayArena *arena) {
    /* Reset all blocks — reuse memory without freeing */
    GrayArenaBlock *block = arena->first;
    while (block) {
        block->used = 0;
        block = block->next;
    }
    arena->current = arena->first;
    arena->total_allocated = arena->first ? arena->first->size : 0;
    arena->reset_count++;
}

void gray_arena_destroy(GrayArena *arena, const char *file, int line) {
    if (!arena) return;
    if (arena->is_destroyed)
        gray_panic_code_at(file, line, "P0002", "mem.destroy() called on an arena that was already destroyed; each arena can only be destroyed once");
    GrayArenaBlock *block = arena->first;
    while (block) {
        GrayArenaBlock *next = block->next;
        free(block);
        block = next;
    }
    arena->first = NULL;
    arena->current = NULL;
    arena->is_destroyed = true;
    gray_recoverable_untrack(arena);
    /* Don't free the arena struct — keep it alive so the destroyed flag
     * can be checked if the user calls destroy again. It will be cleaned
     * up at process exit. */
}

size_t gray_arena_usage(GrayArena *arena) {
    size_t total = 0;
    GrayArenaBlock *block = arena->first;
    while (block) {
        total += block->used;
        block = block->next;
    }
    return total;
}

size_t gray_arena_block_count(GrayArena *arena) {
    size_t count = 0;
    GrayArenaBlock *block = arena->first;
    while (block) {
        count++;
        block = block->next;
    }
    return count;
}

/* --- Error --- */

GrayError *gray_error_new(GrayArena *arena, int64_t code, GrayString message) {
    /* An Error is shared by every copy of the value and no scope or return
     * copies it, so it lives in the heap arena; `arena` is the fallback for a
     * thread without one. */
    if (gray_heap_arena) arena = gray_heap_arena;
    GrayError *error = (GrayError *)gray_arena_alloc(arena, sizeof(GrayError));
    error->code = code;
    error->msg = gray_string_new(arena, message.data, message.len);
    return error;
}

GrayError *gray_error_for_write(GrayError **slot) {
    if (!*slot) *slot = gray_error_new(gray_heap_arena, GRAY_ERR_Unknown, gray_string_lit(""));
    return *slot;
}

/* Map a C errno value to the closest builtin ErrorCode slot. */
int64_t gray_errno_code(int error_number) {
    switch (error_number) {
        case ENOENT:       return GRAY_ERR_NotFound;
        case EEXIST:       return GRAY_ERR_AlreadyExists;
        case EACCES:
        case EPERM:        return GRAY_ERR_PermissionDenied;
        case EINVAL:       return GRAY_ERR_InvalidInput;
        case ERANGE:       return GRAY_ERR_OutOfRange;
        case ENOSYS:       return GRAY_ERR_Unsupported;
        case EINTR:        return GRAY_ERR_Interrupted;
        case ETIMEDOUT:    return GRAY_ERR_Timeout;
#ifdef EAGAIN
        case EAGAIN:       return GRAY_ERR_WouldBlock;
#endif
#if defined(EWOULDBLOCK) && EWOULDBLOCK != EAGAIN
        case EWOULDBLOCK:  return GRAY_ERR_WouldBlock;
#endif
#ifdef ECONNREFUSED
        case ECONNREFUSED: return GRAY_ERR_ConnectionRefused;
#endif
#ifdef ECONNRESET
        case ECONNRESET:   return GRAY_ERR_ConnectionReset;
#endif
#ifdef EADDRINUSE
        case EADDRINUSE:   return GRAY_ERR_AddressInUse;
#endif
#ifdef EPIPE
        case EPIPE:        return GRAY_ERR_BrokenPipe;
#endif
        default:           return GRAY_ERR_IoFailure;
    }
}

/* --- String --- */

GrayString gray_string_new(GrayArena *arena, const char *text, int32_t length) {
    char *data = (char *)gray_arena_alloc_uninitialized(arena, (size_t)length + 1);
    memcpy(data, text, (size_t)length);
    data[length] = '\0';
    GrayString string;
    string.data = data;
    string.len = length;
    return string;
}

GrayString gray_c_string_dup(GrayArena *arena, const char *text) {
    if (text == NULL) return gray_string_lit("");
    size_t length = strlen(text);
    if (length > (size_t)INT32_MAX) length = (size_t)INT32_MAX;
    char *data = (char *)gray_arena_alloc_uninitialized(arena, length + 1);
    memcpy(data, text, length);
    data[length] = '\0';
    GrayString string;
    string.data = data;
    string.len = (int32_t)length;
    return string;
}

GrayString gray_string_format(GrayArena *arena, const char *format, ...) {
    /* Format once into a stack buffer. The common callers — "%lld"/"%llu" for
     * an interpolated integer, println(i64) — never exceed 20 digits plus a
     * sign, so this is the whole job. Only a result that overflows the buffer
     * (a long "%s" path in a stdlib error message) pays the size-then-fill
     * fallback. */
    char buffer[32];
    va_list arguments;
    va_start(arguments, format);
    int needed = vsnprintf(buffer, sizeof buffer, format, arguments);
    va_end(arguments);

    if (needed < 0) {
        gray_panic_code("P0167", "formatted result exceeds maximum string length");
    }

    char *data = (char *)gray_arena_alloc_uninitialized(arena, (size_t)needed + 1);
    if ((size_t)needed < sizeof buffer) {
        memcpy(data, buffer, (size_t)needed + 1);
    } else {
        va_start(arguments, format);
        vsnprintf(data, (size_t)needed + 1, format, arguments);
        va_end(arguments);
    }

    GrayString string;
    string.data = data;
    string.len = (int32_t)needed;
    return string;
}

GrayString gray_string_concat(GrayArena *arena, GrayString left, GrayString right) {
    if (right.len > INT32_MAX - left.len) {
        fprintf(stderr, "Grayscale runtime: string concatenation overflow\n");
        exit(1);
    }
    int32_t new_length = left.len + right.len;
    char *data = (char *)gray_arena_alloc_uninitialized(arena, (size_t)new_length + 1);
    memcpy(data, left.data, (size_t)left.len);
    memcpy(data + left.len, right.data, (size_t)right.len);
    data[new_length] = '\0';
    GrayString result = { data, new_length };
    return result;
}

/* Join `count` GrayString parts in one pass: sum the lengths, allocate once,
 * copy each part exactly once. Used for string interpolation, where the
 * left-associative gray_string_concat chain would re-copy the accumulated
 * prefix at every boundary (O(n^2) in part count) and allocate n-1 dead
 * intermediates. Null-safe: a part with NULL data must have len 0. */
GrayString gray_string_concat_n(GrayArena *arena, int count, ...) {
    va_list arguments;

    va_start(arguments, count);
    int64_t total = 0;
    for (int i = 0; i < count; i++) {
        GrayString part = va_arg(arguments, GrayString);
        total += part.len;
    }
    va_end(arguments);

    if (total > INT32_MAX) {
        fprintf(stderr, "Grayscale runtime: string concatenation overflow\n");
        exit(1);
    }

    int32_t new_length = (int32_t)total;
    char *data = (char *)gray_arena_alloc_uninitialized(arena, (size_t)new_length + 1);
    int32_t offset = 0;

    va_start(arguments, count);
    for (int i = 0; i < count; i++) {
        GrayString part = va_arg(arguments, GrayString);
        if (part.len > 0) {
            memcpy(data + offset, part.data, (size_t)part.len);
            offset += part.len;
        }
    }
    va_end(arguments);

    data[new_length] = '\0';
    GrayString result = { data, new_length };
    return result;
}

/* --- Scope-based memory management --- */

GrayScopeMark gray_scope_save(GrayArena *arena) {
    GrayScopeMark mark;
    mark.block = arena->current;
    mark.used = arena->current ? arena->current->used : 0;
    return mark;
}

void gray_scope_restore(GrayArena *arena, GrayScopeMark mark) {
    /* Reset all blocks AFTER the marked block */
    if (!mark.block) return;
    GrayArenaBlock *block = mark.block->next;
    while (block) {
        block->used = 0;
        block = block->next;
    }
    /* Reset the marked block to the saved position */
    mark.block->used = mark.used;
    arena->current = mark.block;
}

/* --- Stack depth guard --- */
#if !defined(__TINYC__)
_Thread_local int gray_call_depth = 0;
_Thread_local const char *gray_call_names[GRAY_MAX_CALL_DEPTH + 1];
_Thread_local uintptr_t gray_stack_floor = UINTPTR_MAX;
#endif

/* Stack kept free below the floor: room for the frame that passed the check,
 * the runtime calls it makes, and the panic itself. */
#define GRAY_STACK_RESERVE (256 * 1024)

/* The floor for the calling thread, or 0 (no check) where its stack bounds
 * cannot be read. */
static uintptr_t gray_measure_stack_floor(void) {
    uintptr_t lowest = 0;
    size_t size = 0;
#if GRAY_RUNTIME_WINDOWS
    MEMORY_BASIC_INFORMATION region;
    if (!VirtualQuery(&region, &region, sizeof(region))) return 0;
    lowest = (uintptr_t)region.AllocationBase;
    size = (uintptr_t)region.BaseAddress + region.RegionSize - lowest;
#elif defined(__APPLE__)
    size = pthread_get_stacksize_np(pthread_self());
    lowest = (uintptr_t)pthread_get_stackaddr_np(pthread_self()) - size;
#elif defined(__linux__)
    pthread_attr_t attributes;
    void *base = NULL;
    if (pthread_getattr_np(pthread_self(), &attributes) != 0) return 0;
    int result_code = pthread_attr_getstack(&attributes, &base, &size);
    pthread_attr_destroy(&attributes);
    if (result_code != 0) return 0;
    lowest = (uintptr_t)base;
#endif
    if (!lowest) return 0;
    /* A quarter of a small stack, so most of it stays usable. */
    size_t reserve = size / 4 < GRAY_STACK_RESERVE ? size / 4 : GRAY_STACK_RESERVE;
    return lowest + reserve;
}

void gray_check_stack(uintptr_t frame, const char *file, int line) {
    if (gray_stack_floor == UINTPTR_MAX) gray_stack_floor = gray_measure_stack_floor();
    if (frame < gray_stack_floor) {
        gray_panic_code_at(file, line, "P0181", "stack overflow (%d calls deep)", gray_call_depth);
    }
}

/* --- Runtime Init/Shutdown --- */

typedef struct {
    GrayArena *default_arena;
    GrayArena *heap_arena;
} GrayCallbackThreadArenas;

static pthread_key_t gray_callback_arenas_key;
static pthread_once_t gray_callback_arenas_once = PTHREAD_ONCE_INIT;

static void gray_callback_thread_exit(void *raw_arenas) {
    GrayCallbackThreadArenas *arenas = (GrayCallbackThreadArenas *)raw_arenas;
    gray_arena_destroy(arenas->default_arena, __FILE__, __LINE__);
    free(arenas->default_arena);
    if (gray_arena_usage(arenas->heap_arena) == 0) {
        gray_arena_destroy(arenas->heap_arena, __FILE__, __LINE__);
        free(arenas->heap_arena);
    }
    free(arenas);
}

static void gray_callback_arenas_make_key(void) {
    pthread_key_create(&gray_callback_arenas_key, gray_callback_thread_exit);
}

void gray_callback_thread_init(void) {
    if (gray_default_arena) return;
    pthread_once(&gray_callback_arenas_once, gray_callback_arenas_make_key);
    GrayCallbackThreadArenas *arenas = (GrayCallbackThreadArenas *)malloc(sizeof(GrayCallbackThreadArenas));
    if (!arenas) abort();
    arenas->default_arena = gray_capped_arena_create(GRAY_DEFAULT_ARENA_SIZE);
    arenas->heap_arena = gray_capped_arena_create(GRAY_DEFAULT_ARENA_SIZE);
    gray_default_arena = arenas->default_arena;
    gray_heap_arena = arenas->heap_arena;
    pthread_setspecific(gray_callback_arenas_key, arenas);
}

static struct timespec gray_runtime_start_time;

void gray_runtime_init(size_t arena_limit) {
#if defined(__TINYC__)
    pthread_once(&gray_thread_state_once, gray_thread_state_make_key);
    gray_thread_state_key_ready = 1;
#endif
    gray_map_init_seed();
    gray_default_arena = gray_arena_create(GRAY_DEFAULT_ARENA_SIZE);
    gray_heap_arena = gray_arena_create(GRAY_DEFAULT_ARENA_SIZE);
    gray_arena_cap = arena_limit;
    if (arena_limit > 0) {
        gray_default_arena->maximum_bytes = arena_limit;
        gray_heap_arena->maximum_bytes = arena_limit;
    }
    clock_gettime(CLOCK_MONOTONIC, &gray_runtime_start_time);
    /* Tear the runtime down at process exit rather than at the end of main, so
     * that a user callback registered with atexit() (which libc runs LIFO,
     * before this handler) still sees a live arena. */
    atexit(gray_runtime_shutdown);
}

double gray_runtime_uptime(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)(now.tv_sec - gray_runtime_start_time.tv_sec) +
           (double)(now.tv_nsec - gray_runtime_start_time.tv_nsec) / 1e9;
}

void gray_runtime_shutdown(void) {
    if (gray_default_arena) {
        /* A panic inside a global arena swap leaves both names on one arena. */
        if (gray_heap_arena == gray_default_arena) gray_heap_arena = NULL;
        gray_arena_destroy(gray_default_arena, __FILE__, __LINE__);
        gray_default_arena = NULL;
    }
    if (gray_heap_arena) {
        gray_arena_destroy(gray_heap_arena, __FILE__, __LINE__);
        gray_heap_arena = NULL;
    }
}

/* --- Panic --- */

static _Noreturn void gray_panic_implementation(const char *code, const char *file,
    int line, const char *prefix, GrayString value, const char *format, va_list arguments) {
    /* Under `gray test`, a panic inside a test is a test failure, not a
     * process-ending event — hand it to the runner (never returns). */
    if (gray_test_active) {
        gray_test_vfail(file, line, prefix, value, format, arguments);
    }
    fflush(stdout);
    int use_color = panic_use_color();

    /* Label: "panic" or "panic[CODE]" in bold red */
    fprintf(stderr, "%s%spanic", use_color ? COLOR_BOLD : "", use_color ? COLOR_RED : "");
    if (code) {
        fprintf(stderr, "[%s]", code);
        if (!file) fputc(':', stderr);
    }
    fprintf(stderr, "%s", use_color ? COLOR_RESET : "");

    /* Location (uncolored) */
    if (file) fprintf(stderr, " at %s:%d:", file, line);

    /* Message in bold */
    fprintf(stderr, " %s", use_color ? COLOR_BOLD : "");
    fputs(prefix, stderr);
    if (value.len) fwrite(value.data, 1, value.len, stderr);
    vfprintf(stderr, format, arguments);
    fprintf(stderr, "%s\n", use_color ? COLOR_RESET : "");
    gray_end_recoverable_thread();
    exit(1);
}

_Noreturn void gray_panic_string_at(const char *file, int line, const char *code,
    const char *prefix, GrayString value, const char *suffix, ...) {
    va_list arguments;
    va_start(arguments, suffix);
    gray_panic_implementation(code, file, line, prefix, value, suffix, arguments);
}

void gray_panic_code(const char *code, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    /* No location of its own: fall back to the current statement's location,
     * stamped by generated code (NULL before the program's first statement). */
    gray_panic_implementation(code, gray_panic_call_file, gray_panic_call_line, "", (GrayString){0}, format, arguments);
}

void gray_panic_code_at(const char *file, int line, const char *code, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    gray_panic_implementation(code, file, line, "", (GrayString){0}, format, arguments);
}

/* Out-of-line failure tails for the checked-arithmetic helpers in runtime.h.
 * The Pxxxx code and message live here, once, instead of at every arithmetic
 * site in generated code. Messages mirror the registry in error_codes.h. */
#define GRAY_ARITHMETIC_TAIL(name, code, msg)                     \
    _Noreturn void name(const char *file, int line) {        \
        gray_panic_code_at(file, line, code, "%s", msg);     \
    }
GRAY_ARITHMETIC_TAIL(gray_arith_panic_add,  "P0004", "addition result is too large; value exceeds the range of i64")
GRAY_ARITHMETIC_TAIL(gray_arith_panic_sub,  "P0005", "subtraction result is too large; value exceeds the range of i64")
GRAY_ARITHMETIC_TAIL(gray_arith_panic_mul,  "P0006", "multiplication result is too large; value exceeds the range of i64")
GRAY_ARITHMETIC_TAIL(gray_arith_panic_neg,  "P0007", "negation result is too large; value exceeds the range of i64")
GRAY_ARITHMETIC_TAIL(gray_arith_panic_uadd, "P0008", "addition result is too large; value exceeds the range of u64")
GRAY_ARITHMETIC_TAIL(gray_arith_panic_usub, "P0009", "subtraction result is negative, but u64 cannot hold negative values")
GRAY_ARITHMETIC_TAIL(gray_arith_panic_umul, "P0010", "multiplication result is too large; value exceeds the range of u64")
#undef GRAY_ARITHMETIC_TAIL
