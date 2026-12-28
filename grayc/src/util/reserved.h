/*
 * reserved.h — Canonical sorted lists of reserved identifiers (type names,
 * builtins, stdlib modules, stdlib structs) that the user may not shadow.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 *
 * Contributors:
 *  - @sjh9714
 */

#ifndef GRAY_RESERVED_H
#define GRAY_RESERVED_H

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static inline int gray_string_pointer_compare(const void *left, const void *right) {
    return strcmp(*(const char *const *)left, *(const char *const *)right);
}

/* --- Reserved type names (STANDARD.md §2.5) --- */

static const char *const gray_reserved_type_names[] = {
    "Error",
    "ErrorCode",
    "SourceLocation",
    "bool",
    "char",
    "f32",
    "f64",
    "func",
    "i128",
    "i16",
    "i256",
    "i32",
    "i64",
    "i8",
    "map",
    "nil",
    "string",
    "u128",
    "u16",
    "u256",
    "u32",
    "u64",
    "u8",
    "void",
};

#define GRAY_RESERVED_TYPE_NAMES_COUNT \
    ((int)(sizeof(gray_reserved_type_names) / sizeof(gray_reserved_type_names[0])))

static inline bool is_reserved_type_name(const char *name) {
    return bsearch(&name, gray_reserved_type_names,
                   (size_t)GRAY_RESERVED_TYPE_NAMES_COUNT,
                   sizeof(const char *), gray_string_pointer_compare) != NULL;
}

/* --- Builtin function names --- */

static const char *const gray_builtin_function_names[] = {
    "addr",
    "assert",
    "cast",
    "char_count",
    "copy",
    "embed",
    "eprint",
    "eprintln",
    "error",
    "exit",
    "fields",
    "flush",
    "from_c_string",
    "here",
    "input",
    "len",
    "new",
    "panic",
    "print",
    "println",
    "range",
    "raw",
    "ref",
    "size_of",
    "sleep_ms",
    "sleep_ns",
    "sleep_s",
    "system",
    "to_c_string",
    "to_char",
    "type_of",
    "wrap_add",
    "wrap_div",
    "wrap_mult",
    "wrap_sub",
};

#define GRAY_BUILTIN_FUNCTION_NAMES_COUNT \
    ((int)(sizeof(gray_builtin_function_names) / sizeof(gray_builtin_function_names[0])))

static inline bool is_reserved_builtin_function_name(const char *name) {
    return bsearch(&name, gray_builtin_function_names,
                   (size_t)GRAY_BUILTIN_FUNCTION_NAMES_COUNT,
                   sizeof(const char *), gray_string_pointer_compare) != NULL;
}

/* --- Standard library module names --- */

static const char *const gray_stdlib_module_names[] = {
    "arrays",
    "atomic",
    "binary",
    "channels",
    "chars",
    "crypto",
    "csv",
    "encoding",
    "fmt",
    "http",
    "io",
    "json",
    "maps",
    "math",
    "mem",
    "net",
    "os",
    "path",
    "random",
    "regex",
    "runtime",
    "server",
    "sqlite",
    "strconv",
    "strings",
    "sync",
    "threads",
    "time",
    "uuid",
};

#define GRAY_STDLIB_MODULE_NAMES_COUNT \
    ((int)(sizeof(gray_stdlib_module_names) / sizeof(gray_stdlib_module_names[0])))

static inline bool is_stdlib_module_name(const char *name) {
    return bsearch(&name, gray_stdlib_module_names,
                   (size_t)GRAY_STDLIB_MODULE_NAMES_COUNT,
                   sizeof(const char *), gray_string_pointer_compare) != NULL;
}

/* --- Unified reserved name check (types + builtins + modules) --- */

static inline bool is_reserved_name(const char *name) {
    return is_reserved_type_name(name) ||
           is_reserved_builtin_function_name(name) ||
           is_stdlib_module_name(name);
}

/* --- Reserved stdlib struct names (map to internal C types) --- */

static const char *const gray_reserved_stdlib_struct_names[] = {
    "Arena",
    "Builder",
    "Channel",
    "Database",
    "ExecResult",
    "FileInfo",
    "HttpClient",
    "HttpRequest",
    "HttpResponse",
    "HttpServer",
    "HttpStream",
    "Listener",
    "ListenerConfig",
    "Mutex",
    "Router",
    "Socket",
    "SocketConfig",
    "SourceLocation",
    "SpinLock",
    "Thread",
    "UUID",
};

#define GRAY_RESERVED_STDLIB_STRUCT_NAMES_COUNT \
    ((int)(sizeof(gray_reserved_stdlib_struct_names) / sizeof(gray_reserved_stdlib_struct_names[0])))

static inline bool is_reserved_stdlib_struct_name(const char *name) {
    return bsearch(&name, gray_reserved_stdlib_struct_names,
                   (size_t)GRAY_RESERVED_STDLIB_STRUCT_NAMES_COUNT,
                   sizeof(const char *), gray_string_pointer_compare) != NULL;
}

#endif /* GRAY_RESERVED_H */
