/*
 * runtime.h — Core runtime header included in all generated C code.
 * Defines the arena allocator, GrayString, GrayError, scope management,
 * overflow-checked arithmetic, and panic infrastructure.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAY_RUNTIME_H
#define GRAY_RUNTIME_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <setjmp.h>

#include "../util/error_code_builtins.h"

/* --- Arena Defaults --- */
#define GRAY_DEFAULT_ARENA_SIZE   (1024 * 1024)
#define GRAY_MIN_ARENA_SIZE       4096

/* --- Arena Allocator --- */

typedef struct GrayArenaBlock {
    struct GrayArenaBlock *next;
    size_t size;
    size_t used;
    char data[];
} GrayArenaBlock;

typedef struct {
    GrayArenaBlock *first;
    GrayArenaBlock *current;
    size_t default_block_size;
    size_t maximum_bytes;         /* 0 = unlimited (user arenas) */
    size_t total_allocated;   /* cumulative bytes across all blocks */
    size_t peak_bytes;        /* high-water mark of total_allocated */
    size_t alloc_count;       /* cumulative allocations on this arena */
    bool is_destroyed;
    uint64_t reset_count;     /* bumped by every reset, so a pointer from before it can be told from one after */
    bool counts_toward_total; /* allocations feed gray_total_alloc_count; false for mem.arena() arenas */
} GrayArena;
#define GRAY_ARENA_DECLARED

GrayArena *gray_arena_create(size_t initial_size);
GrayArena *gray_capped_arena_create(size_t initial_size);
void *gray_arena_alloc(GrayArena *arena, size_t size);
void *gray_arena_alloc_uninitialized(GrayArena *arena, size_t size);
void gray_arena_reset(GrayArena *arena);
void gray_arena_destroy(GrayArena *arena, const char *file, int line);
size_t gray_arena_usage(GrayArena *arena);
size_t gray_arena_block_count(GrayArena *arena);

/* TinyCC emits ELF-style thread-local access, which faults on Mach-O and has
 * no runtime to back it in a program it links itself. Under it the per-thread
 * globals below live in one heap block per thread, reached through an
 * accessor; each name expands to an lvalue, so no use site changes. */
#define GRAY_MAX_CALL_DEPTH 10000

#if defined(__TINYC__)
typedef struct {
    GrayArena *default_arena;
    GrayArena *heap_arena;
    size_t total_alloc_count;
    const char *panic_call_file;
    int panic_call_line;
    int call_depth;
    const char *call_names[GRAY_MAX_CALL_DEPTH + 1];
    uintptr_t stack_floor;
} GrayThreadState;

GrayThreadState *gray_thread_state(void);
#define gray_default_arena (gray_thread_state()->default_arena)
#define gray_heap_arena (gray_thread_state()->heap_arena)
#define gray_total_alloc_count (gray_thread_state()->total_alloc_count)
#define gray_panic_call_file (gray_thread_state()->panic_call_file)
#define gray_panic_call_line (gray_thread_state()->panic_call_line)
#define gray_call_depth (gray_thread_state()->call_depth)
#define gray_call_names (gray_thread_state()->call_names)
#define gray_stack_floor (gray_thread_state()->stack_floor)
/* One accessor call for the pair; generated code stamps the location before
 * every statement that can panic. */
#define gray_set_panic_call(file, line) \
    do { GrayThreadState *gray_state = gray_thread_state(); \
         gray_state->panic_call_file = (file); gray_state->panic_call_line = (line); } while (0)
#else
#define gray_set_panic_call(file, line) \
    do { gray_panic_call_file = (file); gray_panic_call_line = (line); } while (0)
#endif

/* Per-thread default arena — each thread (including spawned threads) gets its own. */
#if !defined(__TINYC__)
extern _Thread_local GrayArena *gray_default_arena;
#endif

/* Persistent heap arena — lives for the lifetime of the program.
 * Used by new() so returned pointers are never dangling. */
#if !defined(__TINYC__)
extern _Thread_local GrayArena *gray_heap_arena;
#endif

/* Cumulative count of allocations made against arenas flagged
 * counts_toward_total: the default and heap arenas, the per-loop, per-if and
 * per-function arenas swapped in over them, and thread arenas — every arena
 * except those from mem.arena(). Tracked separately from GrayArena::alloc_count
 * because a loop body swaps in a fresh per-iteration arena and destroys it
 * every pass: reading the installed arena's own counter makes the total drop
 * to zero on loop entry and discards everything the body allocated.
 * Thread-local to match the arena globals it follows. */
#if !defined(__TINYC__)
extern _Thread_local size_t gray_total_alloc_count;
#endif

/* --- String --- */

typedef struct {
    const char *data;
    int32_t len;
} GrayString;

/* --- Error --- */

/* Builtin ErrorCode slots, shared by the runtime/stdlib and generated code.
 * User #error_code enum variants are numbered after these by codegen. */
enum {
#define GRAY_ERR_SLOT(name) GRAY_ERR_##name,
    GRAY_ERROR_CODE_BUILTINS(GRAY_ERR_SLOT)
#undef GRAY_ERR_SLOT
};

/* code is an ErrorCode slot number (see error_code_builtins.h); slot 0 is
 * Unknown. "No error" is nil one level up, never a GrayError with code 0. */
typedef struct {
    int64_t code;
    GrayString msg;
} GrayError;

/* Create an error on the default arena */
GrayError *gray_error_new(GrayArena *arena, int64_t code, GrayString message);

/* The Error in `slot`, for a write to one of its members. A nil slot first gets
 * an Unknown error with an empty message, on the heap arena. */
GrayError *gray_error_for_write(GrayError **slot);

/* Map a C errno value to the closest builtin ErrorCode slot. */
int64_t gray_errno_code(int error_number);

/* gray_error_code_name(int64_t) — variant name for an ErrorCode slot — is
 * emitted per-program into the generated C (builtins + #error_code variants),
 * not provided by the runtime library. */

/* --- SourceLocation: compile-time substituted by the here() builtin --- */

typedef struct {
    GrayString file;
    int64_t line;
    int64_t column;
} GrayStruct_SourceLocation;

/* Create a string from a C string literal (no copy, points to static data) */
static inline GrayString gray_string_lit(const char *text) {
    GrayString string;
    string.data = text;
    string.len = (int32_t)strlen(text);
    return string;
}

/* String literal with explicit length — for strings containing null bytes */
static inline GrayString gray_string_lit_len(const char *text, int32_t length) {
    GrayString string;
    string.data = text;
    string.len = length;
    return string;
}

/* Compile-time string literal — works at file scope (C11 compliant) */
#define GRAY_STRING_LIT(s) ((GrayString){ (s), sizeof(s) - 1 })

/* Create a string with a copy on the arena */
GrayString gray_string_new(GrayArena *arena, const char *text, int32_t length);

/* Create a Grayscale string from a C char* by copying onto the arena.
 * NULL input -> empty string. Length is clamped at INT32_MAX. The
 * result has the same lifetime contract as every other arena string,
 * regardless of what happens to the source pointer afterwards. */
GrayString gray_c_string_dup(GrayArena *arena, const char *text);

/* String formatting (for interpolation) */
GrayString gray_string_format(GrayArena *arena, const char *format, ...);

/* Null-terminate a GrayString into a caller-provided buffer.
 * Truncates to buf_size-1 if needed. Returns buf for convenience. */
static inline const char *gray_cstr(GrayString string, char *buffer, size_t buffer_size) {
    size_t length = (size_t)string.len < buffer_size - 1 ? (size_t)string.len : buffer_size - 1;
    memcpy(buffer, string.data, length);
    buffer[length] = '\0';
    return buffer;
}

/* String comparison */
static inline bool gray_string_eq(GrayString left, GrayString right) {
    if (left.len != right.len) return false;
    return memcmp(left.data, right.data, (size_t)left.len) == 0;
}

/* Value of an ASCII hex digit, or -1 when `character` is not one. */
static inline int gray_hex_digit_value(char character) {
    if (character >= '0' && character <= '9') return character - '0';
    if (character >= 'a' && character <= 'f') return character - 'a' + 10;
    if (character >= 'A' && character <= 'F') return character - 'A' + 10;
    return -1;
}

/* String concatenation */
GrayString gray_string_concat(GrayArena *arena, GrayString left, GrayString right);

/* Single-pass join of `count` GrayString parts (one allocation, one copy per
 * part). Codegen uses this for string interpolation. */
GrayString gray_string_concat_n(GrayArena *arena, int count, ...);

/* --- Runtime Init/Shutdown --- */

void gray_runtime_init(size_t arena_limit);

/* Gives the calling thread a default and a heap arena if it has none: a
 * thread a C library created and then ran a Grayscale callback on. The arenas
 * are released when the thread exits (the heap arena only if nothing was
 * allocated from it, since a new() pointer can outlive the thread). */
void gray_callback_thread_init(void);
void gray_runtime_shutdown(void);

/* Seconds elapsed since gray_runtime_init() was called */
double gray_runtime_uptime(void);

/* --- Scope-based memory management --- */

/* Watermark for mark-and-reset scoping. Save the arena's usage at
 * scope entry; on scope exit, reset to the watermark to free all
 * allocations made during the scope. */
typedef struct {
    GrayArenaBlock *block;
    size_t used;
} GrayScopeMark;

/* Save current arena state */
GrayScopeMark gray_scope_save(GrayArena *arena);

/* Restore arena to a saved state — frees everything allocated after
 * the mark. Only called for void scopes (no return value to preserve). */
void gray_scope_restore(GrayArena *arena, GrayScopeMark mark);

/* --- Panic --- */

/* Source location of the statement currently executing. Generated code stamps
 * this as it enters each statement so a panic raised from stdlib or builtin C
 * code via gray_panic_code() — which has no location of its own — still
 * reports the .gray file and line, the same as a language-level panic. NULL
 * before the first statement of a program runs. */
#if !defined(__TINYC__)
extern _Thread_local const char *gray_panic_call_file;
#endif
#if !defined(__TINYC__)
extern _Thread_local int gray_panic_call_line;
#endif

void gray_panic_code(const char *code, const char *format, ...)
    __attribute__((format(printf, 2, 3), noreturn));

void gray_panic_code_at(const char *file, int line, const char *code, const char *format, ...)
    __attribute__((format(printf, 4, 5), noreturn));

/* --- Recoverable threads (see runtime.c) --- */
/* Marks the calling thread: until released, a panic on it ends the thread. */
void gray_recoverable_thread_begin(void);
/* Unmarks the thread and destroys the capped arenas it still holds. */
void gray_recoverable_thread_release(void);
/* Ends the calling thread if it is marked; returns otherwise. */
void gray_end_recoverable_thread(void);

/* --- Test-runner failure hook (see runtime/test.c) ---
 * While a #test function is executing under `gray test`, gray_test_active is
 * true and any panic or failed assert is redirected here instead of exit(1):
 * the message is captured and control longjmps back to the runner so the
 * remaining tests still run. In every other program these are inert. */
extern bool gray_test_active;
extern jmp_buf gray_test_env;
/* True only on the thread that runs the tests, the one gray_test_env belongs to.
 * A failure on any other thread is recorded and ends that thread. */
bool gray_test_on_runner_thread(void);

_Noreturn void gray_panic_string_at(const char *file, int line, const char *code,
    const char *prefix, GrayString value, const char *suffix, ...)
    __attribute__((format(printf, 6, 7)));
_Noreturn void gray_test_vfail(const char *file, int line, const char *prefix, GrayString value,
                               const char *format, va_list arguments);
_Noreturn void gray_test_fail(const char *code, const char *file, int line,
                              const char *format, ...)
    __attribute__((format(printf, 4, 5)));

/* Nil-check a pointer and return it, so a checked dereference stays an
 * lvalue: `((T*)gray_ptr_check(ptr, f, l))->field` can be assigned, indexed,
 * or have its address taken, unlike a statement-expression wrapper. */
static inline void *gray_ptr_check(void *allocation, const char *file, int line) {
    if (!allocation) gray_panic_code_at(file, line, "P0080", "nil pointer dereference");
    return allocation;
}

/* Arena-liveness check for a @mem pointer, composable the same way as
 * gray_ptr_check so a checked dereference stays an lvalue. Codegen emits
 * this ahead of a dereference of a variable it traced back to a direct
 * mem.init()/mem.alloc() call, re-checking the same arena expression that
 * produced the pointer — see is_stable_arena_expr in codegen.c. Catches a
 * use-after-destroy/reset the compile-time pointer checker couldn't trace
 * (an arena reached other than by a plain parameter name — STANDARD 11.7). */
static inline void *gray_mem_check_live(GrayArena *arena, void *allocation, const char *file, int line) {
    if (arena && arena->is_destroyed) {
        gray_panic_code_at(file, line, "P0117",
            "dereferenced a pointer into an arena that has been destroyed or reset");
    }
    return allocation;
}

/* gray_mem_check_live for a pointer whose arena epoch was recorded when it
 * was allocated: a reset since then has handed its memory out again. */
static inline void *gray_mem_check_live_epoch(GrayArena *arena, uint64_t epoch, void *allocation,
                                              const char *file, int line) {
    if (arena && arena->reset_count != epoch) {
        gray_panic_code_at(file, line, "P0117",
            "dereferenced a pointer into an arena that has been destroyed or reset");
    }
    return gray_mem_check_live(arena, allocation, file, line);
}

/* --- Stack depth guard --- */

#if !defined(__TINYC__)
extern _Thread_local int gray_call_depth;
extern _Thread_local const char *gray_call_names[GRAY_MAX_CALL_DEPTH + 1];
/* Lowest frame address a call may start at on this thread; UINTPTR_MAX until
 * the thread's first call measures its stack. */
extern _Thread_local uintptr_t gray_stack_floor;
#endif

/* Slow path of the guard, for a frame below gray_stack_floor: panics unless
 * this is the thread's first call and the measured stack still has room. */
void gray_check_stack(uintptr_t frame, const char *file, int line);

static inline void gray_enter_func(const char *file, int line, const char *name) {
    if (++gray_call_depth > GRAY_MAX_CALL_DEPTH) {
        gray_panic_code_at(file, line, "P0003", "maximum recursion depth exceeded (%d calls deep)",
            GRAY_MAX_CALL_DEPTH);
    }
    uintptr_t frame = (uintptr_t)__builtin_frame_address(0);
    if (frame < gray_stack_floor) gray_check_stack(frame, file, line);
    gray_call_names[gray_call_depth] = name;
}

static inline void gray_exit_func(void) {
    gray_call_depth--;
}

/* Overflow-checked integer arithmetic.
 *
 * The failure path of each check is an out-of-line, two-argument call rather
 * than an inline gray_panic_code_at() with the Pxxxx code and message threaded
 * through: a function body with thousands of arithmetic operations expands one
 * of these at every one, and the smaller, uniform expansion keeps the C the
 * backend has to chew through in check. Messages mirror error_codes.h. */
_Noreturn void gray_arith_panic_add(const char *file, int line);

/* The signature each function reference in the program was typed with, in its
 * canonical encoded form ("func(i64)->i64"); the generated C defines the table.
 * A bare func value holds a pointer and no signature, so where it flows into a
 * typed func slot, gray_func_check compares the signature the slot expects. */
typedef struct { void *function; const char *signature; } GrayFunctionSignatureEntry;
extern const GrayFunctionSignatureEntry gray_function_signatures[];

static inline void *gray_func_check(void *function, const char *expected, const char *file, int line) {
    if (!function) return function;
    for (const GrayFunctionSignatureEntry *entry = gray_function_signatures; entry->function; entry++) {
        if (entry->function != function) continue;
        if (strcmp(entry->signature, expected) != 0)
            gray_panic_code_at(file, line, "P0164", "function reference signature mismatch: expected %s, got %s",
                               expected, entry->signature);
        return function;
    }
    return function;
}
_Noreturn void gray_arith_panic_sub(const char *file, int line);
_Noreturn void gray_arith_panic_mul(const char *file, int line);
_Noreturn void gray_arith_panic_neg(const char *file, int line);
_Noreturn void gray_arith_panic_uadd(const char *file, int line);
_Noreturn void gray_arith_panic_usub(const char *file, int line);
_Noreturn void gray_arith_panic_umul(const char *file, int line);

/* Marks a branch the program cannot reach. TinyCC has no __builtin_unreachable. */
#if !defined(__TINYC__)
#define GRAY_UNREACHABLE() __builtin_unreachable()
#else
#define GRAY_UNREACHABLE() abort()
#endif

/* Overflow-detecting arithmetic: store the wrapped result in *result and return
 * whether the mathematical result did not fit. GCC and Clang provide it as a
 * builtin; TinyCC defines __GNUC__ without implementing it, so it gets a range
 * check with identical results. */
#if !defined(__TINYC__)
#define gray_add_overflows_i64(left, right, result) __builtin_add_overflow((left), (right), (result))
#define gray_sub_overflows_i64(left, right, result) __builtin_sub_overflow((left), (right), (result))
#define gray_mul_overflows_i64(left, right, result) __builtin_mul_overflow((left), (right), (result))
#define gray_add_overflows_u64(left, right, result) __builtin_add_overflow((left), (right), (result))
#define gray_mul_overflows_u64(left, right, result) __builtin_mul_overflow((left), (right), (result))
#else
static inline bool gray_add_overflows_i64(int64_t left, int64_t right, int64_t *result) {
    *result = (int64_t)((uint64_t)left + (uint64_t)right);
    return ((left ^ *result) & (right ^ *result)) < 0;
}

static inline bool gray_sub_overflows_i64(int64_t left, int64_t right, int64_t *result) {
    *result = (int64_t)((uint64_t)left - (uint64_t)right);
    return ((left ^ right) & (left ^ *result)) < 0;
}

static inline bool gray_mul_overflows_i64(int64_t left, int64_t right, int64_t *result) {
    *result = (int64_t)((uint64_t)left * (uint64_t)right);
    if (left == 0 || right == 0) return false;
    if (left == -1) return right == INT64_MIN;
    if (right == -1) return left == INT64_MIN;
    if (left > 0) return right > 0 ? left > INT64_MAX / right : right < INT64_MIN / left;
    return right > 0 ? left < INT64_MIN / right : left < INT64_MAX / right;
}

static inline bool gray_add_overflows_u64(uint64_t left, uint64_t right, uint64_t *result) {
    *result = left + right;
    return *result < left;
}

static inline bool gray_mul_overflows_u64(uint64_t left, uint64_t right, uint64_t *result) {
    *result = left * right;
    return left != 0 && *result / left != right;
}
#endif

/* TinyCC does not inline the helpers above, so add and sub test the sign
 * directly instead of paying a call for each layer. */
static inline int64_t gray_add_check(int64_t left, int64_t right, const char *file, int line) {
    int64_t result;
#if defined(__TINYC__)
    result = (int64_t)((uint64_t)left + (uint64_t)right);
    if (((left ^ result) & (right ^ result)) < 0)
#else
    if (gray_add_overflows_i64(left, right, &result))
#endif
        gray_arith_panic_add(file, line);
    return result;
}

/* The next value of a stepped range loop. A sum that overflows is already past
 * the stop, so the loop ends there instead of panicking on a value it would
 * only compare and discard. */
static inline int64_t gray_range_advance(int64_t value, int64_t step, int64_t stop) {
    int64_t result;
#if defined(__TINYC__)
    result = (int64_t)((uint64_t)value + (uint64_t)step);
    if (((value ^ result) & (step ^ result)) < 0)
#else
    if (gray_add_overflows_i64(value, step, &result))
#endif
        return stop;
    return result;
}

static inline int64_t gray_sub_check(int64_t left, int64_t right, const char *file, int line) {
    int64_t result;
#if defined(__TINYC__)
    result = (int64_t)((uint64_t)left - (uint64_t)right);
    if (((left ^ right) & (left ^ result)) < 0)
#else
    if (gray_sub_overflows_i64(left, right, &result))
#endif
        gray_arith_panic_sub(file, line);
    return result;
}

static inline int64_t gray_mul_check(int64_t left, int64_t right, const char *file, int line) {
    int64_t result;
    if (gray_mul_overflows_i64(left, right, &result))
        gray_arith_panic_mul(file, line);
    return result;
}

static inline int64_t gray_neg_check(int64_t value, const char *file, int line) {
    int64_t result;
    if (gray_sub_overflows_i64((int64_t)0, value, &result))
        gray_arith_panic_neg(file, line);
    return result;
}

/* Overflow-checked unsigned integer arithmetic */
static inline uint64_t gray_uadd_check(uint64_t left, uint64_t right, const char *file, int line) {
    uint64_t result;
    if (gray_add_overflows_u64(left, right, &result))
        gray_arith_panic_uadd(file, line);
    return result;
}

static inline uint64_t gray_usub_check(uint64_t left, uint64_t right, const char *file, int line) {
    if (right > left)
        gray_arith_panic_usub(file, line);
    return left - right;
}

static inline uint64_t gray_umul_check(uint64_t left, uint64_t right, const char *file, int line) {
    uint64_t result;
    if (gray_mul_overflows_u64(left, right, &result))
        gray_arith_panic_umul(file, line);
    return result;
}

/* Sized signed integer overflow checks (i8, i16, i32) */
static inline int64_t gray_sized_add_check(int64_t left, int64_t right, int64_t minimum_value, int64_t maximum_value,
    const char *type_name, const char *file, int line) {
    int64_t result = left + right;
    if (result < minimum_value || result > maximum_value)
        gray_panic_code_at(file, line, "P0011", "%s addition result is too large; value exceeds the range of this type", type_name);
    return result;
}

static inline int64_t gray_sized_sub_check(int64_t left, int64_t right, int64_t minimum_value, int64_t maximum_value,
    const char *type_name, const char *file, int line) {
    int64_t result = left - right;
    if (result < minimum_value || result > maximum_value)
        gray_panic_code_at(file, line, "P0012", "%s subtraction result is too large; value exceeds the range of this type", type_name);
    return result;
}

static inline int64_t gray_sized_mul_check(int64_t left, int64_t right, int64_t minimum_value, int64_t maximum_value,
    const char *type_name, const char *file, int line) {
    int64_t result = left * right;
    if (result < minimum_value || result > maximum_value)
        gray_panic_code_at(file, line, "P0013", "%s multiplication result is too large; value exceeds the range of this type", type_name);
    return result;
}

static inline int64_t gray_sized_neg_check(int64_t value, int64_t minimum_value, int64_t maximum_value,
    const char *type_name, const char *file, int line) {
    int64_t result = -value;
    if (result < minimum_value || result > maximum_value)
        gray_panic_code_at(file, line, "P0014", "%s negation result is too large; value exceeds the range of this type", type_name);
    return result;
}

/* Sized unsigned integer overflow checks (u8, u16, u32).
 * Operands are int64_t so that signed operands (e.g. u8 + i64) are
 * handled correctly: a negative right-hand side must fire P0016, not
 * silently wrap to a large uint64 and trigger the wrong P0015 path. */
static inline uint64_t gray_usized_add_check(int64_t left, int64_t right, uint64_t maximum_value,
    const char *type_name, const char *file, int line) {
    int64_t result = left + right;
    if (result < 0)
        gray_panic_code_at(file, line, "P0016", "%s addition result is negative, but this unsigned type cannot hold negative values", type_name);
    if ((uint64_t)result > maximum_value)
        gray_panic_code_at(file, line, "P0015", "%s addition result is too large; value exceeds the range of this unsigned type", type_name);
    return (uint64_t)result;
}

static inline uint64_t gray_usized_sub_check(int64_t left, int64_t right, uint64_t maximum_value,
    const char *type_name, const char *file, int line) {
    int64_t result = left - right;
    if (result < 0)
        gray_panic_code_at(file, line, "P0016", "%s subtraction result is negative, but this unsigned type cannot hold negative values", type_name);
    if ((uint64_t)result > maximum_value)
        gray_panic_code_at(file, line, "P0015", "%s subtraction result is too large; value exceeds the range of this unsigned type", type_name);
    return (uint64_t)result;
}

static inline uint64_t gray_usized_mul_check(int64_t left, int64_t right, uint64_t maximum_value,
    const char *type_name, const char *file, int line) {
    int64_t result = left * right;
    if (result < 0)
        gray_panic_code_at(file, line, "P0016", "%s multiplication result is negative, but this unsigned type cannot hold negative values", type_name);
    if ((uint64_t)result > maximum_value)
        gray_panic_code_at(file, line, "P0017", "%s multiplication result is too large; value exceeds the range of this unsigned type", type_name);
    return (uint64_t)result;
}

/* Safe narrowing cast with overflow check */
static inline int64_t gray_cast_check(int64_t value, int64_t minimum_value, int64_t maximum_value,
    const char *type_name, const char *file, int line) {
    if (value < minimum_value || value > maximum_value)
        gray_panic_code_at(file, line, "P0018", "cast to %s failed; value %lld is outside the valid range (%lld to %lld)",
            type_name, (long long)value, (long long)minimum_value, (long long)maximum_value);
    return value;
}

/* A char is a Unicode scalar value: the unsigned cast checks whose maximum is
 * U+10FFFF (the only type with that maximum is char) also reject surrogates. */
static inline void gray_char_surrogate_check(uint64_t value, uint64_t maximum_value,
    const char *type_name, const char *file, int line) {
    if (maximum_value == 0x10FFFFULL && value >= 0xD800ULL && value <= 0xDFFFULL)
        gray_panic_code_at(file, line, "P0019", "cast to %s failed; value %llu is a surrogate (U+D800 to U+DFFF), not a valid character",
            type_name, (unsigned long long)value);
}

static inline uint64_t gray_ucast_check(int64_t value, uint64_t maximum_value,
    const char *type_name, const char *file, int line) {
    if (value < 0 || (uint64_t)value > maximum_value)
        gray_panic_code_at(file, line, "P0019", "cast to %s failed; value %lld is outside the valid range (0 to %llu)",
            type_name, (long long)value, (unsigned long long)maximum_value);
    gray_char_surrogate_check((uint64_t)value, maximum_value, type_name, file, line);
    return (uint64_t)value;
}

/* Safe cast to an enum: the value must name a declared variant. A flags enum
 * is a set, so any combination of its variant bits is one of its values;
 * every other enum admits only the values it declares. */
static inline int64_t gray_enum_cast_check(int64_t value, const int64_t *variants, int32_t count,
    bool is_flags, const char *type_name, const char *file, int line) {
    if (is_flags) {
        int64_t mask = 0;
        for (int32_t i = 0; i < count; i++) mask |= variants[i];
        if (value >= 0 && (value & ~mask) == 0) return value;
    } else {
        for (int32_t i = 0; i < count; i++) {
            if (variants[i] == value) return value;
        }
    }
    gray_panic_code_at(file, line, "P0107", "cast to %s failed; value %lld does not match any variant of %s",
        type_name, (long long)value, type_name);
    return value;
}

/* Safe cast to a string-backed enum: the string must equal a declared variant's value. */
static inline GrayString gray_enum_cast_check_string(GrayString value, const GrayString *variants, int32_t count,
    const char *type_name, const char *file, int line) {
    for (int32_t i = 0; i < count; i++) {
        if (variants[i].len == value.len && memcmp(variants[i].data, value.data, (size_t)value.len) == 0) return value;
    }
    gray_panic_string_at(file, line, "P0147",
        gray_string_format(gray_default_arena, "cast to %s failed; value '", type_name).data,
        value, "' does not match any variant of %s", type_name);
    return value;
}

/* Safe uint64 → int64 conversion: panics if value exceeds INT64_MAX */
static inline int64_t gray_u64_to_i64_check(uint64_t value, const char *file, int line) {
    if (value > (uint64_t)9223372036854775807LL)
        gray_panic_code_at(file, line, "P0018", "cast to i64 failed; value %llu is outside the valid range (-9223372036854775808 to 9223372036854775807)",
            (unsigned long long)value);
    return (int64_t)value;
}

/* Narrowing casts from a u64 or floating-point source. gray_cast_check/gray_ucast_check
 * take an int64_t, so a u64 at or above 2^63 would turn negative and a floating-point value
 * outside the int64 range (or NaN) would be undefined behavior before the
 * range check ever ran; these check the source value as it is. */
static inline int64_t gray_cast_check_u64(uint64_t value, int64_t minimum_value, int64_t maximum_value,
    const char *type_name, const char *file, int line) {
    if (value > (uint64_t)maximum_value)
        gray_panic_code_at(file, line, "P0018", "cast to %s failed; value %llu is outside the valid range (%lld to %lld)",
            type_name, (unsigned long long)value, (long long)minimum_value, (long long)maximum_value);
    return (int64_t)value;
}

static inline uint64_t gray_ucast_check_u64(uint64_t value, uint64_t maximum_value,
    const char *type_name, const char *file, int line) {
    if (value > maximum_value)
        gray_panic_code_at(file, line, "P0019", "cast to %s failed; value %llu is outside the valid range (0 to %llu)",
            type_name, (unsigned long long)value, (unsigned long long)maximum_value);
    gray_char_surrogate_check(value, maximum_value, type_name, file, line);
    return value;
}

/* A floating-point source truncates toward zero, so it fits when it lies strictly
 * between min - 1 and max + 1 (exact doubles for every sub-64-bit width).
 * NaN fails both comparisons and is reported as "value nan". */
static inline int64_t gray_cast_check_f64(double value, int64_t minimum_value, int64_t maximum_value,
    const char *type_name, const char *file, int line) {
    if (!(value > (double)minimum_value - 1.0 && value < (double)maximum_value + 1.0))
        gray_panic_code_at(file, line, "P0018", "cast to %s failed; value %.17g is outside the valid range (%lld to %lld)",
            type_name, value, (long long)minimum_value, (long long)maximum_value);
    return (int64_t)value;
}

static inline uint64_t gray_ucast_check_f64(double value, uint64_t maximum_value,
    const char *type_name, const char *file, int line) {
    if (!(value > -1.0 && value < (double)maximum_value + 1.0))
        gray_panic_code_at(file, line, "P0019", "cast to %s failed; value %.17g is outside the valid range (0 to %llu)",
            type_name, value, (unsigned long long)maximum_value);
    gray_char_surrogate_check((uint64_t)value, maximum_value, type_name, file, line);
    return (uint64_t)value;
}

/* Safe f64-to-i64 conversion with overflow check */
static inline int64_t gray_f64_to_i64(double value, const char *file, int line) {
    if (value > 9.223372036854775e+18 || value < -9.223372036854775e+18 ||
        value != value /* NaN */)
        gray_panic_code_at(file, line, "P0020", "cannot convert f64 to i64; the value is too large, too small, or NaN");
    return (int64_t)value;
}

/* Safe f64-to-u64 conversion with range check */
static inline uint64_t gray_f64_to_u64(double value, const char *file, int line) {
    /* 1.8446744073709552e+19 == 2^64 exactly as a double; any value >= it overflows uint64 */
    if (value < 0.0 || value >= 1.8446744073709552e+19 || value != value /* NaN */)
        gray_panic_code_at(file, line, "P0091", "cannot convert f64 to u64; the value is negative, too large, or NaN");
    return (uint64_t)value;
}

/* --- Result types for (value, Error) destructuring --- */

/* Forward declarations for types defined in other headers */
struct GrayArray_tag;
struct GrayMap_tag;

typedef struct { int64_t v0; GrayError *v1; } GrayResult_i64;
typedef struct { void *v0; GrayError *v1; } GrayResult_ptr;

/* Wrap a bool-returning call into a GrayResult_bool.
 * Usage: GRAY_RESULT_WRAP_BOOL(arena, some_call(...), code, error_message); */
#define GRAY_RESULT_WRAP_BOOL(arena, call, code, error_message) \
    do { GrayResult_bool gray_macro_result_; gray_macro_result_.v0 = (call); \
         if (gray_macro_result_.v0) { gray_macro_result_.v1 = NULL; } \
         else { gray_macro_result_.v1 = gray_error_new((arena), (code), (error_message)); } \
         return gray_macro_result_; } while (0)

#endif
