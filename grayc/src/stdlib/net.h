/*
 * net.h — Public interface for the net stdlib module.
 * Declares low-level TCP/UDP networking primitives for connect,
 * listen, accept, send, and receive operations.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAY_NET_H
#define GRAY_NET_H

#define GRAY_NET_HOST_BUFFER_SIZE 256

#include "../runtime/runtime.h"
#include "io.h" /* GrayResult_string */

/* Opaque socket handle: names an entry in the net module's socket table, so
 * closing it kills every copy. Zero names no socket. */
/*@man Socket
 *@module net
 *@group Types
 *@kind type
 *@field remote_host string
 *@field remote_port i64
 *@field is_open bool
 *@desc A TCP connection. remote_host and remote_port are the peer address; a closed socket reads "", 0 and false. Members are read-only.
 *@example
 *   import @net
 *   mut sock, err = net.connect("127.0.0.1", 8080)
 *   println(sock.remote_port)
 *@end
 */

/*@man Listener
 *@module net
 *@group Types
 *@kind type
 *@field host string
 *@field port i64
 *@field is_open bool
 *@desc A listening TCP socket. host and port are the bound address, so port gives the number chosen when listening on port 0. A closed listener reads "", 0 and false. Members are read-only.
 *@example
 *   import @net
 *   mut listener, err = net.listen(0, "127.0.0.1")
 *   println(listener.port)
 *@end
 */
typedef struct {
    uint64_t id;
} GraySocket;

/*@man SocketConfig
 *@module net
 *@group Types
 *@kind type
 *@field connect_timeout_ms i64
 *@field read_timeout_ms i64
 *@field write_timeout_ms i64
 *@field keep_alive bool
 *@field no_delay bool
 *@desc Reusable TCP settings. Zero keeps the system connection timeout and leaves reads and writes unlimited. Negative applicable timeouts return InvalidInput. Both flags default to false. Set keep_alive for TCP probes and no_delay to disable Nagle's algorithm.
 *@example
 *   import @net
 *   mut config = SocketConfig{read_timeout_ms: 5000, no_delay: true}
 *   println(config.read_timeout_ms)
 *@end
 */
typedef struct {
    int64_t connect_timeout_ms, read_timeout_ms, write_timeout_ms;
    bool keep_alive, no_delay;
} GraySocketConfig;

/*@man connect
 *@module net
 *@group Client
 *@sig connect(host string, port i64, config SocketConfig = SocketConfig{}) -> (Socket, Error)
 *@desc Try distinct IPv4 and IPv6 addresses in resolver order until connected. A positive connect_timeout_ms covers DNS and all attempts, sharing remaining time among remaining addresses. Expiry returns Timeout. Opens a TCP connection to host on port, which must be 1 to 65535; any other port returns an InvalidInput Error. Always use destructuring (`mut v, err = ...` or `mut v, _ = ...`) — single-variable assignment is a compile error.
 *@example
 *   import @net
 *   mut sock, err = net.connect("example.com", 80)
 *   if err != nil { println("connect failed") }
 *   net.close(sock)
 *@end
 */

/*@man ListenerConfig
 *@module net
 *@group Types
 *@kind type
 *@field host string
 *@field port i64
 *@field backlog i64
 *@field reuse_address bool
 *@field dual_stack bool
 *@desc IPv6 listeners default to IPv6 only. Set dual_stack to true with host "::" to accept IPv4 too. Listener settings default to host "0.0.0.0", port 0 (automatic), backlog 128 and reuse_address true. The system may cap the pending connection queue. Address reuse follows platform binding rules.
 *@example
 *   import @net
 *   mut config = ListenerConfig{host: "127.0.0.1", backlog: 512}
 *   println(config.backlog)
 *@end
 */
#define GRAY_NET_LISTEN_BACKLOG 128
typedef struct {
    GrayString host;
    int64_t port, backlog;
    bool reuse_address;
    bool dual_stack;
} GrayListenerConfig;

/*@man listen
 *@module net
 *@group Server
 *@sig listen(port i64, host string = "0.0.0.0") -> (Listener, Error)
 *@desc Opens a TCP listener on port, bound to host. host is an IPv4 address, an unbracketed IPv6 address or a hostname, which binds its first supported address, e.g. listen(8080, "localhost"); the default "0.0.0.0" binds all IPv4 interfaces. A host that does not resolve, including an empty one, returns a NotFound Error. port must be 0 to 65535, where 0 picks a free port; any other port returns an InvalidInput Error. Always use destructuring (`mut v, err = ...` or `mut v, _ = ...`) — single-variable assignment is a compile error.
 *@example
 *   import @net
 *   mut listener, err = net.listen(8080)
 *   if err != nil { println("listen failed") }
 *   net.close(listener)
 *@end
 */

/*@man listen_config
 *@module net
 *@group Server
 *@sig listen_config(config ListenerConfig) -> (Listener, Error)
 *@desc Opens a TCP listener with the same defaults as listen. Ports outside 0 through 65535 and nonpositive backlogs return InvalidInput. Later changes to config leave the listener unchanged. Pass SocketConfig to accept for per-connection settings.
 *@example
 *   import @net
 *   mut listener, err = net.listen_config(ListenerConfig{host: "127.0.0.1"})
 *   if err == nil { net.close(listener) }
 *@end
 */

/*@man accept
 *@module net
 *@group Server
 *@sig accept(listener Listener, config SocketConfig = SocketConfig{}) -> (Socket, Error)
 *@desc Blocks until an incoming connection arrives on listener, then applies the settings to the accepted socket. Ignores connect_timeout_ms. Always use destructuring (`mut v, err = ...` or `mut v, _ = ...`) — single-variable assignment is a compile error.
 *@example
 *   import @net
 *   mut listener, _ = net.listen(8080)
 *   mut conn, err = net.accept(listener)
 *   if err != nil { println("accept failed") }
 *@end
 */

/*@man send
 *@module net
 *@group Data
 *@sig send(sock Socket, data string) -> (i64, Error)
 *@desc Sends all of data over sock and returns the number of bytes written, which is `len(data)` on success. On failure it returns the bytes written so far and an Error. Always use destructuring (`mut v, err = ...` or `mut v, _ = ...`) — single-variable assignment is a compile error.
 *@example
 *   import @net
 *   mut sock, _ = net.connect("example.com", 80)
 *   mut n, err = net.send(sock, "GET / HTTP/1.0\r\n\r\n")
 *   if err != nil { println("send failed") }
 *@end
 */

/*@man receive
 *@module net
 *@group Data
 *@sig receive(sock Socket, max_bytes i64) -> (string, Error)
 *@desc Reads up to max_bytes from sock and returns them as a string. Always use destructuring (`mut v, err = ...` or `mut v, _ = ...`) — single-variable assignment is a compile error.
 *@example
 *   import @net
 *   mut sock, _ = net.connect("example.com", 80)
 *   mut data, err = net.receive(sock, 1024)
 *   if err != nil { println("receive failed") }
 *@end
 */

/*@man receive_line
 *@module net
 *@group Data
 *@sig receive_line(sock Socket, max_bytes i64) -> (string, Error)
 *@desc Reads up to and including the next newline from sock and returns the line without its trailing `\n` or `\r\n`. Bytes read past the newline stay on the socket and are returned first by the next receive or receive_line. A line longer than max_bytes returns an OutOfRange Error; a connection that closes before any byte arrives returns a Closed Error, while one that closes after a partial line returns that partial line. Always use destructuring (`mut v, err = ...` or `mut v, _ = ...`) — single-variable assignment is a compile error.
 *@example
 *   import @net
 *   mut sock, _ = net.connect("example.com", 25)
 *   mut line, err = net.receive_line(sock, 4096)
 *   if err != nil { println("read failed") }
 *@end
 */

/*@man close
 *@module net
 *@group Lifecycle
 *@sig close(sock Socket)
 *@desc Closes a socket or listener, and every copy of the handle with it. A call blocked on it returns a Closed Error, as does any later send, receive, receive_line or accept; closing it again does nothing. No return value.
 *@example
 *   import @net
 *   mut listener, _ = net.listen(8080)
 *   net.close(listener)
 *@end
 */

/*@man set_timeout
 *@module net
 *@group Configuration
 *@sig set_timeout(sock Socket, ms i64)
 *@desc Overrides both the send and receive timeouts on sock in milliseconds. No return value.
 *@example
 *   import @net
 *   mut sock, _ = net.connect("example.com", 80)
 *   net.set_timeout(sock, 5000)
 *@end
 */

/*@man resolve
 *@module net
 *@group DNS
 *@sig resolve(hostname string) -> (string, Error)
 *@desc Return the first supported IPv4 or IPv6 address in resolver order. Always use destructuring (`mut v, err = ...` or `mut v, _ = ...`) — single-variable assignment is a compile error.
 *@example
 *   import @net
 *   mut ip, err = net.resolve("localhost")
 *   if err != nil { println("resolve failed") }
 *   println(ip)
 *@end
 */

/*@man resolve_all
 *@module net
 *@group DNS
 *@sig resolve_all(hostname string) -> ([string], Error)
 *@desc Return unique IPv4 and IPv6 addresses in resolver order. A direct IP address returns one entry. No supported address returns NotFound.
 *@example
 *   import @net
 *   addresses, err = net.resolve_all("localhost")
 *   if err == nil { println(addresses) }
 *@end
 */

/* TCP client */
GraySocket gray_net_dial(GrayArena *arena, GrayString host, int64_t port);
/* Internal HTTP transport. Deadlines use monotonic milliseconds. */
int gray_net_wait_until(int fd, bool writing, int64_t deadline);
GraySocket gray_net_dial_until(GrayString host, int64_t port, int64_t deadline);
int64_t gray_net_send_until(GraySocket sock, GrayString data, int64_t deadline);
GrayString gray_net_recv_until(GrayArena *arena, GraySocket sock, int64_t maximum_bytes, int *error_number, int64_t deadline);
void gray_net_close(GraySocket sock);

/* Members of a Socket or Listener value, read by generated code. */
GrayString gray_member_Socket_remote_host(GraySocket sock);
int64_t gray_member_Socket_remote_port(GraySocket sock);
bool gray_member_Socket_is_open(GraySocket sock);
GrayString gray_member_Listener_host(GraySocket listener);
int64_t gray_member_Listener_port(GraySocket listener);
bool gray_member_Listener_is_open(GraySocket listener);

/* Removes sock from the table and returns its descriptor, which the caller
 * now owns, or -1 for a dead handle. */
int gray_net_detach(GraySocket sock);

/* Send/receive raw data */
int64_t gray_net_send(GraySocket sock, GrayString data);
/* Like gray_net_recv; an empty result sets *error_number to the system error,
 * or 0 when the peer closed cleanly. */
GrayString gray_net_recv_status(GrayArena *arena, GraySocket sock, int64_t maximum_bytes, int *error_number);
GrayString gray_net_recv(GrayArena *arena, GraySocket sock, int64_t maximum_bytes);

/* TCP server */
GraySocket gray_net_listen(GrayArena *arena, int64_t port, GrayString host);
GraySocket gray_net_accept(GrayArena *arena, GraySocket listener);

/* Socket options */
void gray_net_set_timeout(GraySocket sock, int64_t milliseconds);

/* DNS resolution */
GrayString gray_net_resolve(GrayArena *arena, GrayString hostname);

/* _result variants */
typedef struct { GraySocket v0; GrayError *v1; } GrayResult_socket;

GrayResult_socket gray_net_dial_config_result(GrayArena *arena, GrayString host, int64_t port, GraySocketConfig config);
GrayResult_socket gray_net_accept_config_result(GrayArena *arena, GraySocket listener, GraySocketConfig config);
GrayResult_socket gray_net_dial_result(GrayArena *arena, GrayString host, int64_t port);
GrayResult_socket gray_net_listen_config_result(GrayArena *arena, GrayListenerConfig config);
GrayResult_socket gray_net_listen_result(GrayArena *arena, int64_t port, GrayString host);
GrayResult_socket gray_net_accept_result(GrayArena *arena, GraySocket listener);
GrayResult_i64 gray_net_send_result(GrayArena *arena, GraySocket sock, GrayString data);
GrayResult_string gray_net_recv_result(GrayArena *arena, GraySocket sock, int64_t maximum_bytes);
GrayResult_string gray_net_receive_line_result(GrayArena *arena, GraySocket sock, int64_t maximum_bytes);
GrayResult_array gray_net_resolve_all_result(GrayArena *arena, GrayString hostname);
GrayResult_string gray_net_resolve_result(GrayArena *arena, GrayString hostname);

#endif
