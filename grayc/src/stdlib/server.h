/*
 * server.h — Public interface for the server stdlib module.
 * Declares HTTP server types, routing, path parameters, CORS
 * configuration, and handler function signatures.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAY_SERVER_H
#define GRAY_SERVER_H

#include "../runtime/runtime.h"
#include "../runtime/map.h"
#include "http.h"

#define GRAY_SERVER_DEFAULT_HOST "0.0.0.0"
#define GRAY_SERVER_DEFAULT_PORT 8080
#define GRAY_SERVER_DEFAULT_READ_MS 30000
#define GRAY_SERVER_DEFAULT_WRITE_MS 30000
#define GRAY_SERVER_DEFAULT_CONNECTIONS 1024
#define GRAY_SERVER_DEFAULT_REQUEST_BYTES 1048576

/*@man HttpServer
 *@module server
 *@group Types
 *@kind type
 *@field host string
 *@field port i64
 *@field read_timeout_ms i64
 *@field write_timeout_ms i64
 *@field max_connections i64
 *@field max_request_bytes i64
 *@field dual_stack bool
 *@desc IPv6 listeners default to IPv6 only. Set dual_stack to true with host "::" to accept IPv4 too. HttpServer{} listens on 0.0.0.0 port 8080 with separate 30000 ms read and write deadlines, 1024 simultaneous connections and a 1048576 byte request limit including headers. Override any subset of these fields.
 *@example
 *   app = HttpServer{host: "127.0.0.1", port: 8080, max_connections: 500}
 *@end
 */
typedef struct {
    GrayString host;
    int64_t port;
    int64_t read_timeout_ms;
    int64_t write_timeout_ms;
    int64_t max_connections;
    int64_t max_request_bytes;
    bool dual_stack;
} GrayHttpServer;

/*@man HttpRequest
 *@module server
 *@group Types
 *@kind type
 *@field method string
 *@field path string
 *@field body string
 *@field query map[string:string]
 *@field headers map[string:[string]]
 *@field params map[string:string]
 *@desc The request object passed to every handler function. path, query and params are percent-decoded.
 *@example
 *   import @server
 *   do handler(req HttpRequest) -> HttpResponse {
 *       println(req.method)
 *       println(req.path)
 *       mut id = req.params["id"]
 *       return server.json(200, id)
 *   }
 *@end
 */
/* Request struct passed to handlers */
typedef struct {
    GrayString method;
    GrayString path;
    GrayString body;
    GrayMap query;       /* map[string:string] */
    GrayMap headers;     /* map[string:[string]] */
    GrayMap params;      /* map[string:string] — path params from :id patterns */
} GrayRequest;

/*@man HttpResponse
 *@module server
 *@group Types
 *@kind type
 *@field status i64
 *@field body string
 *@field headers map[string:[string]]
 *@desc The response object returned by handler functions. It is the same type the http module returns, so a handler can return an http.get() response unchanged. Build one with server.text(), server.json(), server.html(), or server.redirect(); the content type is the "Content-Type" entry in headers. Each value is sent on its own line. The server supplies framing headers.
 *@example
 *   import @server
 *   do handler(req HttpRequest) -> HttpResponse {
 *       return server.text(200, "hello")
 *   }
 *@end
 */
/* Route entry */
typedef struct {
    const char *method;
    const char *pattern;
    GrayHttpResponse (*handler)(GrayRequest);
} GrayRoute;

/* Middleware function pointer */
typedef void (*GrayMiddleware)(GrayRequest *request, GrayHttpResponse *response);

/*@man Router
 *@module server
 *@group Types
 *@kind type
 *@field route_count i64
 *@field middleware_count i64
 *@field cors_origin string
 *@desc The router object returned by add_router(). Pass it to add_route(), cors(), use(), and listen(). Its members are read-only; cors_origin is "" when CORS is off.
 *@example
 *   import @server
 *   mut r = server.add_router()
 *   server.add_route(r, "GET", "/", ()home)
 *   println(r.route_count)
 *   server.listen(r, 8080)
 *@end
 */
/* Router — holds registered routes */
typedef struct {
    GrayRoute *routes;
    int count;
    int capacity;
    const char *cors_origin;    /* NULL = no CORS */
    GrayMiddleware *middlewares;
    int middleware_count;
    int middleware_capacity;
} GrayRouter;

/*@man add_router
 *@module server
 *@group Routing
 *@sig add_router() -> Router
 *@desc Creates and returns a new router. Pass the router to add_route(), cors(), use(), and listen().
 *@example
 *   import @server
 *   mut r = server.add_router()
 *@end
 */
/* Create a new router */
GrayRouter gray_server_router(void);

/*@man add_route
 *@module server
 *@group Routing
 *@sig add_route(router Router, method string, path string, handler func(HttpRequest) -> HttpResponse)
 *@desc Registers a route on the router. method is an HTTP verb ("GET", "POST", etc.). path may contain :param segments for dynamic matching. handler is a function that takes HttpRequest and returns HttpResponse.
 *@example
 *   import @server
 *   do home(req HttpRequest) -> HttpResponse {
 *       return server.text(200, "hello")
 *   }
 *   mut r = server.add_router()
 *   server.add_route(r, "GET", "/", ()home)
 *@end
 */
/* Register a route: server.route(router, method, pattern, handler) */
void gray_server_route(GrayRouter *router, GrayString method, GrayString pattern,
                     GrayHttpResponse (*handler)(GrayRequest));

/*@man serve
 *@module server
 *@group Routing
 *@sig serve(app HttpServer, router Router) -> Error
 *@desc Serve the router until the process exits. Invalid settings return InvalidInput and binding failures return a system error. Use a nonempty host, port 1 through 65535, and positive timeouts and limits. A timed-out connection closes. Oversized requests receive 413 and excess connections receive 503.
 *@example
 *   import @server
 *
 *   fn home(req HttpRequest) -> HttpResponse {
 *       return server.text(200, "Hello, World!")
 *   }
 *
 *   fn main() {
 *       app = HttpServer{host: "127.0.0.1", port: 8080, max_connections: 500}
 *       mut router = server.add_router()
 *       server.add_route(router, "GET", "/", ()home)
 *       err = server.serve(app, router)
 *       if err != nil { println(err) }
 *   }
 *@end
 */
GrayError *gray_server_serve(GrayArena *arena, GrayHttpServer app, GrayRouter *router);

/*@man listen
 *@module server
 *@group Routing
 *@sig listen(router Router, port i64, host string = "0.0.0.0")
 *@desc Starts the HTTP server on the given port (0 to 65535), bound to host. Panics if it cannot listen. host is an IPv4 address, an unbracketed IPv6 address or a hostname, which binds its first supported address; it defaults to "0.0.0.0" (all IPv4 interfaces). Blocks until the process is killed.
 *@example
 *   import @server
 *   mut r = server.add_router()
 *   server.add_route(r, "GET", "/", ()home)
 *   server.listen(r, 8080)
 *@end
 */
/* Start listening — blocks until killed */
void gray_server_listen(int64_t port, GrayRouter *router);
void gray_server_listen_host(int64_t port, GrayString host, GrayRouter *router);

/*@man cors
 *@module server
 *@group Routing
 *@sig cors(router Router, origin string)
 *@desc Enables CORS on the router for the given origin. Use "*" to allow all origins.
 *@example
 *   import @server
 *   mut r = server.add_router()
 *   server.cors(r, "*")
 *@end
 */
/* Enable CORS with the given origin (e.g. "*" or "http://example.com") */
void gray_server_cors(GrayRouter *router, GrayString origin);

/*@man add_middleware
 *@module server
 *@group Routing
 *@sig add_middleware(router Router, middleware func(^HttpRequest, ^HttpResponse))
 *@desc Registers a middleware function on the router. Middleware runs after the handler, in the order registered, and receives pointers to the request and the handler's response so it can inspect or modify either before the response is sent. It also runs when no route matches, on the 404 response.
 *@example
 *   import @server
 *   mut r = server.add_router()
 *   server.add_middleware(r, ()my_logger)
 *@end
 */
/* Register a middleware function */
void gray_server_add_middleware(GrayRouter *router, GrayMiddleware middleware);

/* Members of a Router value, read by generated code. */
int64_t gray_member_Router_route_count(GrayRouter router);
int64_t gray_member_Router_middleware_count(GrayRouter router);
GrayString gray_member_Router_cors_origin(GrayRouter router);

/*@man text
 *@module server
 *@group Response Builders
 *@sig text(status i64, body string) -> HttpResponse
 *@desc Returns an HttpResponse with the given status code and body, and headers["Content-Type"][0] set to "text/plain".
 *@example
 *   import @server
 *   do handler(req HttpRequest) -> HttpResponse {
 *       return server.text(200, "hello")
 *   }
 *@end
 */
/* Response builders */
GrayHttpResponse gray_server_text(GrayArena *arena, int64_t status, GrayString body);

/*@man json
 *@module server
 *@group Response Builders
 *@sig json(status i64, body string) -> HttpResponse
 *@desc Returns an HttpResponse with the given status code and body, and headers["Content-Type"][0] set to "application/json".
 *@example
 *   import @server
 *   do handler(req HttpRequest) -> HttpResponse {
 *       return server.json(200, "{\"ok\": true}")
 *   }
 *@end
 */
GrayHttpResponse gray_server_json(GrayArena *arena, int64_t status, GrayString body);

/*@man html
 *@module server
 *@group Response Builders
 *@sig html(status i64, body string) -> HttpResponse
 *@desc Returns an HttpResponse with the given status code and body, and headers["Content-Type"][0] set to "text/html".
 *@example
 *   import @server
 *   do handler(req HttpRequest) -> HttpResponse {
 *       return server.html(200, "<h1>Hello</h1>")
 *   }
 *@end
 */
GrayHttpResponse gray_server_html(GrayArena *arena, int64_t status, GrayString body);

/*@man redirect
 *@module server
 *@group Response Builders
 *@sig redirect(status i64, url string) -> HttpResponse
 *@desc Returns an HttpResponse that redirects to url: an empty body and headers["Location"][0] set to url. Use 301 for permanent or 302 for temporary redirects.
 *@example
 *   import @server
 *   do handler(req HttpRequest) -> HttpResponse {
 *       return server.redirect(302, "/new-path")
 *   }
 *@end
 */
GrayHttpResponse gray_server_redirect(GrayArena *arena, int64_t status, GrayString location);

#endif
