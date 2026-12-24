/*
 * http.h — Public interface for the http stdlib module.
 * HTTP/1.1 client using raw sockets with no libcurl dependency.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAY_HTTP_H
#define GRAY_HTTP_H

#define GRAY_HTTP_DEFAULT_RESPONSE_BYTES 1048576
#define GRAY_HTTP_DEFAULT_TIMEOUT_MS 10000
#define GRAY_HTTP_DEFAULT_REDIRECTS 10

#include "../runtime/runtime.h"
#include "../runtime/map.h"
#include "io.h"

/* Shared by the HTTP parser and server. */
bool gray_http_valid_header(GrayString key, GrayArray values);
bool gray_http_record_header(GrayArena *arena, GrayMap *headers, GrayString name, GrayString value);
GrayMap gray_http_headers_copy(GrayArena *arena, GrayMap *headers);

/*@man header_get
 *@module http
 *@group Headers
 *@sig header_get(headers map[string:[string]], name string) -> string
 *@desc Return the first value or an empty string. Header names match without regard to case.
 *@example
 *   import @http
 *   mut headers map[string:[string]] = {"X-Test": {"one"}}
 *   println(http.header_get(headers, "x-test"))
 *@end
 */
GrayString gray_http_header_get(GrayArena *arena, GrayMap *headers, GrayString name);

/*@man header_values
 *@module http
 *@group Headers
 *@sig header_values(headers map[string:[string]], name string) -> [string]
 *@desc Return every value in order or an empty array. Header names match without regard to case.
 *@example
 *   import @http
 *   mut headers map[string:[string]] = {"X-Test": {"one"}}
 *   println(http.header_values(headers, "x-test"))
 *@end
 */
GrayArray gray_http_header_values(GrayArena *arena, GrayMap *headers, GrayString name);

/*@man header_add
 *@module http
 *@group Headers
 *@sig header_add(&headers map[string:[string]], name string, value string)
 *@desc Append one value without combining lines. Header names match without regard to case.
 *@example
 *   import @http
 *   mut headers map[string:[string]] = {"X-Test": {"one"}}
 *   http.header_add(headers, "x-test", "two")
 *@end
 */
void gray_http_header_add(GrayArena *arena, GrayMap *headers, GrayString name, GrayString value);

/*@man header_set
 *@module http
 *@group Headers
 *@sig header_set(&headers map[string:[string]], name string, value string)
 *@desc Replace every value with one value. Header names match without regard to case.
 *@example
 *   import @http
 *   mut headers map[string:[string]] = {"X-Test": {"one"}}
 *   http.header_set(headers, "x-test", "two")
 *@end
 */
void gray_http_header_set(GrayArena *arena, GrayMap *headers, GrayString name, GrayString value);

/*@man HttpClient
 *@module http
 *@group Types
 *@kind type
 *@field timeout_ms i64
 *@field max_response_bytes i64
 *@field follow_redirects bool
 *@field max_redirects i64
 *@field headers map[string:[string]]
 *@desc Reusable request settings. HttpClient{} defaults to a 10000 ms total timeout, a 1048576 byte response limit, redirects disabled, a maximum of 10 redirects, and empty headers.
 *@example
 *   mut client = HttpClient{timeout_ms: 5000, headers: {"Accept": {"application/json"}}}
 *@end
 */
typedef struct {
    int64_t timeout_ms;
    int64_t max_response_bytes;
    bool follow_redirects;
    int64_t max_redirects;
    GrayMap headers;
} GrayHttpClient;

/*@man HttpStream
 *@module http
 *@group Types
 *@kind type
 *@field status i64
 *@field headers map[string:[string]]
 *@field is_open bool
 *@desc A shared response handle. All members are read-only. Closing any copy closes the stream for every copy.
 *@end
 */
typedef struct { uint64_t id; } GrayHttpStream;
typedef struct { GrayHttpStream v0; GrayError *v1; } GrayResult_http_stream;
int64_t gray_member_HttpStream_status(GrayHttpStream stream);
/* Map operations take an address. Give the snapshot an addressable slot. */
GrayMap gray_http_stream_headers_copy(GrayHttpStream stream);
#define gray_member_HttpStream_headers(stream) ((GrayMap[]){gray_http_stream_headers_copy(stream)}[0])
bool gray_member_HttpStream_is_open(GrayHttpStream stream);

/*@man get_stream
 *@module http
 *@group Requests
 *@sig get_stream(url string, headers map[string:[string]] = {:}) -> (HttpStream, Error)
 *@desc Use brackets around IPv6 hosts. Send a GET request and return after the final headers arrive. Response headers are limited to 1 MB. The body has no total byte limit. Always close the stream, even when stopping early.
 *@example
 *   import @http
 *   fn download() {
 *       mut stream, err = http.get_stream("http://127.0.0.1:8080/data")
 *       if err != nil { return }
 *       defer http.close(stream)
 *       println(stream.status)
 *       loop {
 *           chunk, failure = http.read(stream, 65536)
 *           if failure != nil {
 *               println(failure)
 *               return
 *           }
 *           if len(chunk) == 0 { break }
 *           println(len(chunk))
 *       }
 *   }
 *   fn main() { download() }
 *@end
 */
GrayResult_http_stream gray_http_get_stream_result(GrayArena *arena, GrayString url, GrayMap *headers);

/*@man read
 *@module http
 *@group Requests
 *@sig read(stream HttpStream, max_bytes i64) -> (string, Error)
 *@desc Return up to max_bytes available body bytes, including binary data. Chunk framing is decoded. An empty string and nil error mean EOF. InvalidInput indicates a nonpositive size, Closed a closed handle, and ParseFailure a malformed or incomplete body.
 *@example
 *   mut chunk, err = http.read(stream, 65536)
 *@end
 */
GrayResult_string gray_http_read_result(GrayArena *arena, GrayHttpStream stream, int64_t max_bytes);

/*@man close
 *@module http
 *@group Requests
 *@sig close(stream HttpStream)
 *@desc Release the connection and stream buffers. Safe to call repeatedly, even through another copy of the handle.
 *@example
 *   defer http.close(stream)
 *@end
 */
void gray_http_close(GrayHttpStream stream);

/*@man HttpResponse
 *@module http
 *@group Types
 *@kind type
 *@field status i64
 *@field body string
 *@field headers map[string:[string]]
 *@desc The response object returned by buffered http request functions. Header names in headers are canonicalized: the first letter of each hyphen-separated word is uppercase and the rest lowercase. It is the same type server handlers return, so a handler can return one unchanged. Also available when the server module is imported.
 *@example
 *   import @http
 *   mut headers map[string:[string]] = {:}
 *   mut resp, err = http.get("http://example.com", headers)
 *   mut plain, _ = http.get("http://example.com")
 *   println(resp.status)
 *   println(resp.body)
 *@end
 */
/* HTTP response: status code, body, headers */
typedef struct {
    int64_t status;
    GrayString body;
    GrayMap headers;
} GrayHttpResponse;

/*@man get
 *@module http
 *@group Requests
 *@sig get(url string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)
 *@desc Enclose IPv6 literals in brackets, as in http://[::1]:8080/. Sends an HTTP GET request to url with optional custom headers (omit headers to send none). A chunked body is decoded, and a malformed one returns a ParseFailure Error. Always use destructuring (`mut resp, err = ...` or `mut resp, _ = ...`) — single-variable assignment is a compile error. The limit counts headers and body framing. Exceeding it returns OutOfRange without a partial body. Set max_response_bytes to 0 for no explicit limit. Negative values return InvalidInput.
 *@example
 *   import @http
 *   mut headers map[string:[string]] = {"Authorization": {"Bearer token"}}
 *   mut resp, err = http.get("http://example.com", headers)
 *   mut plain, _ = http.get("http://example.com")
 *   println(resp.status)
 *   println(resp.body)
 *@end
 */

/*@man post
 *@module http
 *@group Requests
 *@sig post(url string, body string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)
 *@desc Sends an HTTP POST request to url with the given body and optional custom headers (omit headers to send none). Sends form-urlencoded as the Content-Type unless headers names one; Host, Content-Length and Connection in headers are not sent. Always use destructuring (`mut resp, err = ...` or `mut resp, _ = ...`) — single-variable assignment is a compile error. The limit counts headers and body framing. Exceeding it returns OutOfRange without a partial body. Set max_response_bytes to 0 for no explicit limit. Negative values return InvalidInput.
 *@example
 *   import @http
 *   mut headers map[string:[string]] = {"Content-Type": {"application/json"}}
 *   mut resp, err = http.post("http://example.com/api", "{\"key\": \"value\"}", headers)
 *   println(resp.status)
 *@end
 */

/*@man put
 *@module http
 *@group Requests
 *@sig put(url string, body string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)
 *@desc Sends an HTTP PUT request to url with the given body and optional custom headers (omit headers to send none). Sends form-urlencoded as the Content-Type unless headers names one; Host, Content-Length and Connection in headers are not sent. Always use destructuring (`mut resp, err = ...` or `mut resp, _ = ...`) — single-variable assignment is a compile error. The limit counts headers and body framing. Exceeding it returns OutOfRange without a partial body. Set max_response_bytes to 0 for no explicit limit. Negative values return InvalidInput.
 *@example
 *   import @http
 *   mut headers map[string:[string]] = {"Content-Type": {"application/json"}}
 *   mut resp, err = http.put("http://example.com/api/1", "{\"name\": \"Alice\"}", headers)
 *   println(resp.status)
 *@end
 */

/*@man patch
 *@module http
 *@group Requests
 *@sig patch(url string, body string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)
 *@desc Sends an HTTP PATCH request to url with the given body and optional custom headers (omit headers to send none). Sends form-urlencoded as the Content-Type unless headers names one; Host, Content-Length and Connection in headers are not sent. Always use destructuring (`mut resp, err = ...` or `mut resp, _ = ...`) — single-variable assignment is a compile error. The limit counts headers and body framing. Exceeding it returns OutOfRange without a partial body. Set max_response_bytes to 0 for no explicit limit. Negative values return InvalidInput.
 *@example
 *   import @http
 *   mut headers map[string:[string]] = {"Content-Type": {"application/json"}}
 *   mut resp, err = http.patch("http://example.com/api/1", "{\"age\": 30}", headers)
 *   println(resp.status)
 *@end
 */

/*@man delete
 *@module http
 *@group Requests
 *@sig delete(url string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)
 *@desc Sends an HTTP DELETE request to url with optional custom headers (omit headers to send none). Always use destructuring (`mut resp, err = ...` or `mut resp, _ = ...`) — single-variable assignment is a compile error. The limit counts headers and body framing. Exceeding it returns OutOfRange without a partial body. Set max_response_bytes to 0 for no explicit limit. Negative values return InvalidInput.
 *@example
 *   import @http
 *   mut headers map[string:[string]] = {"Authorization": {"Bearer token"}}
 *   mut resp, err = http.delete("http://example.com/api/1", headers)
 *   println(resp.status)
 *@end
 */

/*@man head
 *@module http
 *@group Requests
 *@sig head(url string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)
 *@desc Sends an HTTP HEAD request to url with optional custom headers (omit headers to send none). Returns only headers with no body. Always use destructuring (`mut resp, err = ...` or `mut resp, _ = ...`) — single-variable assignment is a compile error. The limit counts headers and body framing. Exceeding it returns OutOfRange without a partial body. Set max_response_bytes to 0 for no explicit limit. Negative values return InvalidInput.
 *@example
 *   import @http
 *   mut headers map[string:[string]] = {"Authorization": {"Bearer token"}}
 *   mut resp, err = http.head("http://example.com", headers)
 *   println(resp.status)
 *@end
 */

/* HTTP methods */
GrayHttpResponse gray_http_get(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes);
GrayHttpResponse gray_http_post(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes);
GrayHttpResponse gray_http_put(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes);
GrayHttpResponse gray_http_delete(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes);
GrayHttpResponse gray_http_head(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes);
GrayHttpResponse gray_http_patch(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes);

/* _result variants */
typedef struct { GrayHttpResponse v0; GrayError *v1; } GrayResult_http;

/*@man request
 *@module http
 *@group Requests
 *@sig request(client HttpClient, method string, url string, body string = "") -> (HttpResponse, Error)
 *@desc Send an HTTP request with a method token and optional body. One timeout covers DNS, connection, redirects and the response. A nonpositive timeout, negative limit or malformed method returns InvalidInput. The response limit includes headers and framing. Zero removes the explicit byte limit. Exceeding the byte or redirect limit returns OutOfRange. The deadline returns Timeout. Set follow_redirects to true to follow 301, 302, 303, 307 and 308. Client headers are dropped when the origin changes.
 *@example
 *   import @http
 *   fn main() {
 *       client = HttpClient{timeout_ms: 5000, headers: {"Accept": {"application/json"}}}
 *       resp, err = http.request(client, "GET", "http://127.0.0.1:8080/users")
 *       if err == nil { println(resp.body) }
 *   }
 *@end
 */
GrayResult_http gray_http_request_result(GrayArena *arena, GrayHttpClient client, GrayString method,
                                         GrayString url, GrayString body);

GrayResult_http gray_http_get_result(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes);
GrayResult_http gray_http_post_result(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes);
GrayResult_http gray_http_put_result(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes);
GrayResult_http gray_http_delete_result(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes);
GrayResult_http gray_http_head_result(GrayArena *arena, GrayString url, GrayMap *headers, int64_t max_response_bytes);
GrayResult_http gray_http_patch_result(GrayArena *arena, GrayString url, GrayString body, GrayMap *headers, int64_t max_response_bytes);

#endif
