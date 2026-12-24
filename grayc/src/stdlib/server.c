/*
 * server.c — Implementation of the server stdlib module.
 * HTTP server with routing, path parameters, CORS support, and
 * thread-per-connection concurrency using POSIX sockets.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#include "server.h"
#include "net.h"
#include "../runtime/atomic.h"
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include "../runtime/net_rt.h"
#include <pthread.h>
#include <time.h>
#include <errno.h>

#define GRAY_SERVER_BUFFER_SIZE          65536
#define GRAY_SERVER_REQUEST_ARENA     (64 * 1024)
#define GRAY_SERVER_CORS_BUFFER_SIZE          512
#define GRAY_SERVER_ALLOW_BUFFER_SIZE         256
#define GRAY_ROUTER_INITIAL_CAPACITY       16
#define GRAY_HTTP_METHOD_BUFFER_SIZE          16
#define GRAY_HTTP_PATH_BUFFER_SIZE_SERVER     2048
#define GRAY_SERVER_DRAIN_TIMEOUT_MILLISECONDS 1000
#define GRAY_SERVER_READ_BLOCK 8192

static const char *http_reason_phrase(int status) {
    switch (status) {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 301: return "Moved Permanently";
        case 302: return "Found";
        case 303: return "See Other";
        case 304: return "Not Modified";
        case 307: return "Temporary Redirect";
        case 308: return "Permanent Redirect";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 410: return "Gone";
        case 422: return "Unprocessable Entity";
        case 429: return "Too Many Requests";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 502: return "Bad Gateway";
        case 503: return "Service Unavailable";
        default:  return "Unknown";
    }
}

/* Global arena for server allocations */
static GrayArena *server_arena = NULL;

static GrayArena *get_server_arena(void) {
    if (!server_arena) {
        server_arena = gray_arena_create(GRAY_DEFAULT_ARENA_SIZE);
    }
    return server_arena;
}

/* realloc that panics instead of returning NULL; a NULL pointer allocates. */
static void *router_reallocate(void *pointer, size_t size) {
    void *resized = realloc(pointer, size);
    if (!resized) gray_panic_code("P0178", "server: out of memory allocating router storage");
    return resized;
}

GrayRouter gray_server_router(void) {
    GrayRouter router;
    router.count = 0;
    router.capacity = GRAY_ROUTER_INITIAL_CAPACITY;
    router.routes = router_reallocate(NULL, sizeof(GrayRoute) * router.capacity);
    router.cors_origin = NULL;
    router.middlewares = NULL;
    router.middleware_count = 0;
    router.middleware_capacity = 0;
    return router;
}

void gray_server_route(GrayRouter *router, GrayString method, GrayString pattern,
                     GrayHttpResponse (*handler)(GrayRequest)) {
    if (router->count >= router->capacity) {
        router->capacity *= 2;
        router->routes = router_reallocate(router->routes, sizeof(GrayRoute) * router->capacity);
    }
    GrayRoute *route = &router->routes[router->count++];

    /* Null-terminate method and pattern */
    GrayArena *arena = get_server_arena();
    char *method_copy = gray_arena_alloc_uninitialized(arena,method.len + 1);
    memcpy(method_copy, method.data, method.len);
    method_copy[method.len] = '\0';
    route->method = method_copy;

    char *pattern_copy = gray_arena_alloc_uninitialized(arena,pattern.len + 1);
    memcpy(pattern_copy, pattern.data, pattern.len);
    pattern_copy[pattern.len] = '\0';
    route->pattern = pattern_copy;

    route->handler = handler;
}

void gray_server_cors(GrayRouter *router, GrayString origin) {
    for (int32_t i = 0; i < origin.len; i++) {
        if (origin.data[i] == '\r' || origin.data[i] == '\n') {
            gray_panic_code("P0101", "server.cors: origin contains CR or LF — HTTP header injection is not allowed");
        }
    }
    GrayArena *arena = get_server_arena();
    char *origin_copy = gray_arena_alloc_uninitialized(arena,origin.len + 1);
    memcpy(origin_copy, origin.data, origin.len);
    origin_copy[origin.len] = '\0';
    router->cors_origin = origin_copy;
}

void gray_server_add_middleware(GrayRouter *router, GrayMiddleware middleware) {
    if (router->middleware_count >= router->middleware_capacity) {
        router->middleware_capacity = router->middleware_capacity == 0 ? 8 : router->middleware_capacity * 2;
        router->middlewares = router_reallocate(router->middlewares, sizeof(GrayMiddleware) * router->middleware_capacity);
    }
    router->middlewares[router->middleware_count++] = middleware;
}

/* The byte the two hex digits after a '%' name, or -1 if they are not two hex
 * digits within the text. */
static int escaped_byte(const char *percent, const char *end) {
    if (end - percent < 3) return -1;
    int value = 0;
    for (int i = 1; i <= 2; i++) {
        char digit = percent[i];
        if (digit >= '0' && digit <= '9') value = value * 16 + (digit - '0');
        else if (digit >= 'a' && digit <= 'f') value = value * 16 + (digit - 'a' + 10);
        else if (digit >= 'A' && digit <= 'F') value = value * 16 + (digit - 'A' + 10);
        else return -1;
    }
    return value;
}

/* Percent-decodes `length` bytes of `data` into *decoded. In a query, '+' is
 * also a space. Returns false on a malformed escape. */
static bool percent_decode(GrayArena *arena, const char *data, int32_t length, bool plus_is_space,
                           GrayString *decoded) {
    char *output = gray_arena_alloc_uninitialized(arena, (size_t)length + 1);
    int32_t output_length = 0;
    for (int32_t i = 0; i < length; i++) {
        char character = data[i];
        if (character == '%') {
            int value = escaped_byte(data + i, data + length);
            if (value < 0) return false;
            character = (char)value;
            i += 2;
        } else if (character == '+' && plus_is_space) {
            character = ' ';
        }
        output[output_length++] = character;
    }
    output[output_length] = '\0';
    *decoded = (GrayString){output, output_length};
    return true;
}

/* Check if a route pattern matches a path, extracting params. The path is still
 * encoded, with every escape well formed, so that an escaped '/' stays inside
 * its segment. */
static bool match_route(const char *pattern, const char *path,
                        GrayArena *arena, GrayMap *parameters) {
    const char *pattern_cursor = pattern;
    const char *path_cursor = path;

    while (*pattern_cursor && *path_cursor) {
        if (*pattern_cursor == ':') {
            /* Path parameter — extract name and value */
            pattern_cursor++; /* skip : */
            const char *name_start = pattern_cursor;
            while (*pattern_cursor && *pattern_cursor != '/') pattern_cursor++;
            int32_t name_length = (int32_t)(pattern_cursor - name_start);

            const char *value_start = path_cursor;
            while (*path_cursor && *path_cursor != '/') path_cursor++;
            int32_t value_length = (int32_t)(path_cursor - value_start);

            GrayString key = gray_string_new(arena, name_start, name_length);
            GrayString value;
            if (!percent_decode(arena, value_start, value_length, false, &value)) return false;
            GRAY_MAP_SET(arena, parameters, &key, &value);
        } else {
            char path_character = *path_cursor;
            int consumed = 1;
            if (path_character == '%') {
                int escaped = escaped_byte(path_cursor, path_cursor + strlen(path_cursor));
                /* An escaped '/' is data, never a segment separator. */
                if (escaped < 0 || escaped == '/') return false;
                path_character = (char)escaped;
                consumed = 3;
            }
            if (*pattern_cursor != path_character) return false;
            pattern_cursor++;
            path_cursor += consumed;
        }
    }

    /* Both must be fully consumed (or both at trailing /) */
    if (*pattern_cursor == '\0' && *path_cursor == '\0') return true;
    if (*pattern_cursor == '\0' && *path_cursor == '/' && *(path_cursor+1) == '\0') return true;
    if (*path_cursor == '\0' && *pattern_cursor == '/' && *(pattern_cursor+1) == '\0') return true;
    return false;
}

/* The first route for `method` that matches `path`, or NULL. `parameters` is
 * left holding that route's path parameters only, and none without a match. */
static GrayRoute *find_route(GrayRouter *router, const char *method, const char *path,
                             GrayArena *arena, GrayMap *parameters) {
    for (int i = 0; i < router->count; i++) {
        GrayRoute *route = &router->routes[i];
        if (strcmp(route->method, method) != 0) continue;
        if (match_route(route->pattern, path, arena, parameters)) return route;
        gray_map_clear(parameters, __FILE__, __LINE__);
    }
    return NULL;
}

/* Appends `method` to the comma-separated `list` unless it is already there or
 * does not fit. */
static void add_allowed_method(char *list, size_t size, const char *method) {
    size_t method_length = strlen(method);
    for (const char *entry = list; *entry;) {
        size_t entry_length = strcspn(entry, ",");
        if (entry_length == method_length && memcmp(entry, method, method_length) == 0) return;
        entry += entry_length;
        entry += strspn(entry, ", ");
    }
    size_t used = strlen(list);
    if (used + method_length + 3 > size) return;
    snprintf(list + used, size - used, "%s%s", used ? ", " : "", method);
}

/* Writes the methods `path` accepts into `list`, which is left empty when no
 * route matches the path. */
static void allowed_methods(GrayRouter *router, const char *path, GrayArena *arena, char *list, size_t size) {
    GrayMap unused = gray_map_new_kind(arena, sizeof(GrayString), sizeof(GrayString), 8, GRAY_ELEM_STRING, GRAY_ELEM_STRING);
    bool has_get = false;
    list[0] = '\0';
    for (int i = 0; i < router->count; i++) {
        GrayRoute *route = &router->routes[i];
        if (!match_route(route->pattern, path, arena, &unused)) continue;
        add_allowed_method(list, size, route->method);
        if (strcmp(route->method, "GET") == 0) has_get = true;
    }
    if (!list[0]) return;
    if (has_get) add_allowed_method(list, size, "HEAD");
    if (router->cors_origin) add_allowed_method(list, size, "OPTIONS");
}

/* Parse HTTP request from raw data */
static bool parse_request(GrayArena *arena, const char *data, int data_length,
                          GrayRequest *request) {
    if (data_length < 10) return false;

    /* Parse request line: METHOD /path HTTP/1.1 */
    const char *first_space = memchr(data, ' ', data_length);
    if (!first_space) return false;
    request->method = gray_string_new(arena, data, (int32_t)(first_space - data));

    const char *path_start = first_space + 1;
    const char *second_space = memchr(path_start, ' ', data_length - (path_start - data));
    if (!second_space) return false;

    /* Split path and query string */
    const char *qmark = memchr(path_start, '?', second_space - path_start);
    if (qmark) {
        request->path = gray_string_new(arena, path_start, (int32_t)(qmark - path_start));
        /* Parse query params */
        const char *query_string = qmark + 1;
        int32_t query_string_length = (int32_t)(second_space - query_string);
        /* key=value&key2=value2; a parameter with no '=' has an empty value,
         * and the first of a repeated key is kept. One that does not decode is
         * left out. */
        const char *cursor = query_string;
        const char *end_cursor = query_string + query_string_length;
        while (cursor < end_cursor) {
            const char *ampersand = memchr(cursor, '&', end_cursor - cursor);
            if (!ampersand) ampersand = end_cursor;
            const char *equals_sign = memchr(cursor, '=', ampersand - cursor);
            const char *key_end = equals_sign ? equals_sign : ampersand;
            const char *value_start = equals_sign ? equals_sign + 1 : ampersand;

            GrayString key, value;
            if (ampersand > cursor &&
                percent_decode(arena, cursor, (int32_t)(key_end - cursor), true, &key) &&
                percent_decode(arena, value_start, (int32_t)(ampersand - value_start), true, &value) &&
                !gray_map_has(&request->query, &key)) {
                GRAY_MAP_SET(arena, &request->query, &key, &value);
            }

            cursor = ampersand + 1;
        }
    } else {
        request->path = gray_string_new(arena, path_start, (int32_t)(second_space - path_start));
    }

    /* Parse headers */
    const char *header_start = strstr(data, "\r\n");
    const char *body_separator = strstr(data, "\r\n\r\n");
    if (header_start) header_start += 2;

    while (header_start && header_start < body_separator) {
        const char *end_of_line = strstr(header_start, "\r\n");
        if (!end_of_line) break;

        const char *colon = memchr(header_start, ':', end_of_line - header_start);
        if (!colon) return false;
        {
            int32_t key_length = (int32_t)(colon - header_start);
            const char *value_start = colon + 1;
            while (*value_start == ' ' || *value_start == '\t') value_start++;
            int32_t value_length = (int32_t)(end_of_line - value_start);

            GrayString key = gray_string_new(arena, header_start, key_length);
            GrayString value = gray_string_new(arena, value_start, value_length);
            if (!gray_http_record_header(arena, &request->headers, key, value)) return false;
        }
        header_start = end_of_line + 2;
    }

    /* Body */
    if (body_separator) {
        const char *body_start = body_separator + 4;
        int32_t body_length = (int32_t)(data_length - (body_start - data));
        if (body_length > 0) {
            request->body = gray_string_new(arena, body_start, body_length);
        }
    }

    return true;
}

/* Connection handler — runs in its own thread */
typedef struct {
    int client_descriptor;
    GrayRouter *router;
    GrayArena *arena; /* the request's arena */
    const GrayHttpServer *app;
    int64_t *active;
    int64_t read_deadline;
    int64_t write_deadline;
    char *buffer;
} ConnCtx;

static int64_t deadline_after(int64_t duration) {
    int64_t now = (int64_t)(gray_runtime_uptime() * 1000);
    return duration > INT64_MAX - now ? INT64_MAX : now + duration;
}

/* Start one write budget on the first send, after the handler returns.
 * The legacy listener has no write timeout. */
static bool send_all(ConnCtx *ctx, const char *data, size_t length) {
    int fd = ctx->client_descriptor;
    if (!ctx->write_deadline && ctx->app->write_timeout_ms)
        ctx->write_deadline = deadline_after(ctx->app->write_timeout_ms);
    gray_sock_suppress_sigpipe(fd);
    size_t sent = 0;
    while (sent < length) {
        if (ctx->write_deadline && gray_net_wait_until(fd, true, ctx->write_deadline)) return false;
        int written = (int)send(fd, data + sent, (int)(length - sent), GRAY_SEND_FLAGS);
        if (written < 0 && ctx->write_deadline) {
            int error = gray_sock_io_error();
            if (error == EINTR || error == EAGAIN || error == EWOULDBLOCK) continue;
        }
        if (written <= 0) return false;
        sent += (size_t)written;
    }
    return true;
}

static void cleanup_connection(ConnCtx *connection_context) {
    GrayArena *arena = connection_context->arena;
    gray_default_arena = NULL;
    gray_arena_destroy(gray_heap_arena, __FILE__, __LINE__);
    free(gray_heap_arena);
    gray_heap_arena = NULL;
    gray_sock_close(connection_context->client_descriptor);
    free(connection_context->buffer);
    gray_atomic_sub(connection_context->active, 1);
    free(connection_context);
    gray_arena_destroy(arena, __FILE__, __LINE__);
    free(arena);
}

/* A panic while serving a request ends its thread, as does a failure under
 * `gray test`. Nothing has been sent at that point, so the client is told the
 * server failed, and the connection is released. */
static void abandon_connection(void *argument) {
    ConnCtx *connection_context = (ConnCtx *)argument;
    gray_recoverable_thread_release();
    const char *error_text = "HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    send_all(connection_context, error_text, strlen(error_text));
    cleanup_connection(connection_context);
}

/* True for a header the server writes itself, so one in the response's
 * headers map is dropped: a response from http.get() carries the upstream
 * server's framing headers, which would contradict this one's. */
static bool is_framing_header(GrayString key) {
    static const char *const framing[] = {"Content-Length", "Transfer-Encoding", "Connection"};
    for (size_t i = 0; i < sizeof(framing) / sizeof(framing[0]); i++) {
        size_t length = strlen(framing[i]);
        if ((size_t)key.len == length && strncasecmp(key.data, framing[i], length) == 0) return true;
    }
    return false;
}

static bool contains_line_break(GrayString text) {
    return memchr(text.data, '\r', (size_t)text.len) || memchr(text.data, '\n', (size_t)text.len);
}

/* Validate before sending any bytes. Each value gets its own field line. */
static bool format_response_headers(GrayArena *arena, GrayMap *headers, char *buffer, size_t buffer_size) {
    GrayMap normalized = gray_http_headers_copy(arena, headers);
    size_t used = 0;
    buffer[0] = '\0';
    for (int32_t i = 0; i < normalized.order_len; i++) {
        int32_t slot = normalized.order[i];
        GrayString key = *(GrayString *)gray_map_key_at(&normalized, slot);
        GrayArray *values = gray_map_value_at(&normalized, slot);
        if (!gray_http_valid_header(key, *values)) {
            for (int32_t j = 0; j < values->len; j++) {
                if (contains_line_break(key) || contains_line_break(((GrayString *)values->data)[j]))
                    gray_panic_code("P0132", "server: response header contains CR or LF — HTTP header injection is not allowed");
            }
            return false;
        }
        if (is_framing_header(key)) continue;
        for (int32_t j = 0; j < values->len; j++) {
            GrayString value = ((GrayString *)values->data)[j];
            int written = snprintf(buffer + used, buffer_size - used, "%.*s: %.*s\r\n",
                (int)key.len, key.data, (int)value.len, value.data);
            if (written < 0 || (size_t)written >= buffer_size - used) return false;
            used += (size_t)written;
        }
    }
    return true;
}

/* Offset of the blank line that ends the header block, or -1 if it has not
 * arrived yet. */
static int find_header_end(const char *data, int data_length) {
    for (int i = 0; i <= data_length - 4; i++) {
        if (data[i] == '\r' && data[i + 1] == '\n' && data[i + 2] == '\r' && data[i + 3] == '\n') return i;
    }
    return -1;
}

/* The declared Content-Length of the request whose headers fill
 * data[0..header_end), or 0 when it declares none. */
static int64_t declared_content_length(const char *data, int header_end) {
    const char *end = data + header_end + 2;
    if (memchr(data, 0, header_end)) return -1;
    const char *line = memchr(data, '\n', end - data);
    bool seen = false;
    int64_t length = 0;
    while (line && line + 1 < end) {
        const char *start = line + 1;
        line = memchr(start, '\n', end - start);
        if (!line) return -1;
        /* No request transfer decoder. Reject ambiguous framing before waiting for a body. */
        if (line - start >= 18 && !strncasecmp(start, "Transfer-Encoding:", 18)) return -1;
        if (line - start < 15 || strncasecmp(start, "Content-Length:", 15)) continue;
        if (seen) return -1;
        seen = true;
        const char *p = start + 15;
        while (*p == ' ' || *p == '\t') p++;
        if (*p < '0' || *p > '9') return -1;
        while (*p >= '0' && *p <= '9') {
            int digit = *p++ - '0';
            if (length > (INT64_MAX - digit) / 10) return -1;
            length = length * 10 + digit;
        }
        while (*p == ' ' || *p == '\t') p++;
        if (p != line - 1 || *p != '\r') return -1;
    }
    return length;
}

static int64_t monotonic_milliseconds(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

/* Ends the response and discards what the peer is still sending. Closing with
 * unread data resets the connection, which can lose a response already sent. */
static void drain_connection(int client_descriptor, char *buffer, int capacity) {
    shutdown(client_descriptor, GRAY_SHUTDOWN_WRITE);
    int64_t deadline = monotonic_milliseconds() + GRAY_SERVER_DRAIN_TIMEOUT_MILLISECONDS;
    for (int64_t remaining = GRAY_SERVER_DRAIN_TIMEOUT_MILLISECONDS; remaining > 0;
         remaining = deadline - monotonic_milliseconds()) {
        GRAY_SOCK_TIMEOUT_TYPE timeout_value;
        gray_sock_timeout_value((int)remaining, &timeout_value);
        setsockopt(client_descriptor, SOL_SOCKET, SO_RCVTIMEO, gray_sock_timeout_arg(timeout_value), sizeof(timeout_value));
        if (recv(client_descriptor, buffer, capacity, 0) <= 0) return;
    }
}

/* Keep offsets across reallocations. Only the final three bytes of a
 * previous read can start a header delimiter in the next fragment. */
#define RECEIVE_INCOMPLETE (-1)
#define RECEIVE_TOO_LARGE  (-2)

static int64_t receive_request(ConnCtx *ctx) {
    int fd = ctx->client_descriptor;
    int64_t limit = ctx->app->max_request_bytes;
    if (limit > INT32_MAX) limit = INT32_MAX;
    int64_t total = 0, capacity = 0, needed = -1;
    while (total < limit) {
        if (total == capacity) {
            capacity = capacity ? capacity * 2 : GRAY_SERVER_READ_BLOCK;
            if (capacity > limit) capacity = limit;
            char *grown = realloc(ctx->buffer, (size_t)capacity + 1);
            if (!grown) return 0;
            ctx->buffer = grown;
        }
        if (gray_net_wait_until(fd, false, ctx->read_deadline)) return 0;
        int count = (int)recv(fd, ctx->buffer + total, (int)(capacity - total), 0);
        if (count < 0) {
            int error = gray_sock_io_error();
            if (error == EINTR || error == EAGAIN || error == EWOULDBLOCK) continue;
            return 0;
        }
        if (!count) return needed < 0 ? 0 : RECEIVE_INCOMPLETE;
        int scanned = total > 3 ? (int)total - 3 : 0;
        total += count;
        ctx->buffer[total] = 0;
        if (needed < 0) {
            int end = find_header_end(ctx->buffer + scanned, (int)total - scanned);
            if (end < 0) continue;
            end += scanned;
            int64_t body = declared_content_length(ctx->buffer, end);
            int64_t headers = (int64_t)end + 4;
            if (body < 0) return RECEIVE_INCOMPLETE;
            if (body > limit - headers) return RECEIVE_TOO_LARGE;
            needed = headers + (body > 0 ? body : 0);
        }
        if (total >= needed) return total;
    }
    return RECEIVE_TOO_LARGE;
}

/* Reads one request from the connection, runs it and sends the response. */
static void serve_request(ConnCtx *connection_context) {
    GrayArena *arena = connection_context->arena;

    /* Receive request data */
    int64_t bytes_received = receive_request(connection_context);
    char *buffer = connection_context->buffer;
    if (bytes_received == RECEIVE_INCOMPLETE || bytes_received == RECEIVE_TOO_LARGE) {
        const char *error_text = bytes_received == RECEIVE_INCOMPLETE
            ? "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"
            : "HTTP/1.1 413 Payload Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        send_all(connection_context, error_text, strlen(error_text));
        int capacity = connection_context->app->max_request_bytes < GRAY_SERVER_READ_BLOCK
            ? (int)connection_context->app->max_request_bytes : GRAY_SERVER_READ_BLOCK;
        drain_connection(connection_context->client_descriptor, buffer, capacity);
        return;
    }
    if (bytes_received <= 0) return;

    /* Parse request */
    GrayRequest request;
    request.body = (GrayString){"", 0};
    request.query = gray_map_new_kind(arena, sizeof(GrayString), sizeof(GrayString), 8, GRAY_ELEM_STRING, GRAY_ELEM_STRING);
    request.headers = gray_map_new_kind(arena, sizeof(GrayString), sizeof(GrayArray), 16, GRAY_ELEM_STRING, GRAY_ELEM_ARRAY);
    request.params = gray_map_new_kind(arena, sizeof(GrayString), sizeof(GrayString), 8, GRAY_ELEM_STRING, GRAY_ELEM_STRING);

    GrayHttpResponse resp = gray_server_text(arena, 404, gray_string_lit("Not Found"));
    bool is_head = false;

    if (parse_request(arena, buffer, (int)bytes_received, &request)) {
        /* Reject oversized method or path before copying into fixed stack buffers,
         * and a NUL in either: routing compares C strings, which stop there, while
         * middleware and handlers see the full length. */
        /* Routing matches the encoded path; middleware and handlers see it
         * decoded, which must succeed and hold no NUL either. */
        GrayString encoded_path = request.path;
        if (request.method.len >= GRAY_HTTP_METHOD_BUFFER_SIZE || encoded_path.len >= GRAY_HTTP_PATH_BUFFER_SIZE_SERVER ||
            memchr(request.method.data, '\0', request.method.len) || memchr(encoded_path.data, '\0', encoded_path.len) ||
            !percent_decode(arena, encoded_path.data, encoded_path.len, false, &request.path) ||
            memchr(request.path.data, '\0', request.path.len)) {
            const char *error_text = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            send_all(connection_context, error_text, strlen(error_text));
            return;
        }

        /* Find matching route */
        char method_buffer[GRAY_HTTP_METHOD_BUFFER_SIZE], path_buffer[GRAY_HTTP_PATH_BUFFER_SIZE_SERVER];
        memcpy(method_buffer, request.method.data, request.method.len);
        method_buffer[request.method.len] = '\0';
        memcpy(path_buffer, encoded_path.data, encoded_path.len);
        path_buffer[encoded_path.len] = '\0';

        GrayRouter *router = connection_context->router;
        is_head = strcmp(method_buffer, "HEAD") == 0;
        GrayRoute *route = find_route(router, method_buffer, path_buffer, arena, &request.params);
        /* A GET route answers HEAD unless one is registered for HEAD itself. */
        if (!route && is_head) route = find_route(router, "GET", path_buffer, arena, &request.params);
        if (route) {
            resp = route->handler(request);
        } else {
            char allowed[GRAY_SERVER_ALLOW_BUFFER_SIZE];
            allowed_methods(router, path_buffer, arena, allowed, sizeof(allowed));
            if (allowed[0] && router->cors_origin && strcmp(method_buffer, "OPTIONS") == 0) {
                /* A CORS preflight */
                resp = gray_server_text(arena, 204, gray_string_lit(""));
            } else if (allowed[0]) {
                resp = gray_server_text(arena, 405, gray_string_lit("Method Not Allowed"));
                GrayString key = gray_string_lit("Allow");
                GrayString value = gray_string_new(arena, allowed, (int32_t)strlen(allowed));
                gray_http_header_set(arena, &resp.headers, key, value);
            }
        }

        /* Run middleware */
        for (int i = 0; i < connection_context->router->middleware_count; i++) {
            connection_context->router->middlewares[i](&request, &resp);
        }
    } else {
        const char *error = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        send_all(connection_context, error, strlen(error));
        return;
    }

    /* Build HTTP response with optional CORS headers */
    char cors_hdrs[GRAY_SERVER_CORS_BUFFER_SIZE];
    cors_hdrs[0] = '\0';
    if (connection_context->router->cors_origin) {
        snprintf(cors_hdrs, sizeof(cors_hdrs),
            "Access-Control-Allow-Origin: %s\r\n"
            "Access-Control-Allow-Methods: GET, POST, PUT, DELETE, PATCH, OPTIONS\r\n"
            "Access-Control-Allow-Headers: Content-Type, Authorization\r\n",
            connection_context->router->cors_origin);
    }

    char response_headers[GRAY_SERVER_BUFFER_SIZE];
    if (!format_response_headers(arena, &resp.headers, response_headers, sizeof(response_headers))) {
        const char *error = "HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        send_all(connection_context, error, strlen(error));
        return;
    }

    char response_head[GRAY_SERVER_BUFFER_SIZE + GRAY_SERVER_CORS_BUFFER_SIZE + 256];
    int status = (int)resp.status;
    /* A 204 has no body and states no length. */
    char length_header[40] = "";
    if (status != 204)
        snprintf(length_header, sizeof(length_header), "Content-Length: %d\r\n", (int)resp.body.len);
    int head_length = snprintf(response_head, sizeof(response_head),
        "HTTP/1.1 %d %s\r\n"
        "%s"
        "%s"
        "%s"
        "Connection: close\r\n"
        "\r\n",
        status, http_reason_phrase(status),
        response_headers,
        length_header,
        cors_hdrs);

    /* A HEAD response is the headers alone, whatever the body holds. */
    if (send_all(connection_context, response_head, (size_t)head_length) &&
        !is_head && status != 204) {
        send_all(connection_context, resp.body.data, (size_t)resp.body.len);
    }
}

static void *handle_connection(void *argument) {
    ConnCtx *connection_context = (ConnCtx *)argument;
    /* The handler and middleware allocate in this thread's default arena, and
     * a handler's returned response is copied into it; it lives until the
     * response has been sent. */
    connection_context->arena = gray_capped_arena_create(GRAY_SERVER_REQUEST_ARENA); /* 64KB per request */
    gray_default_arena = connection_context->arena;
    /* new() allocates from the thread's heap arena, which this thread does not
     * inherit from main; it lives until the connection is cleaned up. */
    gray_heap_arena = gray_capped_arena_create(GRAY_SERVER_REQUEST_ARENA);

    pthread_cleanup_push(abandon_connection, connection_context);
    gray_recoverable_thread_begin();
    serve_request(connection_context);
    gray_recoverable_thread_release();
    pthread_cleanup_pop(0);
    cleanup_connection(connection_context);
    return NULL;
}

/* Once bound this loop never returns, so workers can share the immutable
 * configuration and counter without sharing capacity with other servers. */
static void serve_connections(GraySocket listener, GrayHttpServer app, GrayRouter *router) {
    int64_t active = 0;
    bool ipv6 = memchr(app.host.data, ':', app.host.len) != NULL;
    printf("Grayscale server listening on %s%.*s%s:%d\n", ipv6 ? "[" : "", app.host.len, app.host.data,
           ipv6 ? "]" : "", (int)gray_member_Listener_port(listener));
    fflush(stdout);
    for (;;) {
        int fd = gray_net_detach(gray_net_accept(gray_default_arena, listener));
        if (fd < 0) continue;
        ConnCtx accepted = {.client_descriptor = fd, .router = router, .app = &app, .active = &active,
                            .read_deadline = deadline_after(app.read_timeout_ms)};
        if (app.write_timeout_ms && !gray_sock_nonblocking(fd)) {
            gray_sock_close(fd);
            continue;
        }
        if (gray_atomic_add(&active, 1) >= app.max_connections) {
            gray_atomic_sub(&active, 1);
            const char *busy = "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            send_all(&accepted, busy, strlen(busy));
            gray_sock_close(fd);
            continue;
        }
        ConnCtx *ctx = malloc(sizeof(*ctx));
        if (ctx) {
            *ctx = accepted;
            pthread_t thread;
            if (pthread_create(&thread, NULL, handle_connection, ctx) == 0) {
                pthread_detach(thread);
                continue;
            }
            free(ctx);
        }
        gray_atomic_sub(&active, 1);
        gray_sock_close(fd);
    }
}

GrayError *gray_server_serve(GrayArena *arena, GrayHttpServer app, GrayRouter *router) {
    if (app.host.len <= 0 || app.host.len >= GRAY_NET_HOST_BUFFER_SIZE ||
        memchr(app.host.data, 0, (size_t)app.host.len) || app.port < 1 || app.port > 65535 ||
        app.read_timeout_ms <= 0 || app.write_timeout_ms <= 0 ||
        app.max_connections <= 0 || app.max_request_bytes <= 0)
        return gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_lit("invalid HTTP server configuration"));
    GrayListenerConfig config = {.host = app.host, .port = app.port, .backlog = GRAY_NET_LISTEN_BACKLOG,
                                 .reuse_address = true, .dual_stack = app.dual_stack};
    GrayResult_socket bound = gray_net_listen_config_result(arena, config);
    if (bound.v1) return bound.v1;
    serve_connections(bound.v0, app, router);
    return NULL;
}

void gray_server_listen_host(int64_t port, GrayString host, GrayRouter *router) {
    GraySocket listener = gray_net_listen(get_server_arena(), port, host);
    if (listener.id == 0) {
        gray_panic_code("P0183", "server.listen: cannot listen on %.*s:%lld: %s",
            (int)host.len, host.data, (long long)port,
            errno == ENOENT ? "the host did not resolve" : strerror(errno));
    }
    GrayHttpServer legacy = {.host = host, .port = port, .read_timeout_ms = GRAY_SERVER_DEFAULT_READ_MS,
                             .max_connections = GRAY_SERVER_DEFAULT_CONNECTIONS,
                             .max_request_bytes = GRAY_SERVER_BUFFER_SIZE - 1};
    serve_connections(listener, legacy, router);
}

void gray_server_listen(int64_t port, GrayRouter *router) {
    gray_server_listen_host(port, gray_string_lit("0.0.0.0"), router);
}

/* Response builders */

static GrayHttpResponse response_with_header(GrayArena *arena, int64_t status, GrayString body,
                                             const char *header_name, GrayString header_value) {
    GrayHttpResponse response;
    response.status = status;
    response.body = body;
    response.headers = gray_map_new_kind(arena, sizeof(GrayString), sizeof(GrayArray), 8, GRAY_ELEM_STRING, GRAY_ELEM_ARRAY);
    GrayString key = gray_string_new(arena, header_name, (int32_t)strlen(header_name));
    gray_http_header_set(arena, &response.headers, key, header_value);
    return response;
}

GrayHttpResponse gray_server_text(GrayArena *arena, int64_t status, GrayString body) {
    return response_with_header(arena, status, body, "Content-Type", gray_string_lit("text/plain"));
}

GrayHttpResponse gray_server_json(GrayArena *arena, int64_t status, GrayString body) {
    return response_with_header(arena, status, body, "Content-Type", gray_string_lit("application/json"));
}

GrayHttpResponse gray_server_html(GrayArena *arena, int64_t status, GrayString body) {
    return response_with_header(arena, status, body, "Content-Type", gray_string_lit("text/html"));
}

GrayHttpResponse gray_server_redirect(GrayArena *arena, int64_t status, GrayString location) {
    return response_with_header(arena, status, gray_string_lit(""), "Location", location);
}

int64_t gray_member_Router_route_count(GrayRouter router) {
    return router.count;
}

int64_t gray_member_Router_middleware_count(GrayRouter router) {
    return router.middleware_count;
}

GrayString gray_member_Router_cors_origin(GrayRouter router) {
    const char *origin = router.cors_origin ? router.cors_origin : "";
    return gray_string_new(gray_default_arena, origin, (int32_t)strlen(origin));
}
