/*
 * http.c — Implementation of the http stdlib module.
 * Minimal HTTP/1.1 client using raw POSIX sockets with support for
 * GET, POST, PUT, DELETE, and custom headers. No TLS.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#include "http.h"
#include "net.h"
#include "../runtime/net_rt.h"
#include <pthread.h>
#include <ctype.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define GRAY_HTTP_DEFAULT_PORT    80
#define GRAY_HTTP_URL_BUFFER_SIZE         4096
#define GRAY_HTTP_HOST_BUFFER_SIZE        256
#define GRAY_HTTP_PATH_BUFFER_SIZE        2048
#define GRAY_HTTP_HEADER_BUFFER_SIZE         4096
#define GRAY_HTTP_READ_SIZE                   8192
#define GRAY_HTTP_MINIMUM_RESPONSE_LENGTH    12


/* True when `text` starts with `prefix`, ignoring ASCII case. */
static bool starts_with_ignore_case(const char *text, const char *prefix) {
    for (; *prefix; text++, prefix++) {
        char text_char = *text, prefix_char = *prefix;
        if (text_char >= 'A' && text_char <= 'Z') text_char = (char)(text_char - 'A' + 'a');
        if (text_char != prefix_char) return false;
    }
    return true;
}

/* Parse a URL into host, port, and path components. Returns NULL on success,
 * otherwise the failure message, with the matching code in *failure_code. The
 * fragment is dropped; a query directly after the authority gets a "/" path. */
static const char *parse_url(const char *url_text, char *host, size_t host_size,
                             int *port, char *path, size_t path_size, int64_t *failure_code) {
    *failure_code = GRAY_ERR_InvalidInput;
    if (!starts_with_ignore_case(url_text, "http://"))
        return "invalid URL: expected http:// scheme";
    const char *cursor = url_text + 7;

    /* The authority ends at the first '/', '?' or '#'. */
    const char *authority_end = cursor + strcspn(cursor, "/?#");

    for (const char *scan_cursor = cursor; scan_cursor < authority_end; scan_cursor++) {
        if (*scan_cursor == '@') return "invalid URL: userinfo is not supported";
    }

    bool ipv6 = *cursor == '[';
    const char *colon = NULL, *host_end = authority_end;
    if (ipv6) {
        cursor++;
        host_end = memchr(cursor, ']', (size_t)(authority_end - cursor));
        if (!host_end) return "invalid URL: missing IPv6 closing bracket";
        if (host_end + 1 < authority_end) {
            colon = host_end + 1;
            if (*colon != ':') return "invalid URL: unexpected text after IPv6 address";
        }
    } else {
        if (strcspn(cursor, "[]") < (size_t)(authority_end - cursor)) return "invalid URL: misplaced bracket";
        colon = memchr(cursor, ':', (size_t)(authority_end - cursor));
        if (colon) host_end = colon;
    }
    size_t host_length = (size_t)(host_end - cursor);
    if (host_length == 0) return "invalid URL: empty host";
    if (host_length >= host_size) return "invalid URL: host is too long";
    memcpy(host, cursor, host_length);
    host[host_length] = '\0';

    if (ipv6) {
        struct in6_addr address;
        gray_net_startup();
        if (inet_pton(AF_INET6, host, &address) != 1) return "invalid URL: malformed IPv6 literal";
    }
    *port = GRAY_HTTP_DEFAULT_PORT;
    if (colon) {
        if (colon + 1 == authority_end) return "invalid URL: empty port";
        long port_value = 0;
        for (const char *digit = colon + 1; digit < authority_end; digit++) {
            if (*digit < '0' || *digit > '9') return "invalid URL: port must be a number from 1 to 65535";
            port_value = port_value * 10 + (*digit - '0');
            if (port_value > 65535) return "invalid URL: port must be a number from 1 to 65535";
        }
        if (port_value < 1) return "invalid URL: port must be a number from 1 to 65535";
        *port = (int)port_value;
    }

    const char *target = authority_end;
    size_t target_length = strcspn(target, "#");
    size_t prefix_length = (*target == '/' || target_length == 0) ? 0 : 1;
    if (target_length == 0) {
        path[0] = '/';
        path[1] = '\0';
        return NULL;
    }
    if (prefix_length + target_length >= path_size) return "invalid URL: path is too long";
    if (prefix_length) path[0] = '/';
    memcpy(path + prefix_length, target, target_length);
    path[prefix_length + target_length] = '\0';
    return NULL;
}

static bool http_ascii_equal_ignore_case(const char *left, int32_t left_length, const char *right) {
    if ((size_t)left_length != strlen(right)) return false;
    for (int32_t i = 0; i < left_length; i++) {
        char left_char = left[i], right_char = right[i];
        if (left_char >= 'A' && left_char <= 'Z') left_char = (char)(left_char - 'A' + 'a');
        if (right_char >= 'A' && right_char <= 'Z') right_char = (char)(right_char - 'A' + 'a');
        if (left_char != right_char) return false;
    }
    return true;
}

static bool header_is_valid(GrayString name, GrayString value);

static GrayString canonical_header(GrayArena *arena, GrayString name) {
    GrayString key = gray_string_new(arena, name.data, name.len);
    char *text = (char *)key.data;
    bool first = true;
    for (int32_t i = 0; i < key.len; i++) {
        char c = text[i];
        if (first && c >= 'a' && c <= 'z') text[i] -= 'a' - 'A';
        if (!first && c >= 'A' && c <= 'Z') text[i] += 'a' - 'A';
        first = c == '-';
    }
    return key;
}

static bool single_header(GrayString key) {
    static const char *const names[] = {
        "Host", "Content-Length", "Content-Type", "Transfer-Encoding", "Location",
        "Authorization", "Proxy-Authorization", "User-Agent", "Referer", "Origin",
        "Date", "Expires", "Last-Modified", "Etag", "Retry-After", "Content-Range",
        "Content-Disposition", "Access-Control-Allow-Origin", "Server", "Age",
        "If-Modified-Since", "If-Unmodified-Since", "If-Range", "Max-Forwards"
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (gray_string_eq(key, gray_string_lit(names[i]))) return true;
    return false;
}

bool gray_http_valid_header(GrayString key, GrayArray values) {
    if (values.len > 1 && single_header(key)) return false;
    for (int32_t j = 0; j < values.len; j++)
        if (!header_is_valid(key, ((GrayString *)values.data)[j])) return false;
    return true;
}

static void append_header(GrayArena *arena, GrayMap *headers, GrayString key, GrayString value) {
    GrayArray *values = gray_map_get(headers, &key);
    if (!values) {
        GrayArray empty = gray_array_new(arena, sizeof(GrayString), 1, GRAY_ELEM_STRING);
        GRAY_MAP_SET(arena, headers, &key, &empty);
        values = gray_map_get(headers, &key);
    }
    gray_array_push(arena, values, &value, __FILE__, __LINE__);
}

bool gray_http_record_header(GrayArena *arena, GrayMap *headers, GrayString name, GrayString value) {
    if (!header_is_valid(name, value)) return false;
    GrayString key = canonical_header(arena, name);
    if (single_header(key) && gray_map_has(headers, &key)) return false;
    append_header(arena, headers, key, value);
    return true;
}

/* Direct map writes can introduce several spellings of the same name.
 * Iterate in insertion order and own the nested values across arena lifetimes. */
GrayMap gray_http_headers_copy(GrayArena *arena, GrayMap *headers) {
    GrayMap copy = gray_map_new_kind(arena, sizeof(GrayString), sizeof(GrayArray), 8, GRAY_ELEM_STRING, GRAY_ELEM_ARRAY);
    for (int32_t i = 0; i < headers->order_len; i++) {
        int32_t slot = headers->order[i];
        if (slot < 0) continue;
        GrayString key = canonical_header(arena, *(GrayString *)gray_map_key_at(headers, slot));
        GrayArray *values = gray_map_value_at(headers, slot);
        for (int32_t j = 0; j < values->len; j++) {
            GrayString v = ((GrayString *)values->data)[j];
            append_header(arena, &copy, key, gray_string_new(arena, v.data, v.len));
        }
    }
    return copy;
}

static bool matches_header(GrayString key, GrayString name) {
    if (key.len != name.len) return false;
    for (int32_t i = 0; i < name.len; i++)
        if (tolower((unsigned char)key.data[i]) != tolower((unsigned char)name.data[i])) return false;
    return true;
}

GrayString gray_http_header_get(GrayArena *arena, GrayMap *headers, GrayString name) {
    (void)arena;
    for (int32_t i = 0; i < headers->order_len; i++) {
        int32_t slot = headers->order[i];
        if (slot < 0 || !matches_header(*(GrayString *)gray_map_key_at(headers, slot), name)) continue;
        GrayArray *values = gray_map_value_at(headers, slot);
        if (values->len) return *(GrayString *)values->data;
    }
    return gray_string_lit("");
}

GrayArray gray_http_header_values(GrayArena *arena, GrayMap *headers, GrayString name) {
    GrayArray result = gray_array_new(arena, sizeof(GrayString), 1, GRAY_ELEM_STRING);
    for (int32_t i = 0; i < headers->order_len; i++) {
        int32_t slot = headers->order[i];
        if (slot < 0 || !matches_header(*(GrayString *)gray_map_key_at(headers, slot), name)) continue;
        GrayArray *values = gray_map_value_at(headers, slot);
        for (int32_t j = 0; j < values->len; j++)
            gray_array_push(arena, &result, &((GrayString *)values->data)[j], __FILE__, __LINE__);
    }
    return result;
}

static void write_header(GrayArena *arena, GrayMap *headers, GrayString name, GrayString value, bool replace) {
    GrayString key = canonical_header(arena, name);
    GrayArray values = replace ? gray_array_new(arena, sizeof(GrayString), 1, GRAY_ELEM_STRING) : gray_http_header_values(arena, headers, name);
    for (int32_t i = 0; i < headers->order_len; i++) {
        int32_t slot = headers->order[i];
        if (slot < 0) continue;
        GrayString old = *(GrayString *)gray_map_key_at(headers, slot);
        if (!gray_string_eq(old, key) && matches_header(old, name))
            gray_map_remove(headers, &old, __FILE__, __LINE__);
    }
    gray_array_push(arena, &values, &value, __FILE__, __LINE__);
    GRAY_MAP_SET(arena, headers, &key, &values);
}

void gray_http_header_add(GrayArena *arena, GrayMap *headers, GrayString name, GrayString value) {
    write_header(arena, headers, name, value, false);
}

void gray_http_header_set(GrayArena *arena, GrayMap *headers, GrayString name, GrayString value) {
    write_header(arena, headers, name, value, true);
}

/* True when the response headers carry Transfer-Encoding: chunked. */
static bool response_is_chunked(GrayMap *headers) {
    for (int32_t i = 0; i < headers->order_len; i++) {
        int32_t slot = headers->order[i];
        if (slot < 0) continue;
        GrayString *key = (GrayString *)gray_map_key_at(headers, slot);
        GrayArray *values = gray_map_value_at(headers, slot);
        GrayString *value = values->len ? values->data : NULL;
        if (!key || !value || !http_ascii_equal_ignore_case(key->data, key->len, "transfer-encoding")) continue;
        for (int32_t start = 0; start + 7 <= value->len; start++) {
            if (http_ascii_equal_ignore_case(value->data + start, 7, "chunked")) return true;
        }
    }
    return false;
}

typedef struct {
    GraySocket sock;
    GrayArena *scratch;
    char *data;
    int32_t total;
    int32_t limit;
    int64_t deadline;
    size_t capacity;
    bool allocation_failed;
    int receive_error;
    bool over_limit;
} ResponseReader;

/* Read through the next LF (count < 0) or count bytes at offset. Keep any
 * lookahead for the next part, and scan each fragment only once. */
static int32_t read_response_part(ResponseReader *reader, int32_t offset, int64_t count) {
    int32_t scan = offset;
    for (;;) {
        if (count < 0) {
            char *lf = memchr(reader->data + scan, '\n', (size_t)(reader->total - scan));
            if (lf) return (int32_t)(lf - reader->data) + 1;
            scan = reader->total;
        } else if (reader->total - offset >= count) {
            return offset + (int32_t)count;
        }
        int remaining = reader->limit - reader->total;
        int capacity = remaining > GRAY_HTTP_READ_SIZE ? GRAY_HTTP_READ_SIZE : remaining;
        gray_arena_reset(reader->scratch);
        GrayString part = gray_net_recv_until(reader->scratch, reader->sock, capacity ? capacity : 1,
                                               &reader->receive_error, reader->deadline);
        if (!part.len) return -1;
        if (!remaining) {
            reader->over_limit = true;
            return -1;
        }
        /* The read is bounded by remaining. Reserve one extra byte for NUL. */
        size_t needed = (size_t)reader->total + part.len;
        if (needed > reader->capacity) {
            size_t next = reader->capacity * 2;
            if (next < needed) next = needed;
            if (next > (size_t)reader->limit) next = (size_t)reader->limit;
            char *grown = realloc(reader->data, next + 1);
            if (!grown) {
                reader->allocation_failed = true;
                return -1;
            }
            reader->data = grown;
            reader->capacity = next;
        }
        memcpy(reader->data + reader->total, part.data, (size_t)part.len);
        reader->total += part.len;
        reader->data[reader->total] = '\0';
    }
}

/* Compact chunk data in place, keeping the wire length for the size limit. */
static bool decode_chunked_body(GrayArena *arena, ResponseReader *reader, int32_t position, GrayString *decoded) {
    /* Reads can relocate the buffer. Keep offsets across reads. */
    int32_t output = position;
    int32_t output_length = 0;
    for (;;) {
        int32_t data_length = read_response_part(reader, position, -1);
        if (data_length < 0) return false;
        /* Size line: hex digits, then an optional ";extension", then CRLF. */
        int64_t size = 0;
        int32_t digit_count = 0;
        while (position < data_length) {
            char digit = reader->data[position];
            int value;
            if (digit >= '0' && digit <= '9') value = digit - '0';
            else if (digit >= 'a' && digit <= 'f') value = digit - 'a' + 10;
            else if (digit >= 'A' && digit <= 'F') value = digit - 'A' + 10;
            else break;
            if (++digit_count > 8) return false;
            size = size * 16 + value;
            position++;
        }
        if (digit_count == 0) return false;
        if (position < data_length && reader->data[position] != ';' && reader->data[position] != '\r' && reader->data[position] != '\n') return false;
        position = data_length;
        if (size == 0) break;
        int32_t end = read_response_part(reader, position, size);
        if (end < 0) return false;
        memmove(reader->data + output + output_length, reader->data + position, (size_t)size);
        output_length += (int32_t)size;
        position = read_response_part(reader, end, 1);
        if (position < 0) return false;
        if (reader->data[end] == '\r') position = read_response_part(reader, position, 1);
        if (position < 0 || reader->data[position - 1] != '\n') return false;
    }
    /* The zero chunk is followed by trailers and a required blank line. */
    for (;;) {
        int32_t end = read_response_part(reader, position, -1);
        if (end < 0) return false;
        if (end == position + 1 || (end - position == 2 && reader->data[position] == '\r')) break;
        position = end;
    }
    *decoded = gray_string_new(arena, reader->data + output, output_length);
    return true;
}

/* -1 means absent (connection close). -2 means malformed or overflowing. */
static int64_t response_content_length(GrayMap *headers) {
    for (int32_t i = 0; i < headers->order_len; i++) {
        int32_t slot = headers->order[i];
        if (slot < 0) continue;
        GrayString *key = (GrayString *)gray_map_key_at(headers, slot);
        GrayArray *values = gray_map_value_at(headers, slot);
        GrayString *value = values->len ? values->data : NULL;
        if (!key || !value || !http_ascii_equal_ignore_case(key->data, key->len, "content-length")) continue;
        int64_t declared = 0;
        int32_t position = 0;
        while (position < value->len && value->data[position] == '\t') position++;
        int32_t start = position;
        while (position < value->len && value->data[position] >= '0' && value->data[position] <= '9') {
            int digit = value->data[position] - '0';
            if (declared > (INT64_MAX - digit) / 10) return -2;
            declared = declared * 10 + digit;
            position++;
        }
        if (position == start) return -2;
        while (position < value->len && (value->data[position] == ' ' || value->data[position] == '\t')) position++;
        return position == value->len ? declared : -2;
    }
    return -1;
}

/* The status code of the status line at `data`, or 0 when it is not one. */
static int response_status(const char *data) {
    if (strncmp(data, "HTTP/", 5) != 0) return 0;
    const char *space_position = strchr(data, ' ');
    return space_position ? atoi(space_position + 1) : 0;
}


/* Parse HTTP response: extract status code, headers, body. Interim 1xx
 * responses ahead of the final one are skipped; 101 is final. `is_head` marks
 * the reply to a HEAD request, which carries no body. *failure is set to a
 * fixed message when the response is cut short or its chunked body cannot be
 * decoded. */
static GrayHttpResponse parse_response(GrayArena *arena, ResponseReader *reader, bool is_head,
                                       int32_t *body_start, const char **failure) {
    *failure = NULL;
    GrayHttpResponse resp;
    resp.status = 0;
    resp.body = (GrayString){"", 0};
    resp.headers = gray_map_new_kind(arena, sizeof(GrayString), sizeof(GrayArray), 16, GRAY_ELEM_STRING, GRAY_ELEM_ARRAY);

    int32_t offset = 0;
    int32_t status_start, header_end_offset;
    do {
        status_start = offset;
        int32_t end = read_response_part(reader, offset, -1);
        if (end < 0 || end - offset < GRAY_HTTP_MINIMUM_RESPONSE_LENGTH) {
            *failure = "response ended before the final response";
            return resp;
        }
        if (body_start) {
            const char *line = reader->data + status_start;
            if (end - status_start < 13 || (strncmp(line, "HTTP/1.1 ", 9) && strncmp(line, "HTTP/1.0 ", 9)) ||
                line[9] < '1' || line[9] > '5' || !isdigit((unsigned char)line[10]) ||
                !isdigit((unsigned char)line[11]) || !strchr(" \r\n", line[12])) {
                *failure = "invalid HTTP status line";
                return resp;
            }
        }
        resp.status = response_status(reader->data + status_start);
        offset = end;
        for (;;) {
            header_end_offset = offset;
            end = read_response_part(reader, offset, -1);
            if (end < 0) {
                *failure = "response ended before the end of its headers";
                return resp;
            }
            int32_t length = end - offset;
            offset = end;
            if (length == 1 || (length == 2 && reader->data[header_end_offset] == '\r')) break;
        }
    } while (resp.status >= 100 && resp.status < 200 && resp.status != 101);

    if (memchr(reader->data, 0, (size_t)offset)) {
        *failure = "invalid HTTP headers";
        return resp;
    }
    bool has_length = false, has_encoding = false;
    /* Parse headers */
    const char *header_end = reader->data + header_end_offset;
    const char *line = strchr(reader->data + status_start, '\n');
    if (line) line++;
    while (line && line < header_end) {
        const char *end_of_line = strchr(line, '\n');
        if (!end_of_line || end_of_line >= header_end) break;

        const char *colon = memchr(line, ':', (size_t)(end_of_line - line));
        if (!colon) {
            *failure = "invalid HTTP header";
            return resp;
        }
        if (colon) {
            int32_t key_length = (int32_t)(colon - line);
            const char *value_start = colon + 1;
            while (*value_start == ' ' || *value_start == '\t') value_start++;
            int32_t value_length = (int32_t)(end_of_line - value_start);
            if (value_length > 0 && value_start[value_length - 1] == '\r') value_length--;

            while (value_length > 0 && (value_start[value_length - 1] == ' ' || value_start[value_length - 1] == '\t'))
                value_length--;
            GrayString key = {line, key_length};
            GrayString value = gray_string_new(arena, value_start, value_length);
            bool length = http_ascii_equal_ignore_case(key.data, key.len, "content-length");
            bool encoding = http_ascii_equal_ignore_case(key.data, key.len, "transfer-encoding");
            if (!gray_http_record_header(arena, &resp.headers, key, value) ||
                ((length || encoding) && (has_length || has_encoding)) ||
                (encoding && !http_ascii_equal_ignore_case(value.data, value.len, "chunked"))) {
                *failure = "invalid HTTP response header or framing";
                return resp;
            }
            has_length |= length;
            has_encoding |= encoding;
        }
        line = end_of_line + 1;
    }

    if (response_content_length(&resp.headers) == -2) { *failure = "invalid Content-Length"; return resp; }
    if (body_start) {
        *body_start = offset;
        return resp;
    }

    /* A HEAD reply and these statuses end at the headers, whatever they declare. */
    bool carries_body = !is_head && resp.status >= 200 && resp.status != 204 && resp.status != 304;
    if (!carries_body) return resp;
    if (response_is_chunked(&resp.headers)) {
        if (!decode_chunked_body(arena, reader, offset, &resp.body))
            *failure = "malformed chunked response body";
        return resp;
    }
    int64_t length = response_content_length(&resp.headers);
    if (length < 0) {
        /* Only an unframed response needs EOF, including at the exact limit. */
        read_response_part(reader, offset, (int64_t)reader->limit + 1);
        length = reader->total - offset;
    } else if (read_response_part(reader, offset, length) < 0) {
        *failure = "response body is shorter than its Content-Length";
        return resp;
    }
    if (length > 0) resp.body = gray_string_new(arena, reader->data + offset, length);
    return resp;
}

/* True when `headers` has an entry named `name`, compared case-insensitively. */
static bool headers_contain(GrayMap *headers, const char *name) {
    if (!headers) return false;
    for (int32_t i = 0; i < headers->order_len; i++) {
        int32_t slot = headers->order[i];
        if (slot < 0) continue;
        GrayString *key = (GrayString *)gray_map_key_at(headers, slot);
        if (key && http_ascii_equal_ignore_case(key->data, key->len, name)) return true;
    }
    return false;
}

/* The client always sets these itself; a caller entry for one is not sent. */
static bool header_is_client_managed(GrayString name) {
    return http_ascii_equal_ignore_case(name.data, name.len, "host") ||
           http_ascii_equal_ignore_case(name.data, name.len, "content-length") ||
           http_ascii_equal_ignore_case(name.data, name.len, "connection");
}

/* A header name is an RFC 9110 token; a value carries no CR, LF or NUL. Either
 * violation would let the caller's text start a new header line. */
static bool header_is_valid(GrayString name, GrayString value) {
    if (name.len == 0) return false;
    for (int32_t i = 0; i < name.len; i++) {
        unsigned char character = (unsigned char)name.data[i];
        if (!character || character >= 128 || (!isalnum(character) && !strchr("!#$%&'*+-.^_`|~", character))) return false;
    }
    for (int32_t i = 0; i < value.len; i++) {
        if (value.data[i] == '\r' || value.data[i] == '\n' || value.data[i] == '\0') return false;
    }
    return true;
}

/* A failed request: status 0, the fixed `detail` as the body, and the error
 * code the result variants report. */
static GrayHttpResponse request_failure(GrayArena *arena, GrayHttpResponse failure, int64_t *error_code,
                                        int64_t code, const char *detail) {
    failure.body = gray_string_new(arena, detail, (int32_t)strlen(detail));
    if (error_code) *error_code = code;
    return failure;
}

/* Core HTTP request function */
static GrayHttpResponse request_response(GrayArena *arena, const char *method,
                                  GrayString url, GrayString body, GrayMap *custom_headers,
                                  int64_t max_response_bytes, int64_t *error_code,
                                  ResponseReader *stream, int32_t *body_start, int64_t deadline) {
    GrayHttpResponse error_response;
    error_response.status = 0;
    error_response.body = (GrayString){"", 0};
    error_response.headers = gray_map_new_kind(arena, sizeof(GrayString), sizeof(GrayArray), 4, GRAY_ELEM_STRING, GRAY_ELEM_ARRAY);

    if (max_response_bytes < 0)
        return request_failure(arena, error_response, error_code, GRAY_ERR_InvalidInput,
            "max_response_bytes must be nonnegative");

    /* The URL is handled as a C string below, so a NUL would cut it short and
     * send the request to a different host than the full URL names. */
    if (url.len > 0 && memchr(url.data, '\0', (size_t)url.len))
        return request_failure(arena, error_response, error_code, GRAY_ERR_InvalidInput,
            "invalid URL: contains a space or control character");

    char url_buffer[GRAY_HTTP_URL_BUFFER_SIZE];
    gray_cstr(url, url_buffer, sizeof(url_buffer));

    if (starts_with_ignore_case(url_buffer, "https://")) {
        return request_failure(arena, error_response, error_code, GRAY_ERR_Unsupported,
            "https:// is not supported; use http://");
    }

    /* A space or control byte would break the request line or inject headers. */
    for (const char *scan_cursor = url_buffer; *scan_cursor; scan_cursor++) {
        unsigned char byte = (unsigned char)*scan_cursor;
        if (byte <= ' ' || byte == 0x7f)
            return request_failure(arena, error_response, error_code, GRAY_ERR_InvalidInput,
                "invalid URL: contains a space or control character");
    }

    char host[GRAY_HTTP_HOST_BUFFER_SIZE], path[GRAY_HTTP_PATH_BUFFER_SIZE];
    int port;
    int64_t parse_failure_code;
    const char *parse_failure = parse_url(url_buffer, host, sizeof(host), &port, path, sizeof(path),
                                          &parse_failure_code);
    if (parse_failure) {
        return request_failure(arena, error_response, error_code, parse_failure_code, parse_failure);
    }

    GrayMap normalized;
    if (custom_headers) {
        normalized = gray_http_headers_copy(arena, custom_headers);
        custom_headers = &normalized;
        for (int32_t i = 0; i < normalized.order_len; i++) {
            int32_t slot = normalized.order[i];
            GrayString key = *(GrayString *)gray_map_key_at(&normalized, slot);
            GrayArray *values = gray_map_value_at(&normalized, slot);
            if (gray_string_eq(key, gray_string_lit("Transfer-Encoding")))
                return request_failure(arena, error_response, error_code, GRAY_ERR_InvalidInput,
                                       "client controls request framing");
            if (values->len > 1 && single_header(key))
                return request_failure(arena, error_response, error_code, GRAY_ERR_InvalidInput,
                                       "duplicate single-value HTTP header");
            if (!gray_http_valid_header(key, *values))
                return request_failure(arena, error_response, error_code, GRAY_ERR_InvalidInput,
                    "invalid header: name must be a token and value must not contain CR, LF or NUL");
        }
    }

    /* Connect */
    GrayString host_text = gray_string_new(arena, host, (int32_t)strlen(host));
    GraySocket sock = deadline ? gray_net_dial_until(host_text, port, deadline) : gray_net_dial(arena, host_text, port);
    if (sock.id == 0) {
        if (deadline && errno == ETIMEDOUT)
            return request_failure(arena, error_response, error_code, GRAY_ERR_Timeout, "request timed out");
        return request_failure(arena, error_response, error_code, gray_errno_code(errno), "connection failed");
    }

    if (!deadline) gray_net_set_timeout(sock, GRAY_HTTP_DEFAULT_TIMEOUT_MS);

    /* The Host header carries the port unless it is the default one. */
    char host_header[GRAY_HTTP_HOST_BUFFER_SIZE + 8];
    bool ipv6 = strchr(host, ':') != NULL;
    if (port == GRAY_HTTP_DEFAULT_PORT) snprintf(host_header, sizeof(host_header), ipv6 ? "[%s]" : "%s", host);
    else snprintf(host_header, sizeof(host_header), ipv6 ? "[%s]:%d" : "%s:%d", host, port);

    /* Build headers — body is sent separately to avoid truncation */
    char header[GRAY_HTTP_HEADER_BUFFER_SIZE];
    int header_length;

    if (body.data && body.len > 0) {
        /* The form default applies only when the caller names no Content-Type. */
        const char *default_content_type = headers_contain(custom_headers, "content-type")
            ? "" : "Content-Type: application/x-www-form-urlencoded\r\n";
        header_length = snprintf(header, sizeof(header),
            "%s %s HTTP/1.1\r\n"
            "Host: %s\r\n"
            "Content-Length: %d\r\n"
            "%s"
            "Connection: close\r\n",
            method, path, host_header, (int)body.len, default_content_type);
    } else {
        header_length = snprintf(header, sizeof(header),
            "%s %s HTTP/1.1\r\n"
            "Host: %s\r\n"
            "Connection: close\r\n",
            method, path, host_header);
    }

    /* Append custom headers */
    if (custom_headers && custom_headers->count > 0) {
        for (int32_t i = 0; i < custom_headers->order_len; i++) {
            int32_t slot = custom_headers->order[i];
            if (slot < 0) continue;
            GrayString *header_key = (GrayString *)gray_map_key_at(custom_headers, slot);
            if (header_is_client_managed(*header_key)) continue;
            GrayArray *values = gray_map_value_at(custom_headers, slot);
            for (int32_t j = 0; j < values->len; j++) {
                GrayString *header_value = &((GrayString *)values->data)[j];
                int remaining = (int)(sizeof(header)) - header_length;
                if (remaining <= 0) {
                    gray_net_close(sock);
                    return request_failure(arena, error_response, error_code, GRAY_ERR_OutOfRange,
                        "request headers too large");
                }
                int bytes_received = snprintf(header + header_length, (size_t)remaining,
                    "%.*s: %.*s\r\n", (int)header_key->len, header_key->data, (int)header_value->len, header_value->data);
                if (bytes_received < 0 || bytes_received >= remaining) {
                    gray_net_close(sock);
                    return request_failure(arena, error_response, error_code, GRAY_ERR_OutOfRange,
                        "request headers too large");
                }
                header_length += bytes_received;
            }
        }
    }

    /* Terminate headers */
    if ((size_t)header_length + 2 < sizeof(header)) {
        header[header_length++] = '\r';
        header[header_length++] = '\n';
    }

    if (header_length <= 0 || (size_t)header_length >= sizeof(header)) {
        gray_net_close(sock);
        return request_failure(arena, error_response, error_code, GRAY_ERR_OutOfRange,
            "request URL or path too long");
    }

    GrayString header_text = {header, (int32_t)header_length};
    bool sent = gray_net_send_until(sock, header_text, deadline) >= 0;
    if (sent && body.data && body.len > 0) {
        sent = gray_net_send_until(sock, body, deadline) >= 0;
    }
    if (!sent) {
        int64_t code = deadline && errno == ETIMEDOUT ? GRAY_ERR_Timeout : gray_errno_code(errno);
        gray_net_close(sock);
        return request_failure(arena, error_response, error_code, code, "request send failed");
    }

    /* GrayString lengths and response offsets are signed 32-bit values. */
    int32_t limit = max_response_bytes > 0 && max_response_bytes < INT32_MAX
        ? (int32_t)max_response_bytes : INT32_MAX;
    size_t initial = limit < GRAY_HTTP_READ_SIZE ? limit : GRAY_HTTP_READ_SIZE;
    char *response_buffer = malloc(initial + 1);
    if (!response_buffer) {
        gray_net_close(sock);
        return request_failure(arena, error_response, error_code, GRAY_ERR_Unavailable, "out of memory");
    }
    ResponseReader reader = {.sock = sock, .scratch = gray_arena_create(16384), .data = response_buffer,
                             .limit = limit, .capacity = initial, .deadline = deadline};
    const char *response_failure;
    GrayHttpResponse result = parse_response(arena, &reader, strcmp(method, "HEAD") == 0, body_start, &response_failure);
    if (stream && result.status && !response_failure && !reader.receive_error &&
        !reader.over_limit && !reader.allocation_failed) {
        *stream = reader;
        return result;
    }
    gray_arena_destroy(reader.scratch, __FILE__, __LINE__);
    free(reader.scratch);
    free(reader.data);
    gray_net_close(sock);

    int receive_error = reader.receive_error;
    if (receive_error != 0) {
        if (receive_error == EAGAIN || receive_error == EWOULDBLOCK || receive_error == ETIMEDOUT)
            return request_failure(arena, error_response, error_code, GRAY_ERR_Timeout, "request timed out");
        return request_failure(arena, error_response, error_code, gray_errno_code(receive_error), "receive failed");
    }

    if (reader.allocation_failed)
        return request_failure(arena, error_response, error_code, GRAY_ERR_Unavailable, "out of memory");
    if (reader.over_limit) {
        return request_failure(arena, error_response, error_code, GRAY_ERR_OutOfRange,
            "response exceeds the size limit");
    }

    if (result.status == 0) {
        return request_failure(arena, error_response, error_code, GRAY_ERR_ParseFailure,
            "response is not an HTTP response");
    }
    if (response_failure) {
        return request_failure(arena, error_response, error_code, GRAY_ERR_ParseFailure, response_failure);
    }
    return result;
}

static GrayHttpResponse do_request(GrayArena *arena, const char *method, GrayString url, GrayString body,
                                   GrayMap *headers, int64_t limit, int64_t *error_code) {
    return request_response(arena, method, url, body, headers, limit, error_code, NULL, NULL, 0);
}

GrayHttpResponse gray_http_get(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes) {
    return do_request(arena, "GET", url, (GrayString){"", 0}, headers, max_response_bytes, NULL);
}

GrayHttpResponse gray_http_post(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes) {
    return do_request(arena, "POST", url, body, headers, max_response_bytes, NULL);
}

GrayHttpResponse gray_http_put(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes) {
    return do_request(arena, "PUT", url, body, headers, max_response_bytes, NULL);
}

GrayHttpResponse gray_http_delete(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes) {
    return do_request(arena, "DELETE", url, (GrayString){"", 0}, headers, max_response_bytes, NULL);
}

GrayHttpResponse gray_http_head(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes) {
    return do_request(arena, "HEAD", url, (GrayString){"", 0}, headers, max_response_bytes, NULL);
}

GrayHttpResponse gray_http_patch(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes) {
    return do_request(arena, "PATCH", url, body, headers, max_response_bytes, NULL);
}

/* _result variants — status==0 indicates connection/request failure */

static GrayResult_http http_result(GrayArena *arena, GrayHttpResponse resp, int64_t error_code) {
    GrayResult_http result;
    result.v0 = resp;
    if (resp.status == 0) {
        /* The body of a failed request is its fixed detail text. */
        result.v1 = gray_error_new(arena, error_code, resp.body);
    } else {
        result.v1 = NULL;
    }
    return result;
}

GrayResult_http gray_http_get_result(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes) {
    int64_t error_code = GRAY_ERR_Unknown;
    GrayHttpResponse resp = do_request(arena, "GET", url, (GrayString){"", 0}, headers, max_response_bytes, &error_code);
    return http_result(arena, resp, error_code);
}

GrayResult_http gray_http_post_result(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes) {
    int64_t error_code = GRAY_ERR_Unknown;
    GrayHttpResponse resp = do_request(arena, "POST", url, body, headers, max_response_bytes, &error_code);
    return http_result(arena, resp, error_code);
}

GrayResult_http gray_http_put_result(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes) {
    int64_t error_code = GRAY_ERR_Unknown;
    GrayHttpResponse resp = do_request(arena, "PUT", url, body, headers, max_response_bytes, &error_code);
    return http_result(arena, resp, error_code);
}

GrayResult_http gray_http_delete_result(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes) {
    int64_t error_code = GRAY_ERR_Unknown;
    GrayHttpResponse resp = do_request(arena, "DELETE", url, (GrayString){"", 0}, headers, max_response_bytes, &error_code);
    return http_result(arena, resp, error_code);
}

GrayResult_http gray_http_head_result(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes) {
    int64_t error_code = GRAY_ERR_Unknown;
    GrayHttpResponse resp = do_request(arena, "HEAD", url, (GrayString){"", 0}, headers, max_response_bytes, &error_code);
    return http_result(arena, resp, error_code);
}

GrayResult_http gray_http_patch_result(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes) {
    int64_t error_code = GRAY_ERR_Unknown;
    GrayHttpResponse resp = do_request(arena, "PATCH", url, body, headers, max_response_bytes, &error_code);
    return http_result(arena, resp, error_code);
}

/* The socket generation identifies every copy of a stream. Closing unlinks
 * it immediately. Active readers keep the buffers alive until they return.
 * Never hold the registry lock over a receive or a caller arena allocation. */
typedef struct HttpStreamState {
    struct HttpStreamState *next;
    GrayArena *arena;
    GrayHttpResponse response;
    ResponseReader reader;
    int32_t offset;
    int64_t remaining;
    bool chunked, need_crlf, done, reading, closed;
    int users;
} HttpStreamState;

static pthread_mutex_t streams_lock = PTHREAD_MUTEX_INITIALIZER;
static HttpStreamState *streams;

static void destroy_stream(HttpStreamState *state) {
    if (state->reader.scratch) {
        gray_arena_destroy(state->reader.scratch, __FILE__, __LINE__);
        free(state->reader.scratch);
    }
    free(state->reader.data);
    gray_arena_destroy(state->arena, __FILE__, __LINE__);
    free(state->arena);
    free(state);
}

static HttpStreamState *stream_acquire(GrayHttpStream stream, bool read, bool *busy) {
    pthread_mutex_lock(&streams_lock);
    HttpStreamState *s = streams;
    while (s && s->reader.sock.id != stream.id) s = s->next;
    if (s && read && s->reading) {
        *busy = true;
        s = NULL;
    }
    if (s) {
        s->users++;
        if (read) s->reading = true;
    }
    pthread_mutex_unlock(&streams_lock);
    return s;
}

static bool stream_release(HttpStreamState *s, bool read) {
    pthread_mutex_lock(&streams_lock);
    if (read) s->reading = false;
    bool closed = s->closed;
    bool destroy = --s->users == 0 && closed;
    pthread_mutex_unlock(&streams_lock);
    if (destroy) destroy_stream(s);
    return closed;
}

void gray_http_close(GrayHttpStream stream) {
    pthread_mutex_lock(&streams_lock);
    HttpStreamState **link = &streams;
    while (*link && (*link)->reader.sock.id != stream.id) link = &(*link)->next;
    HttpStreamState *s = *link;
    if (s) {
        *link = s->next;
        s->closed = true;
        s->users++;
    }
    pthread_mutex_unlock(&streams_lock);
    if (s) {
        gray_net_close(s->reader.sock);
        stream_release(s, false);
    }
}

bool gray_member_HttpStream_is_open(GrayHttpStream stream) {
    HttpStreamState *s = stream_acquire(stream, false, NULL);
    if (!s) return false;
    stream_release(s, false);
    return true;
}

int64_t gray_member_HttpStream_status(GrayHttpStream stream) {
    HttpStreamState *s = stream_acquire(stream, false, NULL);
    if (!s) return 0;
    int64_t status = s->response.status;
    stream_release(s, false);
    return status;
}

GrayMap gray_http_stream_headers_copy(GrayHttpStream stream) {
    HttpStreamState *s = stream_acquire(stream, false, NULL);
    if (!s) return gray_map_new_kind(gray_default_arena, sizeof(GrayString), sizeof(GrayArray), 4, GRAY_ELEM_STRING, GRAY_ELEM_ARRAY);
    GrayMap headers = gray_http_headers_copy(gray_default_arena, &s->response.headers);
    stream_release(s, false);
    return headers;
}

GrayResult_http_stream gray_http_get_stream_result(GrayArena *arena, GrayString url, GrayMap *headers) {
    GrayResult_http_stream result = {0};
    HttpStreamState *s = calloc(1, sizeof(*s));
    if (!s) {
        result.v1 = gray_error_new(arena, GRAY_ERR_Unavailable, gray_string_format(arena, "out of memory"));
        return result;
    }
    s->arena = gray_arena_create(16384);
    int64_t code = GRAY_ERR_Unknown;
    s->response = request_response(s->arena, "GET", url, (GrayString){"", 0}, headers,
                                  GRAY_HTTP_DEFAULT_RESPONSE_BYTES, &code, &s->reader, &s->offset, 0);
    if (!s->response.status) {
        GrayString detail = gray_string_new(arena, s->response.body.data, s->response.body.len);
        destroy_stream(s);
        result.v1 = gray_error_new(arena, code, detail);
        return result;
    }
    int64_t status = s->response.status;
    s->chunked = response_is_chunked(&s->response.headers);
    s->remaining = s->chunked ? 0 : response_content_length(&s->response.headers);
    s->done = status < 200 || status == 204 || status == 304 || (!s->chunked && !s->remaining);
    result.v0.id = s->reader.sock.id;
    pthread_mutex_lock(&streams_lock);
    s->next = streams;
    streams = s;
    pthread_mutex_unlock(&streams_lock);
    return result;
}

/* Reuse the header reader for bounded framing lines. Discard consumed bytes
 * only on refill or a framing transition, never on each small payload read. */
static void stream_compact(HttpStreamState *s) {
    ResponseReader *r = &s->reader;
    r->total -= s->offset;
    memmove(r->data, r->data + s->offset, (size_t)r->total);
    r->data[r->total] = 0;
    s->offset = 0;
}

static bool stream_next_chunk(HttpStreamState *s) {
    ResponseReader *r = &s->reader;
    if (s->offset >= GRAY_HTTP_READ_SIZE) stream_compact(s);
    if (s->need_crlf) {
        if (read_response_part(r, s->offset, 2) < 0 || memcmp(r->data + s->offset, "\r\n", 2)) return false;
        s->offset += 2;
    }
    int32_t end = read_response_part(r, s->offset, -1);
    if (end < s->offset + 3 || r->data[end - 2] != '\r') return false;
    int32_t i = s->offset;
    int64_t size = 0;
    while (i < end - 2 && isxdigit((unsigned char)r->data[i])) {
        int c = (unsigned char)r->data[i++];
        int digit = isdigit(c) ? c - '0' : tolower(c) - 'a' + 10;
        if (size > (INT64_MAX - digit) / 16) return false;
        size = size * 16 + digit;
    }
    if (i == s->offset || (i != end - 2 && r->data[i] != ';')) return false;
    for (; i < end - 2; i++) {
        if ((unsigned char)r->data[i] < 32 || r->data[i] == 127) return false;
    }
    s->offset = end;
    s->remaining = size;
    s->need_crlf = true;
    if (size) return true;
    /* A final zero chunk requires a complete trailer section. */
    for (;;) {
        end = read_response_part(r, s->offset, -1);
        if (end < s->offset + 2 || r->data[end - 2] != '\r') return false;
        if (end == s->offset + 2) {
            s->done = true;
            return true;
        }
        char *line = r->data + s->offset;
        char *colon = memchr(line, ':', (size_t)(end - s->offset - 2));
        if (!colon || !header_is_valid((GrayString){line, (int32_t)(colon - line)},
                                       (GrayString){colon + 1, (int32_t)(r->data + end - 3 - colon)})) return false;
        s->offset = end;
    }
}

static GrayResult_string stream_error(GrayArena *arena, int64_t code, const char *detail) {
    return (GrayResult_string){{"", 0}, gray_error_new(arena, code, gray_string_format(arena, "%s", detail))};
}

GrayResult_string gray_http_read_result(GrayArena *arena, GrayHttpStream stream, int64_t max_bytes) {
    if (max_bytes <= 0) return stream_error(arena, GRAY_ERR_InvalidInput, "max_bytes must be positive");
    bool busy = false;
    HttpStreamState *s = stream_acquire(stream, true, &busy);
    if (busy) return stream_error(arena, GRAY_ERR_Unavailable, "stream already has a reader");
    if (!s) return stream_error(arena, GRAY_ERR_Closed, "stream is closed");
    ResponseReader *r = &s->reader;
    GrayResult_string result = {{"", 0}, NULL};
    bool failed = !s->done && s->chunked && !s->remaining && !stream_next_chunk(s);
    if (!failed && !s->done && s->offset == r->total) {
        stream_compact(s);
        /* Wait only for the first available byte, never the whole request. */
        if (read_response_part(r, 0, 1) < 0) {
            if (s->remaining < 0 && !r->receive_error && !r->allocation_failed) s->done = true;
            else failed = true;
        }
    }
    if (!failed && !s->done) {
        int32_t count = r->total - s->offset;
        if (count > max_bytes) count = (int32_t)max_bytes;
        if (s->remaining >= 0 && count > s->remaining) count = (int32_t)s->remaining;
        result.v0 = gray_string_new(arena, r->data + s->offset, count);
        s->offset += count;
        if (s->remaining >= 0) {
            s->remaining -= count;
            if (!s->chunked && !s->remaining) s->done = true;
        }
    }
    int error = r->receive_error;
    bool over = r->over_limit, oom = r->allocation_failed;
    if (failed) gray_http_close(stream);
    bool closed = stream_release(s, true);
    if (closed && (!failed || error < 0)) return stream_error(arena, GRAY_ERR_Closed, "stream is closed");
    if (!failed) return result;
    if (oom) return stream_error(arena, GRAY_ERR_Unavailable, "out of memory");
    if (over) return stream_error(arena, GRAY_ERR_OutOfRange, "chunk framing exceeds the size limit");
    if (error == EAGAIN || error == EWOULDBLOCK || error == ETIMEDOUT)
        return stream_error(arena, GRAY_ERR_Timeout, "request timed out");
    if (error) return stream_error(arena, gray_errno_code(error), "receive failed");
    return stream_error(arena, GRAY_ERR_ParseFailure, "malformed or incomplete HTTP body");
}

/* Resolve Location against the preceding URL. Keep the query out of dot
 * segment removal and compare parsed authorities, including default ports. */
static const char *redirect_url(const char *base, GrayString location, char *next,
                                bool *same_origin, int64_t *code) {
    *code = GRAY_ERR_InvalidInput;
    if (location.len >= GRAY_HTTP_URL_BUFFER_SIZE || memchr(location.data, 0, (size_t)location.len))
        return "invalid redirect location";
    char target[GRAY_HTTP_URL_BUFFER_SIZE];
    gray_cstr(location, target, sizeof(target));
    target[strcspn(target, "#")] = 0;
    char host[GRAY_HTTP_HOST_BUFFER_SIZE], path[GRAY_HTTP_PATH_BUFFER_SIZE];
    int port;
    const char *failure = parse_url(base, host, sizeof(host), &port, path, sizeof(path), code);
    if (failure) return failure;

    char absolute[GRAY_HTTP_URL_BUFFER_SIZE];
    int written;
    if (starts_with_ignore_case(target, "http://")) {
        written = snprintf(absolute, sizeof(absolute), "%s", target);
    } else if (strncmp(target, "//", 2) == 0) {
        written = snprintf(absolute, sizeof(absolute), "http:%s", target);
    } else {
        if (target[strcspn(target, "/?:")] == ':') {
            *code = GRAY_ERR_Unsupported;
            return "unsupported redirect scheme";
        }
        int origin_length = 7 + (int)strcspn(base + 7, "/?#");
        if (target[0] == '/') path[0] = 0;
        else if (target[0]) {
            path[strcspn(path, "?")] = 0;
            if (target[0] != '?') strrchr(path, '/')[1] = 0;
        }
        written = snprintf(absolute, sizeof(absolute), "%.*s%s%s", origin_length, base, path, target);
    }
    if (written < 0 || written >= (int)sizeof(absolute)) return "redirect URL is too long";

    char new_host[GRAY_HTTP_HOST_BUFFER_SIZE];
    int new_port;
    failure = parse_url(absolute, new_host, sizeof(new_host), &new_port, path, sizeof(path), code);
    if (failure) return failure;
    *same_origin = port == new_port && http_ascii_equal_ignore_case(host, (int32_t)strlen(host), new_host);
    size_t origin = 7 + strcspn(absolute + 7, "/?#");
    if (origin + strlen(path) >= GRAY_HTTP_URL_BUFFER_SIZE) return "redirect URL is too long";
    memcpy(next, absolute, origin);
    char *out = next + origin;
    const char *cursor = path;
    while (*cursor == '/') {
        const char *segment = ++cursor;
        cursor += strcspn(cursor, "/?");
        size_t length = (size_t)(cursor - segment);
        if ((length == 1 && segment[0] == '.') || (length == 2 && !memcmp(segment, "..", 2))) {
            if (length == 2) {
                while (out > next + origin && *--out != '/') {}
            }
            if (*cursor != '/') *out++ = '/';
        } else {
            *out++ = '/';
            memcpy(out, segment, length);
            out += length;
        }
    }
    strcpy(out, cursor);
    return NULL;
}

static GrayResult_http client_failure(GrayArena *arena, int64_t code, const char *detail) {
    GrayHttpResponse empty = {0};
    empty.headers = gray_map_new_kind(arena, sizeof(GrayString), sizeof(GrayArray), 4, GRAY_ELEM_STRING, GRAY_ELEM_ARRAY);
    empty.body = gray_string_lit(detail);
    return http_result(arena, empty, code);
}

GrayResult_http gray_http_request_result(GrayArena *arena, GrayHttpClient client, GrayString method,
                                         GrayString url, GrayString body) {
    int64_t start = (int64_t)(gray_runtime_uptime() * 1000);
    if (client.timeout_ms <= 0 || client.max_response_bytes < 0 || client.max_redirects < 0)
        return client_failure(arena, GRAY_ERR_InvalidInput, "invalid HTTP client configuration");
    if (!header_is_valid(method, gray_string_lit("")))
        return client_failure(arena, GRAY_ERR_InvalidInput, "invalid HTTP method");
    if (method.len >= GRAY_HTTP_HEADER_BUFFER_SIZE || url.len >= GRAY_HTTP_URL_BUFFER_SIZE)
        return client_failure(arena, GRAY_ERR_OutOfRange, "request method or URL too long");
    int64_t deadline = client.timeout_ms > INT64_MAX - start ? INT64_MAX : start + client.timeout_ms;
    char verb[GRAY_HTTP_HEADER_BUFFER_SIZE];
    gray_cstr(method, verb, sizeof(verb));
    GrayMap *headers = &client.headers;
    GrayString key = gray_string_lit("Location");
    char current[GRAY_HTTP_URL_BUFFER_SIZE], next[GRAY_HTTP_URL_BUFFER_SIZE];
    for (int64_t redirects = 0; ; redirects++) {
        int64_t code = GRAY_ERR_Unknown;
        GrayHttpResponse response = request_response(arena, verb, url, body, headers, client.max_response_bytes,
                                                     &code, NULL, NULL, deadline);
        if ((int64_t)(gray_runtime_uptime() * 1000) >= deadline)
            return client_failure(arena, GRAY_ERR_Timeout, "request timed out");
        int64_t status = response.status;
        bool rewrite = status == 301 || status == 302 || status == 303;
        if (!client.follow_redirects || (!rewrite && status != 307 && status != 308))
            return http_result(arena, response, code);
        GrayArray *locations = gray_map_get(&response.headers, &key);
        GrayString *location = locations && locations->len ? locations->data : NULL;
        if (!location || !location->len) return http_result(arena, response, code);
        if (redirects >= client.max_redirects)
            return client_failure(arena, GRAY_ERR_OutOfRange, "too many HTTP redirects");
        gray_cstr(url, current, sizeof(current));
        bool same_origin;
        const char *failure = redirect_url(current, *location, next, &same_origin, &code);
        if (failure) return client_failure(arena, code, failure);
        /* An application can put credentials under any header name. Once a
         * chain leaves its origin, do not reattach any client headers. */
        if (!same_origin) headers = NULL;
        if (rewrite) {
            if (strcmp(verb, "HEAD") != 0) strcpy(verb, "GET");
            body = gray_string_lit("");
        }
        url = gray_string_lit(next);
    }
}
