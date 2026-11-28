/*
 * platform.h — Thin portability layer isolating the OS-specific calls the
 * compiler makes: path manipulation, filesystem queries, executable and temp
 * file location, console capabilities, and child process spawning.
 *
 * The rest of the compiler must not use <unistd.h>, <dirent.h>, <sys/stat.h>,
 * <sys/wait.h>, or platform #ifdefs directly — route through this header so
 * there is exactly one place per concern to port.
 *
 * NOTE: this header deliberately does not include <windows.h>. That header
 * defines ERROR, min, and max as macros, which collide with the compiler's
 * own Severity enum and helpers. Windows headers stay inside platform.c.
 *
 * Author:  Aristomedes (@Aristomedes)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAYC_PLATFORM_H
#define GRAYC_PLATFORM_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

#ifdef _WIN32
#define GRAY_OS_WINDOWS   1
#define GRAY_PATH_SEPARATOR     '\\'
#define GRAY_PATH_SEPARATOR_STRING "\\"
#define GRAY_EXECUTABLE_SUFFIX   ".exe"
#define GRAY_NULL_DEVICE  "NUL"
#else
#define GRAY_OS_WINDOWS   0
#define GRAY_PATH_SEPARATOR     '/'
#define GRAY_PATH_SEPARATOR_STRING "/"
#define GRAY_EXECUTABLE_SUFFIX   ""
#define GRAY_NULL_DEVICE  "/dev/null"
#endif

/* --- Console --- */

/* Opt the console into interpreting ANSI escape sequences. No-op off Windows,
 * and on Windows consoles that refuse (output redirected to a file, or a
 * pre-Windows-10 console). Safe to call more than once. */
void gray_enable_virtual_terminal_mode(void);

/* True when the stream is an interactive terminal, i.e. color is worth
 * emitting. Check the stream you are actually writing to — redirecting one
 * without the other is routine. */
bool gray_stdout_is_terminal(void);
bool gray_stderr_is_terminal(void);

/* --- Paths ---
 *
 * All path helpers are separator-agnostic: '/' is a separator everywhere, and
 * '\\' is additionally a separator on Windows. Paths the compiler *builds* use
 * GRAY_PATH_SEPARATOR, but paths it *reads* may mix both. */

bool gray_is_path_separator(char character);

/* Final component of a path. Returns a pointer into `path`, never NULL, and
 * never the empty string unless `path` itself is empty. */
const char *gray_path_basename(const char *path);

/* Last separator in a mutable path, or NULL. Truncating there yields the
 * parent directory. */
char *gray_path_last_separator(char *path);

/* True when `path` has no parent to walk up to: "/" on POSIX, and additionally
 * "C:", "C:\\", "C:/", or a bare UNC share root on Windows. Guards
 * parent-directory walks against looping forever at a drive root. */
bool gray_path_is_root(const char *path);

/* Join `a` and `b` with exactly one GRAY_PATH_SEPARATOR between them, collapsing a
 * trailing separator on `a` and a leading one on `b`. Returns the length that
 * would have been written (snprintf semantics), so >= n means truncation. */
int gray_path_join(char *destination, size_t destination_size, const char *base, const char *tail);

/* True for a path that does not depend on the current directory: "/..." on
 * POSIX, plus "C:\...", "C:/...", and "\\server\share" on Windows. */
bool gray_path_is_absolute(const char *path);

/* Canonicalize `path` into a freshly malloc'd string the caller frees, or NULL
 * on failure. Resolves symlinks on POSIX; on Windows resolves "." and ".." and
 * makes the path absolute, but does not resolve symlinks or reparse points. */
char *gray_realpath(const char *path);

/* gray_realpath() into a caller-supplied buffer. Returns false if the path
 * cannot be resolved or does not fit. */
bool gray_realpath_into(const char *path, char *resolved_buffer, size_t resolved_buffer_size);

/* Compare two paths for equality, honoring the filesystem's case sensitivity
 * and separator conventions. Use instead of strcmp() on canonicalized paths. */
bool gray_path_equal(const char *left, const char *right);

/* --- Filesystem --- */

bool gray_file_readable(const char *path);
bool gray_is_file(const char *path);
bool gray_is_directory(const char *path);
/* True when the entry at `path` is itself a symlink (on Windows, any reparse
 * point), whether or not its target exists. */
bool gray_is_symlink(const char *path);
bool gray_remove_file(const char *path);
bool gray_getcwd(char *directory_buffer, size_t directory_buffer_size);

/* Write `length` bytes to `path`, truncating it, creating it 0644 if absent.
 * Binary mode: bytes land on disk exactly as given on every platform. */
bool gray_write_file_mode(const char *path, const void *data, size_t length);

/* Read a whole file into a malloc'd NUL-terminated buffer, or NULL on failure.
 * Handles non-seekable inputs (pipes, FIFOs, /dev/stdin) that a stat-then-read
 * cannot. `report` prints why the file could not be opened; a caller that says
 * so itself passes false. `length` receives the byte count, which a NUL byte in
 * the file makes larger than strlen. The caller frees the result. */
char *gray_read_file(const char *path, bool report, size_t *length);

/* --- Directory scanning --- */

/* Callback invoked for each entry in a directory. `name` is the bare filename
 * (not the full path), excluding "." and "..". Return true to continue
 * iteration, false to stop early. */
typedef bool (*gray_directory_visitor)(const char *name, void *context);

/* Iterate over entries in `directory_path`, calling `visit` for each one (excluding
 * "." and ".."). Returns true on success, false if the directory cannot be
 * opened. */
bool gray_scandir(const char *directory_path, gray_directory_visitor visit, void *context);

/* --- Self and temp locations --- */

/* Directory containing the running executable, without a trailing separator.
 * Returns a pointer to a static buffer, or NULL if it cannot be determined.
 * `argv0` is used only as a last-resort fallback. */
const char *gray_self_directory(const char *argv0);

/* System temp directory, without a trailing separator. Never NULL. */
const char *gray_temporary_directory(void);

/* Writes into `destination` a directory only the current user can write, for
 * files later builds trust. False if it cannot be created or is not private to
 * this user (another user owns it, it is a symlink, or others can write it). */
bool gray_private_cache_directory(char *destination, size_t destination_size);

/* Build a collision-resistant path in the private per-user temp directory of
 * the form <dir>/<prefix><pid>-<n><suffix>. Does not create the file. snprintf
 * semantics: >= n means truncation; -1 means the private directory is unusable. */
int gray_temporary_path(char *destination, size_t destination_size, const char *prefix, const char *suffix);

/* Open an anonymous read/write temp file that is removed when closed. */
FILE *gray_tmpfile(void);

/* --- Process spawning ---
 *
 * All three take a NULL-terminated argv (argv[0] is the program) and wait for
 * the child. They return the child's exit code, or -1 if it could not be
 * spawned. No shell is involved, so arguments containing spaces need no
 * quoting and cannot be reinterpreted as shell syntax. */

/* Resolve argv[0] against PATH. */
int gray_spawn_path(const char *const *argv);

/* Use argv[0] verbatim as a filesystem path — no PATH search. When the child
 * dies from a signal, the return value is 128 + the signal number and
 * *termination_signal is set to the signal (0 otherwise; always 0 on Windows). */
int gray_spawn_exact(const char *const *argv, int *termination_signal);

/* Set an environment variable that child processes spawned afterwards inherit. */
void gray_set_environment(const char *name, const char *value);

/* Human-readable name of a signal number. Windows has no strsignal(), so it
 * returns a fixed string there. */
const char *gray_signal_name(int signal_number);

/* Like gray_spawn_path, but with the child's stdout and stderr discarded. */
int gray_spawn_quiet(const char *const *argv);

/* Like gray_spawn_path, but the child's stdout is redirected into `capture`
 * (left positioned for the caller to rewind and read) and its stderr is
 * discarded. Returns -1 if the redirection itself could not be set up. */
int gray_spawn_capture_stdout(const char *const *argv, FILE *capture);

/* Like gray_spawn_capture_stdout, but captures the child's stderr into
 * `capture` instead and discards stdout — for probing a compiler's own
 * diagnostic text (e.g. "undeclared identifier") rather than a dump it
 * writes to stdout. */
int gray_spawn_capture_stderr(const char *const *argv, FILE *capture);

/* Starts the child like gray_spawn_capture_stderr but does not wait: `*process`
 * is the handle to give gray_spawn_wait. Returns -1 if it could not be started.
 * Start every child before the next call that redirects stderr. */
int gray_spawn_capture_stderr_start(const char *const *argv, FILE *capture, intptr_t *process);

/* Waits for a child started by gray_spawn_capture_stderr_start and returns its
 * exit code, or -1 if it cannot be waited for. */
int gray_spawn_wait(intptr_t process);

/* The number of logical CPUs available to this process; 1 when unknown. */
int gray_cpu_count(void);

/* --- Toolchain discovery --- */

/* Look up a command on PATH the way the OS loader will, without spawning it.
 * True when `name` is an executable file, either directly (it contains a path
 * separator) or in some PATH directory. On Windows a ".exe" suffix is tried
 * too. Used to pick a C compiler without paying a `<cc> --version` spawn on
 * every compile. */
bool gray_command_on_path(const char *name);

/* Windows only: probe well-known MinGW/MSYS2/LLVM install locations for a C
 * compiler that is not on PATH. On success returns an absolute path in a
 * static buffer and prepends its bin directory to PATH — the compiler's
 * helper processes (cc1.exe) load their DLLs via PATH from beside the driver,
 * so the absolute path alone is not enough. Returns NULL when nothing is
 * found, and always NULL on POSIX. */
const char *gray_find_c_compiler_fallback(void);

/* If the first token of `command` is a filesystem path to an executable, prepend
 * its directory to PATH so the helper processes it spawns can load DLLs that
 * live beside it (cc1.exe resolves its DLLs via PATH). No-op on POSIX, for
 * bare command names, and when the directory already leads PATH. */
void gray_ensure_tool_directory_on_path(const char *command);

#endif
