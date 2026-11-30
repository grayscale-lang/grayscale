/*
 * io.c — Implementation of the io stdlib module.
 * Provides file read/write, directory operations, globbing, and recursive
 * directory walking.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 *
 * Contributors:
 *  - @SAY-5
 */

#ifdef __APPLE__
#define _DARWIN_C_SOURCE  /* mkdtemp */
#else
#define _DEFAULT_SOURCE   /* mkdtemp */
#endif

#include "io.h"
#include "../runtime/platform_rt.h"
#include "utf8.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#if GRAY_RUNTIME_WINDOWS
#include "../runtime/win32.h"
#else
#include <glob.h>
#include <locale.h>
#include <pthread.h>
#if defined(__APPLE__) && !defined(__clang__)
#include <xlocale.h> /* GCC's <locale.h> does not declare locale_t on macOS */
#endif
#endif

#define GRAY_IO_PATH_BUFFER_SIZE          4096
#define GRAY_IO_READ_BUFFER_SIZE          4096
#define GRAY_IO_COPY_BUFFER_SIZE          8192
#define GRAY_IO_DIRECTORY_MODE          0755
#define GRAY_IO_FILE_MODE         0644
#define GRAY_IO_WALK_INITIAL_CAP  32
#define GRAY_IO_MAX_TEMPORARY_PATHS    256
#if !GRAY_RUNTIME_WINDOWS
#define GRAY_IO_TEMP_TEMPLATE     "/tmp/gray_XXXXXX"
#endif

#if GRAY_RUNTIME_WINDOWS
/* ---- glob(3) for Windows ----
 *
 * Windows has no glob(3), but MinGW does provide dirent, so the subset the
 * standard library actually exposes is a directory walk plus a matcher:
 * wildcards in the final path component, matched case-insensitively the way
 * NTFS callers expect. Wildcards in directory components are not supported.
 */
#include <ctype.h>

#define GLOB_NOSORT  0
#define GLOB_NOMATCH 3

typedef struct {
    size_t gl_pathc;
    char **gl_pathv;
} glob_t;

/* The byte length of the character at text, which is not the terminating NUL. */
static int gray_glob_character_length(const char *text) {
    size_t available = 0;
    while (available < 4 && text[available]) available++;
    int32_t codepoint;
    return gray_utf8_decode((const uint8_t *)text, (const uint8_t *)text + available, &codepoint);
}

/* '*' and '?' matching, iterative with backtracking so a pattern like
 * "*a*b" cannot blow the stack on a long name. '?' matches one character,
 * which may be several bytes. */
static bool gray_glob_match(const char *pattern, const char *name) {
    const char *star = NULL;
    const char *retry = name;
    while (*name) {
        if (*pattern == '?') {
            pattern++;
            name += gray_glob_character_length(name);
        } else if (tolower((unsigned char)*pattern) == tolower((unsigned char)*name)) {
            pattern++;
            name++;
        } else if (*pattern == '*') {
            star = pattern++;
            retry = name;
        } else if (star) {
            pattern = star + 1;
            retry += gray_glob_character_length(retry);
            name = retry;
        } else {
            return false;
        }
    }
    while (*pattern == '*') pattern++;
    return *pattern == '\0';
}

static int glob(const char *pattern, int flags, void *errfn, glob_t *glob_result) {
    (void)flags;
    (void)errfn;
    glob_result->gl_pathc = 0;
    glob_result->gl_pathv = NULL;

    /* Split off the final component; everything before it is a literal directory. */
    const char *separator = NULL;
    for (const char *cursor = pattern; *cursor; cursor++) {
        if (*cursor == '/' || *cursor == '\\') separator = cursor;
    }

    char directory_buffer[GRAY_IO_PATH_BUFFER_SIZE];
    const char *leaf;
    if (separator) {
        size_t directory_length = (size_t)(separator - pattern);
        if (directory_length >= sizeof(directory_buffer)) return GLOB_NOMATCH;
        memcpy(directory_buffer, pattern, directory_length);
        directory_buffer[directory_length] = '\0';
        if (directory_length == 0) {
            directory_buffer[0] = *separator;
            directory_buffer[1] = '\0';
        }
        leaf = separator + 1;
    } else {
        directory_buffer[0] = '.';
        directory_buffer[1] = '\0';
        leaf = pattern;
    }

    DIR *directory_handle = opendir(directory_buffer);
    if (!directory_handle) return GLOB_NOMATCH;

    size_t capacity = 0;
    struct dirent *entry;
    while ((entry = readdir(directory_handle)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        if (!gray_glob_match(leaf, entry->d_name)) continue;

        if (glob_result->gl_pathc == capacity) {
            size_t new_capacity = capacity ? capacity * 2 : 16;
            char **grown = realloc(glob_result->gl_pathv, new_capacity * sizeof(char *));
            if (!grown) break;
            glob_result->gl_pathv = grown;
            capacity = new_capacity;
        }

        /* Reuse the caller's own prefix verbatim so their separator style is
         * preserved in the results. */
        char full[GRAY_IO_PATH_BUFFER_SIZE];
        if (separator) {
            snprintf(full, sizeof(full), "%.*s%s", (int)(separator - pattern + 1), pattern, entry->d_name);
        } else {
            snprintf(full, sizeof(full), "%s", entry->d_name);
        }
        char *copy = _strdup(full);
        if (!copy) break;
        glob_result->gl_pathv[glob_result->gl_pathc++] = copy;
    }
    closedir(directory_handle);

    return glob_result->gl_pathc > 0 ? 0 : GLOB_NOMATCH;
}

static void globfree(glob_t *glob_result) {
    for (size_t i = 0; i < glob_result->gl_pathc; i++) free(glob_result->gl_pathv[i]);
    free(glob_result->gl_pathv);
    glob_result->gl_pathv = NULL;
    glob_result->gl_pathc = 0;
}
#endif /* GRAY_RUNTIME_WINDOWS */

/* ---- Temp cleanup registry ---- */

static char *temporary_paths[GRAY_IO_MAX_TEMPORARY_PATHS];
static int temporary_path_count = 0;
static bool temp_cleanup_registered = false;

static bool remove_directory_recursive(const char *path); /* forward decl */
static bool is_real_directory(const char *path); /* forward decl */

static void gray_io_temp_cleanup(void) {
    for (int i = 0; i < temporary_path_count; i++) {
        /* A symlink planted at a registered path is unlinked, never followed. */
        if (is_real_directory(temporary_paths[i]))
            remove_directory_recursive(temporary_paths[i]);
        else if (unlink(temporary_paths[i]) != 0 && GRAY_RUNTIME_WINDOWS)
            rmdir(temporary_paths[i]);
        free(temporary_paths[i]);
    }
    temporary_path_count = 0;
}

static void temporary_registry_add(const char *path) {
    if (!temp_cleanup_registered) {
        atexit(gray_io_temp_cleanup);
        temp_cleanup_registered = true;
    }
    if (temporary_path_count < GRAY_IO_MAX_TEMPORARY_PATHS) {
        temporary_paths[temporary_path_count++] = strdup(path);
    }
}

/* ---- Path safety ---- */

/* Reject paths with embedded null bytes. GrayString tracks length, but C
 * functions (fopen, unlink, …) stop at '\0'. An attacker could craft a
 * string whose visible prefix passes checks while the C call opens a
 * different file. */
static void validate_path(GrayString path) {
    if (strlen(path.data) != (size_t)path.len)
        gray_panic_code("P0103", "file path contains an embedded null byte");
}

/* True when `path` exists and is a directory. No path validation. */
static bool io_path_is_directory(const char *path) {
    struct stat file_info;
    return stat(path, &file_info) == 0 && S_ISDIR(file_info.st_mode);
}

/* ---- Existing file operations ---- */

/* Read an already-opened file into a GrayString. Tries seek-based sizing
 * first, falls back to streaming for non-seekable inputs (pipes, /proc,
 * /dev/stdin). Returns {NULL, -1} if the file exceeds INT32_MAX. Caller
 * is responsible for fclose. */
static GrayString gray_io_read_file_impl(GrayArena *arena, FILE *file) {
    long size = -1;
    if (fseek(file, 0, SEEK_END) == 0) {
        size = ftell(file);
        if (size >= 0) (void)fseek(file, 0, SEEK_SET);
    }

    if (size >= 0 && size <= INT32_MAX) {
        char *buffer = gray_arena_alloc_uninitialized(arena, (size_t)size + 1);
        size_t bytes = fread(buffer, 1, (size_t)size, file);
        buffer[bytes] = '\0';
        return (GrayString){ buffer, (int32_t)bytes };
    }
    if (size > INT32_MAX) {
        return (GrayString){ NULL, -1 };
    }

    /* Streaming fallback for non-seekable inputs. */
    clearerr(file);
    size_t capacity = GRAY_IO_READ_BUFFER_SIZE;
    size_t length = 0;
    char *buffer = gray_arena_alloc_uninitialized(arena, capacity);
    for (;;) {
        if (length == capacity) {
            if (capacity > (size_t)INT32_MAX / 2) {
                return (GrayString){ NULL, -1 };
            }
            size_t new_capacity = capacity * 2;
            char *new_buffer = gray_arena_alloc_uninitialized(arena, new_capacity);
            memcpy(new_buffer, buffer, length);
            buffer = new_buffer;
            capacity = new_capacity;
        }
        size_t bytes_read = fread(buffer + length, 1, capacity - length, file);
        if (bytes_read == 0) break;
        length += bytes_read;
    }
    if (length == capacity) {
        char *grow = gray_arena_alloc_uninitialized(arena, length + 1);
        memcpy(grow, buffer, length);
        buffer = grow;
    }
    buffer[length] = '\0';
    return (GrayString){ buffer, (int32_t)length };
}

GrayString gray_io_read_stdin_all(GrayArena *arena) {
    GrayString result = gray_io_read_file_impl(arena, stdin);
    if (result.data == NULL)
        gray_panic_code("P0124", "io.read_stdin_all: input exceeds maximum string length");
    return result;
}

bool gray_io_stdin_at_eof(void) {
    int character = getc(stdin);
    if (character == EOF) return true;
    ungetc(character, stdin);
    return false;
}

GrayArray gray_io_read_stdin_bytes(GrayArena *arena) {
    GrayArray array = gray_array_new(arena, (int32_t)sizeof(uint8_t), 0, GRAY_ELEM_U8);
    uint8_t buffer[GRAY_IO_READ_BUFFER_SIZE];
    size_t bytes_read;
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), stdin)) > 0) {
        for (size_t i = 0; i < bytes_read; i++)
            GRAY_ARRAY_PUSH(arena, &array, &buffer[i]);
    }
    return array;
}

#if GRAY_RUNTIME_WINDOWS
/* Windows has no getline(). Same contract as POSIX getline: grow *line to hold
 * the next line including its newline, NUL-terminate it, and return its length,
 * or -1 at end of file with nothing read. */
static int64_t io_read_line(char **line, size_t *capacity, FILE *file) {
    size_t length = 0;
    int next;
    while ((next = fgetc(file)) != EOF) {
        if (length + 2 > *capacity) {
            size_t grown = *capacity ? *capacity * 2 : 128;
            char *resized = realloc(*line, grown);
            if (!resized) return -1;
            *line = resized;
            *capacity = grown;
        }
        (*line)[length++] = (char)next;
        if (next == '\n') break;
    }
    if (length == 0) return -1;
    (*line)[length] = '\0';
    return (int64_t)length;
}
#else
static int64_t io_read_line(char **line, size_t *capacity, FILE *file) {
    return (int64_t)getline(line, capacity, file);
}
#endif

/* Stream lines from f into arr, stripping a trailing LF and (for CRLF) CR.
 * limit > 0 stops after that many lines; limit <= 0 reads to end of file.
 * Streaming keeps `limit` cheap on large files and avoids the read_file
 * max-string-length panic when the caller only wants the first few lines. */
static void io_stream_lines(GrayArena *arena, FILE *file, int64_t limit, GrayArray *array) {
    char *line = NULL;
    size_t capacity = 0;
    int64_t bytes_read;
    int64_t count = 0;
    while ((limit <= 0 || count < limit) && (bytes_read = io_read_line(&line, &capacity, file)) != -1) {
        size_t length = (size_t)bytes_read;
        if (length > 0 && line[length - 1] == '\n') length--;
        if (length > 0 && line[length - 1] == '\r') length--;
        char *linebuf = gray_arena_alloc_uninitialized(arena, length + 1);
        memcpy(linebuf, line, length);
        linebuf[length] = '\0';
        GrayString line_text = { linebuf, (int32_t)length };
        GRAY_ARRAY_PUSH(arena, array, &line_text);
        count++;
    }
    free(line);
}

bool gray_io_file_exists(GrayString path) {
    validate_path(path);
    return access(path.data, F_OK) == 0;
}

bool gray_io_is_file(GrayString path) {
    validate_path(path);
    struct stat file_info;
    if (stat(path.data, &file_info) != 0) return false;
    return S_ISREG(file_info.st_mode);
}

bool gray_io_is_directory(GrayString path) {
    validate_path(path);
    return io_path_is_directory(path.data);
}

GrayResult_i64 gray_io_file_size_result(GrayArena *arena, GrayString path) {
    validate_path(path);
    struct stat file_info;
    if (stat(path.data, &file_info) != 0)
        return (GrayResult_i64){-1, gray_error_new(arena, gray_errno_code(errno),
            gray_string_format(arena, "cannot stat '%s'", path.data))};
    return (GrayResult_i64){(int64_t)file_info.st_size, NULL};
}

GrayResult_io_stat gray_io_stat_result(GrayArena *arena, GrayString path) {
    validate_path(path);
    GrayResult_io_stat result = {{0, 0, 0, false, false, false}, NULL};
    struct stat file_info;
#if GRAY_RUNTIME_WINDOWS
    int stat_status = stat(path.data, &file_info);
#else
    int stat_status = lstat(path.data, &file_info);
#endif
    if (stat_status != 0) {
        result.v1 = gray_error_new(arena, gray_errno_code(errno),
            gray_string_format(arena, "cannot stat '%s'", path.data));
        return result;
    }
    result.v0.size = (int64_t)file_info.st_size;
    result.v0.mode = (int64_t)(file_info.st_mode & 0777);
    result.v0.mod_time = (int64_t)file_info.st_mtime;
#if GRAY_RUNTIME_WINDOWS
    result.v0.is_symlink = is_link(path.data);
    result.v0.is_dir = !result.v0.is_symlink && S_ISDIR(file_info.st_mode);
    result.v0.is_file = !result.v0.is_symlink && S_ISREG(file_info.st_mode);
#else
    result.v0.is_symlink = S_ISLNK(file_info.st_mode);
    result.v0.is_dir = S_ISDIR(file_info.st_mode);
    result.v0.is_file = S_ISREG(file_info.st_mode);
#endif
    return result;
}

GrayResult_bool gray_io_chmod_result(GrayArena *arena, GrayString path, int64_t mode) {
    validate_path(path);
    GRAY_RESULT_WRAP_BOOL(arena, chmod(path.data, (mode_t)(mode & 07777)) == 0, gray_errno_code(errno),
        gray_string_format(arena, "cannot change permissions of '%s'", path.data));
}

/* Closes a file that was just written. A buffered write only reaches the disk
 * (and can only fail) at fclose, so a failed close counts as a failed write.
 * errno names the failure when this returns false. */
static bool io_close_written(FILE *file, bool wrote_all) {
    int write_errno = errno;
    bool closed = fclose(file) == 0;
    if (!wrote_all) errno = write_errno;
    return wrote_all && closed;
}

bool gray_io_append_file(GrayString path, GrayString content) {
    validate_path(path);
    if (io_path_is_directory(path.data))
        gray_panic_code("P0088", "io.append_file() cannot append to a directory");
    FILE *file = fopen(path.data, "ab");
    if (!file) return false;
    size_t written = fwrite(content.data, 1, (size_t)content.len, file);
    return io_close_written(file, written == (size_t)content.len);
}

bool gray_io_append_bytes(GrayString path, GrayArray data) {
    validate_path(path);
    if (io_path_is_directory(path.data))
        gray_panic_code("P0088", "io.append_bytes() cannot append to a directory");
    FILE *file = fopen(path.data, "ab");
    if (!file) return false;
    size_t written = fwrite(data.data, 1, (size_t)data.len, file);
    return io_close_written(file, written == (size_t)data.len);
}

/* ---- New file operations ---- */

bool gray_io_copy_file(GrayString source, GrayString destination) {
    validate_path(source);
    validate_path(destination);
    if (io_path_is_directory(source.data))
        gray_panic_code("P0089", "io.copy_file() cannot copy a directory; use io.walk() to enumerate files and copy them individually");
    FILE *input_file = fopen(source.data, "rb");
    if (!input_file) return false;
    struct stat input_info, output_info;
    if (fstat(fileno(input_file), &input_info) != 0) { fclose(input_file); return false; }
    int output_descriptor = open(destination.data, O_WRONLY | O_CREAT, input_info.st_mode & 0777);
    if (output_descriptor < 0) { fclose(input_file); return false; }
    if (fstat(output_descriptor, &output_info) != 0) {
        close(output_descriptor); fclose(input_file); return false;
    }
    if (input_info.st_dev == output_info.st_dev && input_info.st_ino == output_info.st_ino) {
        close(output_descriptor); fclose(input_file); errno = EINVAL; return false;
    }
    if (ftruncate(output_descriptor, 0) != 0) { close(output_descriptor); fclose(input_file); return false; }
    FILE *output_file = fdopen(output_descriptor, "wb");
    if (!output_file) { close(output_descriptor); fclose(input_file); return false; }
    char buffer[GRAY_IO_COPY_BUFFER_SIZE];
    size_t bytes_read;
    bool is_valid = true;
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), input_file)) > 0) {
        if (fwrite(buffer, 1, bytes_read, output_file) != bytes_read) { is_valid = false; break; }
    }
    fclose(input_file);
    return io_close_written(output_file, is_valid);
}

bool gray_io_move_file(GrayString source, GrayString destination) {
    validate_path(source);
    validate_path(destination);
    if (rename(source.data, destination.data) == 0) return true;
    if (!gray_io_copy_file(source, destination)) return false;
    unlink(source.data);
    return true;
}

/* ---- Directory operations ---- */

static int compare_entry_names(const void *left, const void *right) {
    return strcmp(((const GrayString *)left)->data, ((const GrayString *)right)->data);
}

/* Read directory entries from an already-opened DIR handle, sorted by name so
 * the order does not depend on the filesystem. Caller is responsible for
 * closedir. */
static GrayArray io_list_directory_from(GrayArena *arena, DIR *directory) {
    GrayArray array = gray_array_new(arena, (int32_t)sizeof(GrayString), 16, GRAY_ELEM_STRING);
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        GrayString name = gray_string_format(arena, "%s", entry->d_name);
        GRAY_ARRAY_PUSH(arena, &array, &name);
    }
    qsort(array.data, (size_t)array.len, sizeof(GrayString), compare_entry_names);
    return array;
}

bool gray_io_make_dir(GrayString path) {
    validate_path(path);
    return gray_runtime_mkdir(path.data, GRAY_IO_DIRECTORY_MODE) == 0;
}

bool gray_io_make_dir_all(GrayString path) {
    validate_path(path);
    if (path.len == 0) return false;
    char buffer[GRAY_IO_PATH_BUFFER_SIZE];
    if ((size_t)path.len >= sizeof(buffer)) return false;
    memcpy(buffer, path.data, (size_t)path.len);
    buffer[path.len] = '\0';
    for (char *cursor = buffer + 1; *cursor; cursor++) {
        if (*cursor == '/' || *cursor == '\\') {
            *cursor = '\0';
            gray_runtime_mkdir(buffer, GRAY_IO_DIRECTORY_MODE);
            *cursor = '/';
        }
    }
    if (gray_runtime_mkdir(buffer, GRAY_IO_DIRECTORY_MODE) == 0) return true;
    if (errno != EEXIST) return false;
    if (io_path_is_directory(buffer)) return true;
    errno = EEXIST;
    return false;
}

bool gray_io_remove_dir(GrayString path) {
    validate_path(path);
    return rmdir(path.data) == 0;
}

/* True only for a real directory: a symlink (or Windows junction) to one is
 * not, so the recursive removal unlinks the link instead of following it. */
static bool is_real_directory(const char *path) {
#if GRAY_RUNTIME_WINDOWS
    DWORD attributes = GetFileAttributesA(path);
    if (attributes == INVALID_FILE_ATTRIBUTES) return false;
    return (attributes & FILE_ATTRIBUTE_DIRECTORY) && !(attributes & FILE_ATTRIBUTE_REPARSE_POINT);
#else
    struct stat file_info;
    return lstat(path, &file_info) == 0 && S_ISDIR(file_info.st_mode);
#endif
}

/* True for a symlink (or Windows junction) at `path`, whatever it points to. */
static bool is_link(const char *path) {
#if GRAY_RUNTIME_WINDOWS
    DWORD attributes = GetFileAttributesA(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT);
#else
    struct stat file_info;
    return lstat(path, &file_info) == 0 && S_ISLNK(file_info.st_mode);
#endif
}

static bool remove_directory_recursive(const char *path) {
    DIR *directory = opendir(path);
    if (!directory) return false;
    struct dirent *entry;
    bool is_valid = true;
    while ((entry = readdir(directory)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        char child[GRAY_IO_PATH_BUFFER_SIZE];
        snprintf(child, sizeof(child), "%s/%s", path, entry->d_name);
        if (is_real_directory(child)) {
            if (!remove_directory_recursive(child)) is_valid = false;
        } else {
            if (unlink(child) != 0 && !(GRAY_RUNTIME_WINDOWS && rmdir(child) == 0)) is_valid = false;
        }
    }
    closedir(directory);
    if (rmdir(path) != 0) is_valid = false;
    return is_valid;
}

bool gray_io_remove_dir_all(GrayString path) {
    validate_path(path);
    if (is_link(path.data))
        return unlink(path.data) == 0 || (GRAY_RUNTIME_WINDOWS && rmdir(path.data) == 0);
    return remove_directory_recursive(path.data);
}

static void walk_recursive(GrayArena *arena, const char *base, const char *relative_path, GrayArray *output) {
    char full[GRAY_IO_PATH_BUFFER_SIZE];
    if (relative_path[0] == '\0') {
        snprintf(full, sizeof(full), "%s", base);
    } else {
        snprintf(full, sizeof(full), "%s/%s", base, relative_path);
    }
    DIR *directory = opendir(full);
    if (!directory) return;
    GrayArray names = io_list_directory_from(arena, directory);
    closedir(directory);
    for (int32_t index = 0; index < names.len; index++) {
        GrayString name = GRAY_ARRAY_GET(names, GrayString, index);
        GrayString child_rel;
        if (relative_path[0] == '\0') {
            child_rel = gray_string_format(arena, "%s", name.data);
        } else {
            child_rel = gray_string_format(arena, "%s/%s", relative_path, name.data);
        }
        GRAY_ARRAY_PUSH(arena, output, &child_rel);
        char child_full[GRAY_IO_PATH_BUFFER_SIZE + sizeof(((struct dirent *)0)->d_name)];
        snprintf(child_full, sizeof(child_full), "%s/%s", full, name.data);
        if (is_real_directory(child_full)) {
            walk_recursive(arena, base, child_rel.data, output);
        }
    }
}

GrayArray gray_io_walk(GrayArena *arena, GrayString path) {
    validate_path(path);
    GrayArray array = gray_array_new(arena, (int32_t)sizeof(GrayString), GRAY_IO_WALK_INITIAL_CAP, GRAY_ELEM_STRING);
    walk_recursive(arena, path.data, "", &array);
    return array;
}

/* ---- Tuple-returning (fallible) versions ---- */

/* When `path` is a directory, stores the "cannot <verb> ... is a directory"
 * error in `*error` and returns true. */
static bool io_set_directory_error(GrayArena *arena, GrayString path, const char *verb, GrayError **error) {
    if (!io_path_is_directory(path.data)) return false;
    *error = gray_error_new(arena, GRAY_ERR_InvalidInput,
        gray_string_format(arena, "cannot %s '%s': is a directory", verb, path.data));
    return true;
}

GrayResult_string gray_io_read_file_result(GrayArena *arena, GrayString path) {
    validate_path(path);
    GrayResult_string result;
    if (io_set_directory_error(arena, path, "read", &result.v1)) {
        result.v0 = gray_string_lit("");
        return result;
    }
    FILE *file = fopen(path.data, "rb");
    if (!file) {
        result.v0 = gray_string_lit("");
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot read '%s'", path.data));
        return result;
    }
    GrayString content = gray_io_read_file_impl(arena, file);
    fclose(file);
    if (content.data == NULL) {
        result.v0 = gray_string_lit("");
        result.v1 = gray_error_new(arena, GRAY_ERR_OutOfRange, gray_string_format(arena,
            "cannot read '%s': file exceeds maximum string length", path.data));
        return result;
    }
    result.v0 = content;
    result.v1 = NULL;
    return result;
}

GrayResult_bool gray_io_write_file_result(GrayArena *arena, GrayString path, GrayString content) {
    validate_path(path);
    GrayResult_bool result;
    if (io_set_directory_error(arena, path, "write", &result.v1)) {
        result.v0 = false;
        return result;
    }
    FILE *file = fopen(path.data, "wb");
    if (!file) {
        result.v0 = false;
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot write '%s'", path.data));
        return result;
    }
    size_t written = fwrite(content.data, 1, (size_t)content.len, file);
    if (!io_close_written(file, written == (size_t)content.len)) {
        result.v0 = false;
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot write '%s'", path.data));
        return result;
    }
    result.v0 = true;
    result.v1 = NULL;
    return result;
}

GrayResult_bool gray_io_delete_file_result(GrayArena *arena, GrayString path) {
    validate_path(path);
    GrayResult_bool result;
    if (io_path_is_directory(path.data)) {
        result.v0 = false;
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_format(arena,
            "cannot delete '%s': is a directory; use io.remove_dir() for directories", path.data));
        return result;
    }
    GRAY_RESULT_WRAP_BOOL(arena, unlink(path.data) == 0, gray_errno_code(errno),
        gray_string_format(arena, "cannot delete '%s'", path.data));
}

GrayResult_bool gray_io_append_file_result(GrayArena *arena, GrayString path, GrayString content) {
    GrayResult_bool result;
    if (io_set_directory_error(arena, path, "append to", &result.v1)) {
        result.v0 = false;
        return result;
    }
    GRAY_RESULT_WRAP_BOOL(arena, gray_io_append_file(path, content), gray_errno_code(errno),
        gray_string_format(arena, "cannot append to '%s'", path.data));
}

GrayResult_bool gray_io_copy_file_result(GrayArena *arena, GrayString source, GrayString destination) {
    GrayResult_bool result;
    if (io_set_directory_error(arena, source, "copy", &result.v1)) {
        result.v0 = false;
        return result;
    }
    GRAY_RESULT_WRAP_BOOL(arena, gray_io_copy_file(source, destination), gray_errno_code(errno),
        gray_string_format(arena, "cannot copy '%s' to '%s'", source.data, destination.data));
}

GrayResult_bool gray_io_move_file_result(GrayArena *arena, GrayString source, GrayString destination) {
    GRAY_RESULT_WRAP_BOOL(arena, gray_io_move_file(source, destination), gray_errno_code(errno),
        gray_string_format(arena, "cannot move '%s' to '%s'", source.data, destination.data));
}

GrayResult_array gray_io_list_dir_result(GrayArena *arena, GrayString path) {
    validate_path(path);
    GrayResult_array result;
    DIR *directory = opendir(path.data);
    if (!directory) {
        result.v0 = gray_array_new(arena, (int32_t)sizeof(GrayString), 0, GRAY_ELEM_STRING);
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot list directory '%s'", path.data));
        return result;
    }
    result.v0 = io_list_directory_from(arena, directory);
    closedir(directory);
    result.v1 = NULL;
    return result;
}

GrayResult_bool gray_io_make_dir_result(GrayArena *arena, GrayString path) {
    GRAY_RESULT_WRAP_BOOL(arena, gray_io_make_dir(path), gray_errno_code(errno),
        gray_string_format(arena, "cannot create directory '%s'", path.data));
}

GrayResult_bool gray_io_make_dir_all_result(GrayArena *arena, GrayString path) {
    GRAY_RESULT_WRAP_BOOL(arena, gray_io_make_dir_all(path), gray_errno_code(errno),
        gray_string_format(arena, "cannot create directories '%s'", path.data));
}

GrayResult_bool gray_io_remove_dir_result(GrayArena *arena, GrayString path) {
    GRAY_RESULT_WRAP_BOOL(arena, gray_io_remove_dir(path), gray_errno_code(errno),
        gray_string_format(arena, "cannot remove directory '%s'", path.data));
}

GrayResult_bool gray_io_remove_dir_all_result(GrayArena *arena, GrayString path) {
    GRAY_RESULT_WRAP_BOOL(arena, gray_io_remove_dir_all(path), gray_errno_code(errno),
        gray_string_format(arena, "cannot recursively remove '%s'", path.data));
}

GrayResult_array gray_io_walk_result(GrayArena *arena, GrayString path) {
    validate_path(path);
    GrayResult_array result;
    if (!io_path_is_directory(path.data)) {
        result.v0 = gray_array_new(arena, (int32_t)sizeof(GrayString), 0, GRAY_ELEM_STRING);
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot walk directory '%s'", path.data));
        return result;
    }
    result.v0 = gray_io_walk(arena, path);
    result.v1 = NULL;
    return result;
}

GrayResult_array gray_io_read_bytes_result(GrayArena *arena, GrayString path) {
    validate_path(path);
    GrayResult_array result;
    if (io_set_directory_error(arena, path, "read", &result.v1)) {
        result.v0 = gray_array_new(arena, (int32_t)sizeof(uint8_t), 0, GRAY_ELEM_U8);
        return result;
    }
    FILE *file = fopen(path.data, "rb");
    if (!file) {
        result.v0 = gray_array_new(arena, (int32_t)sizeof(uint8_t), 0, GRAY_ELEM_U8);
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot read '%s'", path.data));
        return result;
    }
    result.v0 = gray_array_new(arena, (int32_t)sizeof(uint8_t), 0, GRAY_ELEM_U8);
    uint8_t buffer[GRAY_IO_READ_BUFFER_SIZE];
    size_t bytes_read;
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        for (size_t i = 0; i < bytes_read; i++)
            GRAY_ARRAY_PUSH(arena, &result.v0, &buffer[i]);
    }
    fclose(file);
    result.v1 = NULL;
    return result;
}

GrayResult_array gray_io_read_lines_result(GrayArena *arena, GrayString path, int64_t limit) {
    validate_path(path);
    GrayResult_array result;
    result.v0 = gray_array_new(arena, (int32_t)sizeof(GrayString), 16, GRAY_ELEM_STRING);
    if (io_set_directory_error(arena, path, "read", &result.v1)) {
        return result;
    }
    FILE *file = fopen(path.data, "rb");
    if (!file) {
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena,
            "cannot read '%s'", path.data));
        return result;
    }
    io_stream_lines(arena, file, limit, &result.v0);
    fclose(file);
    result.v1 = NULL;
    return result;
}

#if !GRAY_RUNTIME_WINDOWS
/* glob(3) matches '?' and bracket expressions by character in the thread's
 * locale, and the runtime stays in the C locale, where a character is a byte.
 * Globbing runs in a UTF-8 locale, so a character is a codepoint; NULL when the
 * system has none. */
static locale_t io_glob_locale;
static pthread_once_t io_glob_locale_once = PTHREAD_ONCE_INIT;

static void io_create_glob_locale(void) {
    io_glob_locale = newlocale(LC_CTYPE_MASK, "C.UTF-8", (locale_t)0);
    if (!io_glob_locale) io_glob_locale = newlocale(LC_CTYPE_MASK, "en_US.UTF-8", (locale_t)0);
}
#endif

GrayResult_array gray_io_glob_result(GrayArena *arena, GrayString pattern) {
    validate_path(pattern);
    GrayResult_array result;
    glob_t glob_result;
#if !GRAY_RUNTIME_WINDOWS
    pthread_once(&io_glob_locale_once, io_create_glob_locale);
    locale_t previous_locale = io_glob_locale ? uselocale(io_glob_locale) : (locale_t)0;
#endif
    int result_code = glob(pattern.data, GLOB_NOSORT, NULL, &glob_result);
#if !GRAY_RUNTIME_WINDOWS
    if (io_glob_locale) uselocale(previous_locale);
#endif
    if (result_code != 0 && result_code != GLOB_NOMATCH) {
        result.v0 = gray_array_new(arena, (int32_t)sizeof(GrayString), 0, GRAY_ELEM_STRING);
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_format(arena,
            "glob pattern failed: '%s'", pattern.data));
        return result;
    }
    result.v0 = gray_array_new(arena, (int32_t)sizeof(GrayString), (int32_t)glob_result.gl_pathc, GRAY_ELEM_STRING);
    for (size_t i = 0; i < glob_result.gl_pathc; i++) {
        GrayString entry = gray_string_format(arena, "%s", glob_result.gl_pathv[i]);
        GRAY_ARRAY_PUSH(arena, &result.v0, &entry);
    }
    globfree(&glob_result);
    result.v1 = NULL;
    return result;
}

GrayResult_bool gray_io_write_bytes_result(GrayArena *arena, GrayString path, GrayArray data) {
    validate_path(path);
    GrayResult_bool result;
    if (io_set_directory_error(arena, path, "write", &result.v1)) {
        result.v0 = false;
        return result;
    }
    FILE *file = fopen(path.data, "wb");
    if (!file) {
        result.v0 = false;
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot write '%s'", path.data));
        return result;
    }
    size_t written = fwrite(data.data, 1, (size_t)data.len, file);
    if (!io_close_written(file, written == (size_t)data.len)) {
        result.v0 = false;
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot write '%s'", path.data));
        return result;
    }
    result.v0 = true;
    result.v1 = NULL;
    return result;
}

GrayResult_bool gray_io_append_bytes_result(GrayArena *arena, GrayString path, GrayArray data) {
    validate_path(path);
    GrayResult_bool result;
    if (io_set_directory_error(arena, path, "append to", &result.v1)) {
        result.v0 = false;
        return result;
    }
    GRAY_RESULT_WRAP_BOOL(arena, gray_io_append_bytes(path, data), gray_errno_code(errno),
        gray_string_format(arena, "cannot append to '%s'", path.data));
}

GrayResult_string gray_io_temp_file_result(GrayArena *arena) {
    GrayResult_string result;
#if GRAY_RUNTIME_WINDOWS
    char temporary[MAX_PATH];
    if (!GetTempPathA(sizeof(temporary), temporary)) {
        result.v0 = gray_string_lit("");
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot create temporary file"));
        return result;
    }
    char path[MAX_PATH];
    if (!GetTempFileNameA(temporary, "gray", 0, path)) {
        result.v0 = gray_string_lit("");
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot create temporary file"));
        return result;
    }
    temporary_registry_add(path);
    result.v0 = gray_string_new(arena, path, (int32_t)strlen(path));
#else
    char template_buffer[] = GRAY_IO_TEMP_TEMPLATE;
    int file_descriptor = mkstemp(template_buffer);
    if (file_descriptor < 0) {
        result.v0 = gray_string_lit("");
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot create temporary file"));
        return result;
    }
    close(file_descriptor);
    temporary_registry_add(template_buffer);
    result.v0 = gray_string_new(arena, template_buffer, (int32_t)strlen(template_buffer));
#endif
    result.v1 = NULL;
    return result;
}

GrayResult_string gray_io_temp_dir_result(GrayArena *arena) {
    GrayResult_string result;
#if GRAY_RUNTIME_WINDOWS
    char temporary[MAX_PATH];
    if (!GetTempPathA(sizeof(temporary), temporary)) {
        result.v0 = gray_string_lit("");
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot create temporary directory"));
        return result;
    }
    char path[MAX_PATH];
    if (!GetTempFileNameA(temporary, "gray", 0, path)) {
        result.v0 = gray_string_lit("");
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot create temporary directory"));
        return result;
    }
    DeleteFileA(path);
    if (!CreateDirectoryA(path, NULL)) {
        result.v0 = gray_string_lit("");
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot create temporary directory"));
        return result;
    }
    temporary_registry_add(path);
    result.v0 = gray_string_new(arena, path, (int32_t)strlen(path));
#else
    char template_buffer[] = GRAY_IO_TEMP_TEMPLATE;
    if (!mkdtemp(template_buffer)) {
        result.v0 = gray_string_lit("");
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot create temporary directory"));
        return result;
    }
    temporary_registry_add(template_buffer);
    result.v0 = gray_string_new(arena, template_buffer, (int32_t)strlen(template_buffer));
#endif
    result.v1 = NULL;
    return result;
}
