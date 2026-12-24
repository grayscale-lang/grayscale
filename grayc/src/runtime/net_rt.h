/*
 * net_rt.h — Socket portability layer for the networking stdlib modules.
 *
 * Include this instead of <sys/socket.h> and friends. It maps the BSD socket
 * surface the modules use onto Winsock2, so net.c, server.c, and http.c stay
 * written against one API.
 *
 * Author:  Aristomedes (@Aristomedes)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAY_NET_RT_H
#define GRAY_NET_RT_H

#include "platform_rt.h"
#include <errno.h>

#if GRAY_RUNTIME_WINDOWS

/* winsock2.h must precede windows.h, which win32.h pulls in. */
#include <winsock2.h>
#include <ws2tcpip.h>
#include "win32.h"
#include <errno.h>

typedef int gray_socklen_t;

#define gray_sock_close closesocket
#define GRAY_SHUTDOWN_WRITE SD_SEND

/* Winsock's SO_RCVTIMEO and SO_SNDTIMEO take a DWORD count of milliseconds,
 * not the struct timeval that POSIX expects. Passing a timeval here silently
 * configures a nonsense timeout. */
#define GRAY_SOCK_TIMEOUT_TYPE DWORD
#define gray_sock_timeout_value(milliseconds, out) (*(out) = (DWORD)((milliseconds) > UINT32_MAX ? UINT32_MAX : (milliseconds)))
#define gray_sock_timeout_arg(timeout) ((const char *)&(timeout))

#define GRAY_SEND_FLAGS 0
static inline void gray_sock_suppress_sigpipe(int file_descriptor) { (void)file_descriptor; }

/* Winsock reports a failed call through WSAGetLastError; this carries the
 * failures a bind or listen can end with over to errno. */
static inline void gray_sock_set_errno(void) {
    switch (WSAGetLastError()) {
        case WSAEAFNOSUPPORT: case WSAEPROTONOSUPPORT: errno = ENOSYS; break;
        case WSAEADDRINUSE:    errno = EADDRINUSE; break;
        case WSAEADDRNOTAVAIL: errno = EADDRNOTAVAIL; break;
        case WSAEACCES:        errno = EACCES; break;
        case WSAEMFILE:        errno = EMFILE; break;
        default:               errno = EIO; break;
    }
}

/* Wakes the calls other threads are blocked in on a socket being closed.
 * Returns true if the descriptor still has to be closed. Only closesocket wakes
 * a blocked accept here. */
static inline bool gray_sock_interrupt(int file_descriptor) {
    shutdown(file_descriptor, SD_BOTH);
    closesocket(file_descriptor);
    return false;
}

/* Winsock needs process-wide initialization before any socket call, and every
 * public entry point in these modules may be the first one reached. */
static inline void gray_net_startup(void) {
    static volatile LONG started = 0;
    if (InterlockedCompareExchange(&started, 1, 0) == 0) {
        WSADATA winsock_data;
        WSAStartup(MAKEWORD(2, 2), &winsock_data);
    }
}

#else /* POSIX */

#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

typedef socklen_t gray_socklen_t;

#define gray_sock_close close
#define GRAY_SHUTDOWN_WRITE SHUT_WR

#define GRAY_SOCK_TIMEOUT_TYPE struct timeval
#define gray_sock_timeout_value(milliseconds, out)                                                           \
    do {                                                                                           \
        (out)->tv_sec = (milliseconds) / 1000;                                                               \
        (out)->tv_usec = ((milliseconds) % 1000) * 1000;                                                     \
    } while (0)
#define gray_sock_timeout_arg(timeout) (&(timeout))

static inline void gray_net_startup(void) {}

/* A failed socket call has already set errno. */
static inline void gray_sock_set_errno(void) {
    if (errno == EAFNOSUPPORT || errno == EPROTONOSUPPORT) errno = ENOSYS;
}

/* Wakes the calls other threads are blocked in on a socket being closed.
 * Returns true if the descriptor still has to be closed. shutdown wakes them,
 * except an accept on macOS and the BSDs, which wakes when the descriptor stops
 * naming the socket: pointing it at /dev/null does that without freeing the
 * number for another socket to take. */
static inline bool gray_sock_interrupt(int file_descriptor) {
    shutdown(file_descriptor, SHUT_RDWR);
    int null_descriptor = open("/dev/null", O_RDWR);
    if (null_descriptor >= 0) {
        dup2(null_descriptor, file_descriptor);
        close(null_descriptor);
    }
    return true;
}

/* A write to a peer that has gone must come back as an error, not kill the
 * process with SIGPIPE. Linux takes a per-call flag; macOS and the BSDs take a
 * per-socket option, set before each write. */
#ifdef MSG_NOSIGNAL
#define GRAY_SEND_FLAGS MSG_NOSIGNAL
static inline void gray_sock_suppress_sigpipe(int file_descriptor) { (void)file_descriptor; }
#else
#define GRAY_SEND_FLAGS 0
static inline void gray_sock_suppress_sigpipe(int file_descriptor) {
#ifdef SO_NOSIGPIPE
    int enabled = 1;
    setsockopt(file_descriptor, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled));
#else
    (void)file_descriptor;
#endif
}
#endif

#endif

/* Winsock SO_REUSEADDR permits overlapping live listeners. Keep normal
 * binding for reuse and request exclusive ownership when reuse is off. */
static inline int gray_sock_prepare_listener(int fd, bool reuse) {
#if GRAY_RUNTIME_WINDOWS
    if (reuse) return 0;
    int option = 1;
    return setsockopt(fd, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&option, sizeof(option));
#else
    int option = reuse ? 1 : 0;
    return setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&option, sizeof(option));
#endif
}

/* Never rely on the platform default or silently accept the opposite mode. */
static inline bool gray_sock_ipv6_mode(int fd, bool dual_stack) {
#ifdef IPV6_V6ONLY
    int requested = dual_stack ? 0 : 1;
    int actual = -1;
    gray_socklen_t size = sizeof(actual);
    return setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&requested, sizeof(requested)) == 0 &&
           getsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, (char *)&actual, &size) == 0 && actual == requested;
#else
    (void)fd;
    (void)dual_stack;
    return false;
#endif
}

/* Deadline-bound sockets stay nonblocking. Wait only for the
 * remaining budget and translate Winsock's pending-operation errors. */
static inline bool gray_sock_set_nonblocking(int fd, bool enable) {
#if GRAY_RUNTIME_WINDOWS
    u_long enabled = enable ? 1 : 0;
    return ioctlsocket(fd, FIONBIO, &enabled) == 0;
#else
    int flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && fcntl(fd, F_SETFL, enable ? flags | O_NONBLOCK : flags & ~O_NONBLOCK) == 0;
#endif
}

static inline bool gray_sock_nonblocking(int fd) {
    return gray_sock_set_nonblocking(fd, true);
}

static inline int gray_sock_io_error(void) {
#if GRAY_RUNTIME_WINDOWS
    switch (WSAGetLastError()) {
        case WSAEAFNOSUPPORT: case WSAEPROTONOSUPPORT: return ENOSYS;
        case WSAEWOULDBLOCK: return EAGAIN;
        case WSAEINPROGRESS: return EINPROGRESS;
        case WSAETIMEDOUT: return ETIMEDOUT;
        case WSAECONNREFUSED: return ECONNREFUSED;
        case WSAECONNRESET: return ECONNRESET;
        case WSAEINTR: return EINTR;
        default: return EIO;
    }
#else
    return errno == EAFNOSUPPORT || errno == EPROTONOSUPPORT ? ENOSYS : errno;
#endif
}

static inline int gray_sock_wait(int fd, bool writing, int ms) {
#if GRAY_RUNTIME_WINDOWS
    fd_set ready, errors;
    FD_ZERO(&ready);
    FD_ZERO(&errors);
    FD_SET((SOCKET)fd, &ready);
    FD_SET((SOCKET)fd, &errors);
    struct timeval timeout = {ms / 1000, (ms % 1000) * 1000};
    int result = select(0, writing ? NULL : &ready, writing ? &ready : NULL, &errors, &timeout);
    if (result < 0) errno = gray_sock_io_error();
    return result;
#else
    struct pollfd item = {fd, writing ? POLLOUT : POLLIN, 0};
    return poll(&item, 1, ms);
#endif
}

static inline int gray_sock_connect_error(int fd) {
    int error = 0;
    gray_socklen_t size = sizeof(error);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, (void *)&error, &size) != 0) return gray_sock_io_error();
#if GRAY_RUNTIME_WINDOWS
    if (error) {
        WSASetLastError(error);
        return gray_sock_io_error();
    }
#endif
    return error;
}

#endif
