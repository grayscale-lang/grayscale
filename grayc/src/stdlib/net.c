/*
 * net.c — Implementation of the net stdlib module.
 * Low-level TCP and UDP networking using POSIX sockets, providing
 * connect, listen, accept, send, and receive operations.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#include "net.h"
#include <time.h>
#include <string.h>
#include <stdio.h>
#include "../runtime/net_rt.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>

#define GRAY_NET_MAX_RECEIVE_BUFFER_SIZE     1048576
#define GRAY_NET_LINE_READ_SIZE   4096
#define GRAY_NET_MAX_PORT         65535
/* In place of a system error number: the handle is closed. */
#define GRAY_NET_HANDLE_CLOSED    (-1)

/* The open sockets. A handle is a slot index and that slot's generation, so a
 * handle to a closed socket matches nothing, even once the slot and the
 * descriptor number are reused. A descriptor is closed only when no call is
 * using it. */
typedef struct {
    int file_descriptor;
    uint32_t generation;
    int32_t users;
    int32_t next_free;
    bool open;
    bool close_descriptor;
} NetSlot;

static pthread_mutex_t net_table_lock = PTHREAD_MUTEX_INITIALIZER;
static NetSlot *net_slots = NULL;
static int32_t net_slot_count = 0;
static int32_t net_slot_capacity = 0;
static int32_t net_free_slot = -1;


/* Bytes read past a line end by receive_line, kept per socket until the next
 * receive or receive_line takes them. An entry exists only while it holds
 * bytes, so a socket that never leaves any costs nothing. */
typedef struct {
    uint64_t id;
    char *data;
    int32_t length;
} NetPending;

static pthread_mutex_t net_pending_lock = PTHREAD_MUTEX_INITIALIZER;
static NetPending *net_pending_entries = NULL;
static int32_t net_pending_count = 0;
static int32_t net_pending_capacity = 0;

/* Removes and returns the bytes held for a socket (NULL when none). */
static char *net_pending_take(uint64_t id, int32_t *length) {
    char *data = NULL;
    *length = 0;
    pthread_mutex_lock(&net_pending_lock);
    for (int32_t i = 0; i < net_pending_count; i++) {
        if (net_pending_entries[i].id != id) continue;
        data = net_pending_entries[i].data;
        *length = net_pending_entries[i].length;
        net_pending_entries[i] = net_pending_entries[--net_pending_count];
        break;
    }
    pthread_mutex_unlock(&net_pending_lock);
    return data;
}

/* realloc for received data that panics instead of returning NULL. */
static void *net_reallocate(void *pointer, size_t size) {
    void *resized = realloc(pointer, size);
    if (!resized) gray_panic_code("P0179", "net: out of memory buffering received data");
    return resized;
}

/* Hands data (malloc'd, length bytes) to a socket; an empty buffer is freed. */
static void net_pending_store(uint64_t id, char *data, int32_t length) {
    if (length == 0) {
        free(data);
        return;
    }
    pthread_mutex_lock(&net_pending_lock);
    if (net_pending_count == net_pending_capacity) {
        net_pending_capacity = net_pending_capacity ? net_pending_capacity * 2 : 8;
        net_pending_entries = net_reallocate(net_pending_entries, sizeof(NetPending) * (size_t)net_pending_capacity);
    }
    net_pending_entries[net_pending_count++] = (NetPending){id, data, length};
    pthread_mutex_unlock(&net_pending_lock);
}

static void net_pending_discard(uint64_t id) {
    int32_t length;
    free(net_pending_take(id, &length));
}

/* The slot a handle names while it is open, else NULL. Needs net_table_lock. */
static NetSlot *net_slot_of(uint64_t id) {
    uint32_t index = (uint32_t)id;
    if (index == 0 || index > (uint32_t)net_slot_count) return NULL;
    NetSlot *slot = &net_slots[index - 1];
    return slot->open && slot->generation == (uint32_t)(id >> 32) ? slot : NULL;
}

/* Returns a slot nothing uses to the free list. Needs net_table_lock. */
static void net_slot_free(NetSlot *slot) {
    slot->next_free = net_free_slot;
    net_free_slot = (int32_t)(slot - net_slots);
}

/* A handle for an open descriptor. */
static GraySocket net_register(int file_descriptor) {
    pthread_mutex_lock(&net_table_lock);
    int32_t index = net_free_slot;
    if (index >= 0) {
        net_free_slot = net_slots[index].next_free;
    } else {
        if (net_slot_count == net_slot_capacity) {
            int32_t capacity = net_slot_capacity ? net_slot_capacity * 2 : 16;
            NetSlot *slots = realloc(net_slots, sizeof(NetSlot) * (size_t)capacity);
            if (!slots) {
                pthread_mutex_unlock(&net_table_lock);
                gray_sock_close(file_descriptor);
                gray_panic_code("P0182", "net: out of memory tracking sockets");
            }
            net_slots = slots;
            net_slot_capacity = capacity;
        }
        index = net_slot_count++;
        net_slots[index].generation = 0;
    }
    NetSlot *slot = &net_slots[index];
    slot->file_descriptor = file_descriptor;
    slot->generation++;
    slot->users = 0;
    slot->open = true;
    slot->close_descriptor = false;
    GraySocket sock = {((uint64_t)slot->generation << 32) | (uint32_t)(index + 1)};
    pthread_mutex_unlock(&net_table_lock);
    return sock;
}

/* Starts a call on a socket: false for a dead handle, otherwise the descriptor
 * stays open until net_release. */
static bool net_acquire(GraySocket sock, int *file_descriptor) {
    pthread_mutex_lock(&net_table_lock);
    NetSlot *slot = net_slot_of(sock.id);
    if (slot) {
        slot->users++;
        *file_descriptor = slot->file_descriptor;
    }
    pthread_mutex_unlock(&net_table_lock);
    return slot != NULL;
}

/* Ends a call. Returns true if the socket was closed while it ran. */
static bool net_release(GraySocket sock) {
    pthread_mutex_lock(&net_table_lock);
    /* The slot cannot be reused while this call holds it. */
    NetSlot *slot = &net_slots[(uint32_t)sock.id - 1];
    bool closed = !slot->open;
    if (--slot->users == 0 && closed) {
        if (slot->close_descriptor) gray_sock_close(slot->file_descriptor);
        net_slot_free(slot);
    }
    pthread_mutex_unlock(&net_table_lock);
    /* A line read may have stored bytes after the close discarded them. */
    if (closed) net_pending_discard(sock.id);
    return closed;
}

int gray_net_detach(GraySocket sock) {
    int file_descriptor = -1;
    pthread_mutex_lock(&net_table_lock);
    NetSlot *slot = net_slot_of(sock.id);
    if (slot && slot->users == 0) {
        file_descriptor = slot->file_descriptor;
        slot->open = false;
        net_slot_free(slot);
    }
    pthread_mutex_unlock(&net_table_lock);
    return file_descriptor;
}

/* The resolver and bind address read a host up to its first NUL, and the
 * buffer cuts anything longer, so either would silently use a different host
 * than the one the program checked. */
static void net_host_cstring(GrayString host, char *buffer, size_t buffer_size) {
    if (host.len > 0 && memchr(host.data, '\0', (size_t)host.len))
        gray_panic_code("P0165", "net: a host contains an embedded null byte");
    if ((size_t)host.len >= buffer_size)
        gray_panic_code("P0166", "net: a host is longer than the maximum hostname length");
    gray_cstr(host, buffer, buffer_size);
}

int gray_net_wait_until(int fd, bool writing, int64_t deadline) {
    for (;;) {
        int64_t left = deadline - (int64_t)(gray_runtime_uptime() * 1000);
        if (left <= 0) return ETIMEDOUT;
        int ready = gray_sock_wait(fd, writing, left > INT32_MAX ? INT32_MAX : (int)left);
        if (ready > 0) return 0;
        if (ready < 0 && errno != EINTR) return errno;
    }
}

typedef union {
    struct sockaddr any;
    struct sockaddr_in v4;
    struct sockaddr_in6 v6;
} NetAddress;

static gray_socklen_t address_size(int family) {
    return family == AF_INET6 ? sizeof(struct sockaddr_in6) : sizeof(struct sockaddr_in);
}

static void address_set_port(NetAddress *address, int64_t port) {
    if (address->any.sa_family == AF_INET6) address->v6.sin6_port = htons((uint16_t)port);
    else address->v4.sin_port = htons((uint16_t)port);
}

static bool same_address(const NetAddress *a, const NetAddress *b) {
    if (a->any.sa_family != b->any.sa_family) return false;
    if (a->any.sa_family == AF_INET6)
        return a->v6.sin6_scope_id == b->v6.sin6_scope_id &&
               !memcmp(&a->v6.sin6_addr, &b->v6.sin6_addr, sizeof(a->v6.sin6_addr));
    return a->v4.sin_addr.s_addr == b->v4.sin_addr.s_addr;
}

static GrayString address_text(GrayArena *arena, const NetAddress *address) {
    char text[INET6_ADDRSTRLEN];
    int family = address->any.sa_family;
    const void *ip = family == AF_INET6 ? (const void *)&address->v6.sin6_addr : (const void *)&address->v4.sin_addr;
    if (!inet_ntop(family, ip, text, sizeof(text))) return gray_string_lit("");
    return gray_string_new(arena, text, (int32_t)strlen(text));
}

/* Keep one owned list in resolver order for both lookups and dialing. */
typedef struct {
    NetAddress *items;
    size_t count;
} NetAddresses;

static int lookup_addresses(const char *name, NetAddresses *out) {
    struct addrinfo hints = {0}, *results = NULL;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(name, NULL, &hints, &results) != 0 || !results) return ENOENT;

    size_t count = 0;
    for (struct addrinfo *it = results; it; it = it->ai_next) count++;
    out->items = calloc(count, sizeof(*out->items));
    if (!out->items) { freeaddrinfo(results); return ENOMEM; }
    for (struct addrinfo *it = results; it; it = it->ai_next) {
        if ((it->ai_family != AF_INET && it->ai_family != AF_INET6) || !it->ai_addr ||
            it->ai_addrlen < address_size(it->ai_family)) continue;
        NetAddress entry = {0};
        memcpy(&entry, it->ai_addr, address_size(it->ai_family));
        size_t i = 0;
        while (i < out->count && !same_address(&out->items[i], &entry)) i++;
        if (i == out->count) out->items[out->count++] = entry;
    }
    freeaddrinfo(results);
    return out->count ? 0 : ENOENT;
}

/* getaddrinfo has no portable timeout. A late lookup owns its input and
 * frees its own result. It never opens a socket or touches caller memory. */
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t ready;
    bool done, abandoned;
    char host[GRAY_NET_HOST_BUFFER_SIZE];
    NetAddresses addresses;
    int error;
} TimedLookup;

static void lookup_free(TimedLookup *job) {
    free(job->addresses.items);
    pthread_cond_destroy(&job->ready);
    pthread_mutex_destroy(&job->lock);
    free(job);
}

static void *lookup_host(void *context) {
    TimedLookup *job = context;
    job->error = lookup_addresses(job->host, &job->addresses);
    pthread_mutex_lock(&job->lock);
    bool abandoned = job->abandoned;
    job->done = true;
    pthread_cond_signal(&job->ready);
    pthread_mutex_unlock(&job->lock);
    if (abandoned) lookup_free(job);
    return NULL;
}

static int resolve_until(GrayString host, int64_t deadline, NetAddresses *addresses) {
    char name[GRAY_NET_HOST_BUFFER_SIZE];
    net_host_cstring(host, name, sizeof(name));
    if (!name[0]) return ENOENT;
    NetAddress literal = {0};
    if (inet_pton(AF_INET, name, &literal.v4.sin_addr) == 1) literal.v4.sin_family = AF_INET;
    else if (inet_pton(AF_INET6, name, &literal.v6.sin6_addr) == 1) literal.v6.sin6_family = AF_INET6;
    else if (strpbrk(name, ":[]")) return EINVAL;
    if (literal.any.sa_family) {
        addresses->items = malloc(sizeof(literal));
        if (!addresses->items) return ENOMEM;
        addresses->items[0] = literal;
        addresses->count = 1;
        return 0;
    }
    if (!deadline) return lookup_addresses(name, addresses);
    TimedLookup *job = calloc(1, sizeof(*job));
    if (!job) return ENOMEM;
    strcpy(job->host, name);
    int error = pthread_mutex_init(&job->lock, NULL);
    if (error) { free(job); return error; }
    error = pthread_cond_init(&job->ready, NULL);
    if (error) { pthread_mutex_destroy(&job->lock); free(job); return error; }
    pthread_t worker;
    error = pthread_create(&worker, NULL, lookup_host, job);
    if (error) { lookup_free(job); return error; }
    pthread_detach(worker);
    pthread_mutex_lock(&job->lock);
    while (!job->done) {
        int64_t left = deadline - (int64_t)(gray_runtime_uptime() * 1000);
        if (left <= 0) { error = ETIMEDOUT; break; }
        if (left > 1000) left = 1000;
        /* pthread_cond_timedwait uses an absolute wall-clock time. Keep
         * the budget on the monotonic runtime clock across wakeups. */
        struct timespec wake;
        clock_gettime(CLOCK_REALTIME, &wake);
        wake.tv_nsec += (long)left * 1000000;
        wake.tv_sec += wake.tv_nsec / 1000000000;
        wake.tv_nsec %= 1000000000;
        error = pthread_cond_timedwait(&job->ready, &job->lock, &wake);
        if (error && error != ETIMEDOUT) break;
    }
    bool done = job->done;
    if (done) {
        *addresses = job->addresses;
        job->addresses.items = NULL;
        error = job->error;
    } else job->abandoned = true;
    pthread_mutex_unlock(&job->lock);
    if (done) lookup_free(job);
    return error;
}

static int connect_address(NetAddress address, int64_t deadline, GraySocket *sock) {
    int fd = socket(address.any.sa_family, SOCK_STREAM, 0);
    if (fd < 0) return gray_sock_io_error();
    int error = 0;
    if (deadline && !gray_sock_nonblocking(fd)) error = gray_sock_io_error();
    else if (connect(fd, &address.any, address_size(address.any.sa_family)) != 0) {
        error = gray_sock_io_error();
        if (deadline && (error == EINPROGRESS || error == EAGAIN || error == EWOULDBLOCK)) {
            error = gray_net_wait_until(fd, true, deadline);
            if (!error) error = gray_sock_connect_error(fd);
        }
    }
    if (!error && deadline && (int64_t)(gray_runtime_uptime() * 1000) >= deadline) error = ETIMEDOUT;
    if (error) gray_sock_close(fd);
    else *sock = net_register(fd);
    return error;
}

static GraySocket dial_addresses(GrayString host, int64_t port, int64_t deadline) {
    gray_net_startup();
    GraySocket sock = {0};
    if (port < 1 || port > GRAY_NET_MAX_PORT) { errno = EINVAL; return sock; }
    NetAddresses addresses = {0};
    int error = resolve_until(host, deadline, &addresses);
    if (!error) {
        for (size_t i = 0; i < addresses.count; i++) {
            int64_t until = 0;
            if (deadline) {
                int64_t now = (int64_t)(gray_runtime_uptime() * 1000);
                if (now >= deadline) { error = ETIMEDOUT; break; }
                /* Redistribute unused time after each early failure. Round up
                 * so even a sub-millisecond share gets a bounded attempt. */
                int64_t remaining = deadline - now;
                int64_t attempts = (int64_t)(addresses.count - i);
                until = now + 1 + (remaining - 1) / attempts;
            }
            address_set_port(&addresses.items[i], port);
            error = connect_address(addresses.items[i], until, &sock);
            if (!error) break;
        }
    }
    free(addresses.items);
    if (error) {
        if (deadline && (int64_t)(gray_runtime_uptime() * 1000) >= deadline) error = ETIMEDOUT;
        errno = error;
    }
    return sock;
}

GraySocket gray_net_dial_until(GrayString host, int64_t port, int64_t deadline) {
    if (deadline <= 0) { errno = ETIMEDOUT; return (GraySocket){0}; }
    return dial_addresses(host, port, deadline);
}

GraySocket gray_net_dial(GrayArena *arena, GrayString host, int64_t port) {
    (void)arena;
    return dial_addresses(host, port, 0);
}

void gray_net_close(GraySocket sock) {
    pthread_mutex_lock(&net_table_lock);
    NetSlot *slot = net_slot_of(sock.id);
    if (slot) {
        slot->open = false;
        if (slot->users == 0) {
            gray_sock_close(slot->file_descriptor);
            net_slot_free(slot);
        } else {
            slot->close_descriptor = gray_sock_interrupt(slot->file_descriptor);
        }
    }
    pthread_mutex_unlock(&net_table_lock);
    if (slot) net_pending_discard(sock.id);
}

/* Writes all of data, looping over short writes. Returns 0 on success, else
 * the system error or GRAY_NET_HANDLE_CLOSED; *written holds the bytes sent. */
static int net_send_all(GraySocket sock, GrayString data, int64_t *written, int64_t deadline) {
    *written = 0;
    int file_descriptor;
    if (!net_acquire(sock, &file_descriptor)) return GRAY_NET_HANDLE_CLOSED;
    int error_number = data.data ? 0 : EINVAL;
    gray_sock_suppress_sigpipe(file_descriptor);
    while (!error_number && *written < data.len) {
        if (deadline && (error_number = gray_net_wait_until(file_descriptor, true, deadline)) != 0) break;
        int64_t sent = (int64_t)send(file_descriptor, data.data + *written, (int)(data.len - *written), GRAY_SEND_FLAGS);
        if (sent >= 0) *written += sent;
        else {
            int failure = gray_sock_io_error();
            if (failure != EINTR && !(deadline && (failure == EAGAIN || failure == EWOULDBLOCK))) error_number = failure;
        }
    }
    if (net_release(sock) && error_number) error_number = GRAY_NET_HANDLE_CLOSED;
    return error_number;
}

int64_t gray_net_send(GraySocket sock, GrayString data) {
    return gray_net_send_until(sock, data, 0);
}

int64_t gray_net_send_until(GraySocket sock, GrayString data, int64_t deadline) {
    int64_t written;
    int error_number = net_send_all(sock, data, &written, deadline);
    if (error_number > 0) errno = error_number;
    return error_number ? -1 : written;
}

/* The body of a receive on an acquired socket. */
static GrayString net_receive(GrayArena *arena, uint64_t id, int file_descriptor, int64_t maximum_bytes,
                              int *error_number, int64_t deadline) {
    if (maximum_bytes <= 0) return (GrayString){"", 0};

    int32_t pending_length;
    char *pending = net_pending_take(id, &pending_length);
    if (pending) {
        int32_t taken = pending_length < maximum_bytes ? pending_length : (int32_t)maximum_bytes;
        GrayString result = gray_string_new(arena, pending, taken);
        memmove(pending, pending + taken, (size_t)(pending_length - taken));
        net_pending_store(id, pending, pending_length - taken);
        return result;
    }

    size_t buffer_size = (size_t)maximum_bytes;
    if (buffer_size > GRAY_NET_MAX_RECEIVE_BUFFER_SIZE) buffer_size = GRAY_NET_MAX_RECEIVE_BUFFER_SIZE; /* cap at 1MB */
    char *buffer = gray_arena_alloc_uninitialized(arena, buffer_size + 1);

    int64_t bytes_received;
    for (;;) {
        if (deadline && (*error_number = gray_net_wait_until(file_descriptor, false, deadline)) != 0)
            return (GrayString){"", 0};
        bytes_received = (int64_t)recv(file_descriptor, buffer, (int)buffer_size, 0);
        if (bytes_received >= 0) break;
        errno = gray_sock_io_error();
        if (errno != EINTR && !(deadline && (errno == EAGAIN || errno == EWOULDBLOCK))) break;
    }
    if (bytes_received <= 0) {
        if (bytes_received < 0) *error_number = errno;
        return (GrayString){"", 0};
    }

    buffer[bytes_received] = '\0';
    return (GrayString){buffer, (int32_t)bytes_received};
}

/* Reads up to maximum_bytes. An empty result sets *error_number to the system
 * error that ended the read, GRAY_NET_HANDLE_CLOSED, or 0 when the peer closed
 * cleanly. */
GrayString gray_net_recv_status(GrayArena *arena, GraySocket sock, int64_t maximum_bytes, int *error_number) {
    return gray_net_recv_until(arena, sock, maximum_bytes, error_number, 0);
}

GrayString gray_net_recv_until(GrayArena *arena, GraySocket sock, int64_t maximum_bytes, int *error_number, int64_t deadline) {
    *error_number = 0;
    int file_descriptor;
    if (!net_acquire(sock, &file_descriptor)) {
        *error_number = GRAY_NET_HANDLE_CLOSED;
        return (GrayString){"", 0};
    }
    GrayString result = net_receive(arena, sock.id, file_descriptor, maximum_bytes, error_number, deadline);
    if (net_release(sock) && result.len == 0) *error_number = GRAY_NET_HANDLE_CLOSED;
    return result;
}

GrayString gray_net_recv(GrayArena *arena, GraySocket sock, int64_t maximum_bytes) {
    int error_number;
    return gray_net_recv_status(arena, sock, maximum_bytes, &error_number);
}

/* Accepts one connection. On failure returns the zero handle and sets
 * *error_number to the system error or GRAY_NET_HANDLE_CLOSED. */
static GraySocket net_accept(GraySocket listener, int *error_number) {
    GraySocket sock = {0};
    int listener_descriptor;
    *error_number = GRAY_NET_HANDLE_CLOSED;
    if (!net_acquire(listener, &listener_descriptor)) return sock;

    NetAddress client_addr;
    gray_socklen_t client_length = sizeof(client_addr);
    int file_descriptor = accept(listener_descriptor, (struct sockaddr *)&client_addr, &client_length);
    *error_number = file_descriptor < 0 ? errno : 0;
    if (net_release(listener)) {
        if (file_descriptor >= 0) gray_sock_close(file_descriptor);
        *error_number = GRAY_NET_HANDLE_CLOSED;
        return sock;
    }
    return file_descriptor < 0 ? sock : net_register(file_descriptor);
}

GraySocket gray_net_accept(GrayArena *arena, GraySocket listener) {
    (void)arena;
    int error_number;
    return net_accept(listener, &error_number);
}

static int socket_timeout(int fd, int option, int64_t milliseconds) {
    GRAY_SOCK_TIMEOUT_TYPE value;
    gray_sock_timeout_value(milliseconds, &value);
    if (setsockopt(fd, SOL_SOCKET, option, gray_sock_timeout_arg(value), sizeof(value)) != 0)
        return gray_sock_io_error();
    return 0;
}

void gray_net_set_timeout(GraySocket sock, int64_t milliseconds) {
    int file_descriptor;
    if (!net_acquire(sock, &file_descriptor)) return;
    socket_timeout(file_descriptor, SO_RCVTIMEO, milliseconds);
    socket_timeout(file_descriptor, SO_SNDTIMEO, milliseconds);
    net_release(sock);
}

GrayResult_array gray_net_resolve_all_result(GrayArena *arena, GrayString hostname) {
    gray_net_startup();
    NetAddresses addresses = {0};
    int error = resolve_until(hostname, 0, &addresses);
    GrayResult_array result = {gray_array_new(arena, sizeof(GrayString), 1, GRAY_ELEM_STRING), NULL};
    for (size_t i = 0; i < addresses.count; i++) {
        GrayString ip = address_text(arena, &addresses.items[i]);
        if (!ip.len) continue;
        gray_array_push(arena, &result.v0, &ip, __FILE__, __LINE__);
    }
    free(addresses.items);
    if (!result.v0.len)
        result.v1 = gray_error_new(arena, error ? gray_errno_code(error) : GRAY_ERR_NotFound,
            gray_string_format(arena, "cannot resolve '%.*s'", hostname.len, hostname.data));
    return result;
}

GrayString gray_net_resolve(GrayArena *arena, GrayString hostname) {
    return gray_net_resolve_result(arena, hostname).v0;
}

/* _result variants */

static GrayResult_socket invalid_socket_config(GrayArena *arena) {
    return (GrayResult_socket){{0}, gray_error_new(arena, GRAY_ERR_InvalidInput,
        gray_string_lit("socket timeouts must be nonnegative"))};
}

/* The handle is private until all options succeed. HTTP keeps its timed
 * sockets nonblocking, but a public Socket uses blocking send and receive. */
static GrayResult_socket configure_socket(GrayArena *arena, GraySocket sock, GraySocketConfig config, bool timed) {
    int fd;
    if (!net_acquire(sock, &fd))
        return (GrayResult_socket){{0}, gray_error_new(arena, GRAY_ERR_Closed, gray_string_lit("socket closed"))};
    int error = 0;
    int enabled = 1;
    if (timed && !gray_sock_set_nonblocking(fd, false)) error = gray_sock_io_error();
    if (!error && config.read_timeout_ms) error = socket_timeout(fd, SO_RCVTIMEO, config.read_timeout_ms);
    if (!error && config.write_timeout_ms) error = socket_timeout(fd, SO_SNDTIMEO, config.write_timeout_ms);
    if (!error && config.keep_alive && setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, (const char *)&enabled, sizeof(enabled)) != 0)
        error = gray_sock_io_error();
    if (!error && config.no_delay && setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (const char *)&enabled, sizeof(enabled)) != 0)
        error = gray_sock_io_error();
    net_release(sock);
    if (!error) return (GrayResult_socket){sock, NULL};
    gray_net_close(sock);
    return (GrayResult_socket){{0}, gray_error_new(arena, gray_errno_code(error), gray_string_lit("cannot configure socket"))};
}

GrayResult_socket gray_net_dial_result(GrayArena *arena, GrayString host, int64_t port) {
    return gray_net_dial_config_result(arena, host, port, (GraySocketConfig){0});
}

GrayResult_socket gray_net_dial_config_result(GrayArena *arena, GrayString host, int64_t port, GraySocketConfig config) {
    if (config.connect_timeout_ms < 0 || config.read_timeout_ms < 0 || config.write_timeout_ms < 0)
        return invalid_socket_config(arena);
    GrayResult_socket result;
    if (config.connect_timeout_ms && port >= 1 && port <= GRAY_NET_MAX_PORT) {
        int64_t now = (int64_t)(gray_runtime_uptime() * 1000);
        int64_t deadline = config.connect_timeout_ms > INT64_MAX - now ? INT64_MAX : now + config.connect_timeout_ms;
        result.v0 = gray_net_dial_until(host, port, deadline);
    } else {
        result.v0 = gray_net_dial(arena, host, port);
    }
    if (result.v0.id == 0) {
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot connect to '%.*s:%lld'",
            host.len, host.data, (long long)port));
        return result;
    }
    return configure_socket(arena, result.v0, config, config.connect_timeout_ms != 0);
}

static GrayListenerConfig listener_defaults(int64_t port, GrayString host) {
    return (GrayListenerConfig){host, port, GRAY_NET_LISTEN_BACKLOG, true, false};
}

static GraySocket net_listen(GrayListenerConfig config) {
    GrayString host = config.host;
    int64_t port = config.port;
    gray_net_startup();
    GraySocket sock = {0};
    /* Port 0 asks the system for a free one. */
    if (port < 0 || port > GRAY_NET_MAX_PORT || config.backlog <= 0) {
        errno = EINVAL;
        return sock;
    }

    if (config.dual_stack) {
        char name[GRAY_NET_HOST_BUFFER_SIZE];
        net_host_cstring(host, name, sizeof(name));
        struct in6_addr ip;
        if (inet_pton(AF_INET6, name, &ip) != 1 || !IN6_IS_ADDR_UNSPECIFIED(&ip)) {
            errno = EINVAL;
            return sock;
        }
    }
    NetAddresses addresses = {0};
    int error = resolve_until(host, 0, &addresses);
    if (error) { free(addresses.items); errno = error; return sock; }
    NetAddress addr = addresses.items[0];
    free(addresses.items);
    address_set_port(&addr, port);
    int family = addr.any.sa_family;
    int file_descriptor = socket(family, SOCK_STREAM, 0);
    if (file_descriptor < 0) {
        gray_sock_set_errno();
        return sock;
    }
    if (family == AF_INET6 && !gray_sock_ipv6_mode(file_descriptor, config.dual_stack)) {
        gray_sock_close(file_descriptor);
        errno = ENOSYS;
        return sock;
    }

    /* Avoid narrowing a large positive request to a negative queue size. */
    int backlog = config.backlog > INT32_MAX ? INT32_MAX : (int)config.backlog;
    if (gray_sock_prepare_listener(file_descriptor, config.reuse_address) != 0 ||
        bind(file_descriptor, &addr.any, address_size(family)) != 0 ||
        listen(file_descriptor, backlog) != 0) {
        gray_sock_set_errno();
        int saved_errno = errno;
        gray_sock_close(file_descriptor);
        errno = saved_errno;
        return sock;
    }

    return net_register(file_descriptor);
}

GraySocket gray_net_listen(GrayArena *arena, int64_t port, GrayString host) {
    (void)arena;
    return net_listen(listener_defaults(port, host));
}

GrayResult_socket gray_net_listen_result(GrayArena *arena, int64_t port, GrayString host) {
    return gray_net_listen_config_result(arena, listener_defaults(port, host));
}

GrayResult_socket gray_net_listen_config_result(GrayArena *arena, GrayListenerConfig config) {
    GrayResult_socket result;
    result.v0 = net_listen(config);
    if (result.v0.id == 0) {
        result.v1 = gray_error_new(arena, gray_errno_code(errno), gray_string_format(arena, "cannot listen on %.*s:%lld",
            config.host.len, config.host.data, (long long)config.port));
    } else {
        result.v1 = NULL;
    }
    return result;
}

/* The Error for a call on a dead handle, or one closed while it ran. */
static GrayError *net_closed_error(GrayArena *arena) {
    return gray_error_new(arena, GRAY_ERR_Closed, gray_string_format(arena, "socket is closed"));
}

GrayResult_socket gray_net_accept_result(GrayArena *arena, GraySocket listener) {
    GrayResult_socket result;
    int error_number;
    result.v0 = net_accept(listener, &error_number);
    result.v1 = NULL;
    if (error_number == GRAY_NET_HANDLE_CLOSED) {
        result.v1 = net_closed_error(arena);
    } else if (error_number != 0) {
        result.v1 = gray_error_new(arena, gray_errno_code(error_number), gray_string_format(arena, "accept failed"));
    }
    return result;
}

GrayResult_socket gray_net_accept_config_result(GrayArena *arena, GraySocket listener, GraySocketConfig config) {
    if (config.read_timeout_ms < 0 || config.write_timeout_ms < 0) return invalid_socket_config(arena);
    GrayResult_socket result = gray_net_accept_result(arena, listener);
    if (result.v1) return result;
    return configure_socket(arena, result.v0, config, false);
}

GrayResult_i64 gray_net_send_result(GrayArena *arena, GraySocket sock, GrayString data) {
    GrayResult_i64 result;
    int error_number = net_send_all(sock, data, &result.v0, 0);
    if (error_number == EAGAIN || error_number == EWOULDBLOCK) error_number = ETIMEDOUT;
    result.v1 = NULL;
    if (error_number == GRAY_NET_HANDLE_CLOSED) {
        result.v1 = net_closed_error(arena);
    } else if (error_number != 0) {
        result.v1 = gray_error_new(arena, gray_errno_code(error_number), gray_string_format(arena, "send failed"));
    }
    return result;
}

/* The Error for a read that ended with error_number: 0 is a clean peer close. */
static GrayError *net_receive_error(GrayArena *arena, int error_number) {
    if (error_number == GRAY_NET_HANDLE_CLOSED) return net_closed_error(arena);
    if (error_number == 0)
        return gray_error_new(arena, GRAY_ERR_Closed, gray_string_format(arena, "connection closed by peer"));
    if (error_number == EAGAIN || error_number == EWOULDBLOCK || error_number == ETIMEDOUT) {
        /* The socket is blocking, so this is the set_timeout period elapsing. */
        return gray_error_new(arena, GRAY_ERR_Timeout, gray_string_format(arena, "receive timed out"));
    }
    return gray_error_new(arena, gray_errno_code(error_number), gray_string_format(arena, "receive failed"));
}

GrayResult_string gray_net_recv_result(GrayArena *arena, GraySocket sock, int64_t maximum_bytes) {
    GrayResult_string result;
    int error_number;
    result.v0 = gray_net_recv_status(arena, sock, maximum_bytes, &error_number);
    result.v1 = NULL;
    if (result.v0.len > 0) return result;
    /* A request for no bytes reads nothing and fails only on a dead handle. */
    if (maximum_bytes <= 0 && error_number == 0) return result;
    result.v1 = net_receive_error(arena, error_number);
    return result;
}

/* The body of receive_line on an acquired socket. */
static GrayResult_string net_receive_line(GrayArena *arena, uint64_t id, int file_descriptor,
                                          int64_t maximum_bytes) {
    GrayResult_string result = {{"", 0}, NULL};
    if (maximum_bytes < 0) maximum_bytes = 0;
    if (maximum_bytes > GRAY_NET_MAX_RECEIVE_BUFFER_SIZE) maximum_bytes = GRAY_NET_MAX_RECEIVE_BUFFER_SIZE;

    int32_t length;
    char *buffer = net_pending_take(id, &length);
    for (;;) {
        char *newline = length > 0 ? memchr(buffer, '\n', (size_t)length) : NULL;
        if (newline) {
            int32_t line_length = (int32_t)(newline - buffer);
            int32_t content_length = line_length > 0 && buffer[line_length - 1] == '\r' ? line_length - 1 : line_length;
            if (content_length > maximum_bytes) break;
            result.v0 = gray_string_new(arena, buffer, content_length);
            memmove(buffer, buffer + line_length + 1, (size_t)(length - line_length - 1));
            net_pending_store(id, buffer, length - line_length - 1);
            return result;
        }
        /* No terminator yet: the content plus a possible '\r' already exceeds the limit. */
        if (length > maximum_bytes + 1) break;

        buffer = net_reallocate(buffer, (size_t)length + GRAY_NET_LINE_READ_SIZE);
        int64_t received;
        do {
            received = (int64_t)recv(file_descriptor, buffer + length, GRAY_NET_LINE_READ_SIZE, 0);
            if (received < 0) errno = gray_sock_io_error();
        } while (received < 0 && errno == EINTR);
        if (received > 0) {
            length += (int32_t)received;
            continue;
        }
        if (received < 0) {
            result.v1 = net_receive_error(arena, errno);
        } else if (length > 0 && length <= maximum_bytes) {
            /* The peer closed after a partial line: that is the line. */
            result.v0 = gray_string_new(arena, buffer, length);
            free(buffer);
            return result;
        } else if (length == 0) {
            result.v1 = net_receive_error(arena, 0);
        } else {
            break;
        }
        net_pending_store(id, buffer, length);
        return result;
    }

    /* The line is longer than max_bytes; its bytes stay buffered. */
    result.v1 = gray_error_new(arena, GRAY_ERR_OutOfRange, gray_string_format(arena, "line is longer than max_bytes"));
    net_pending_store(id, buffer, length);
    return result;
}

GrayResult_string gray_net_receive_line_result(GrayArena *arena, GraySocket sock, int64_t maximum_bytes) {
    int file_descriptor;
    if (!net_acquire(sock, &file_descriptor))
        return (GrayResult_string){{"", 0}, net_closed_error(arena)};
    GrayResult_string result = net_receive_line(arena, sock.id, file_descriptor, maximum_bytes);
    if (net_release(sock)) result = (GrayResult_string){{"", 0}, net_closed_error(arena)};
    return result;
}

GrayResult_string gray_net_resolve_result(GrayArena *arena, GrayString hostname) {
    GrayResult_array addresses = gray_net_resolve_all_result(arena, hostname);
    GrayString first = addresses.v0.len ? *(GrayString *)addresses.v0.data : gray_string_lit("");
    return (GrayResult_string){first, addresses.v1};
}

/* The address of one end of an open socket; false for a closed handle. */
static bool net_address(GraySocket sock, bool is_peer, NetAddress *address) {
    int file_descriptor;
    memset(address, 0, sizeof(*address));
    if (!net_acquire(sock, &file_descriptor)) return false;
    gray_socklen_t length = sizeof(*address);
    int result = is_peer ? getpeername(file_descriptor, (struct sockaddr *)address, &length)
                         : getsockname(file_descriptor, (struct sockaddr *)address, &length);
    bool closed = net_release(sock);
    return result == 0 && !closed;
}

static GrayString net_address_host(GraySocket sock, bool is_peer) {
    NetAddress address;
    if (!net_address(sock, is_peer, &address)) return gray_string_lit("");
    return address_text(gray_default_arena, &address);
}

static int64_t net_address_port(GraySocket sock, bool is_peer) {
    NetAddress address;
    if (!net_address(sock, is_peer, &address)) return 0;
    return ntohs(address.any.sa_family == AF_INET6 ? address.v6.sin6_port : address.v4.sin_port);
}

static bool net_is_open(GraySocket sock) {
    pthread_mutex_lock(&net_table_lock);
    bool open = net_slot_of(sock.id) != NULL;
    pthread_mutex_unlock(&net_table_lock);
    return open;
}

GrayString gray_member_Socket_remote_host(GraySocket sock) { return net_address_host(sock, true); }
int64_t gray_member_Socket_remote_port(GraySocket sock) { return net_address_port(sock, true); }
bool gray_member_Socket_is_open(GraySocket sock) { return net_is_open(sock); }
GrayString gray_member_Listener_host(GraySocket listener) { return net_address_host(listener, false); }
int64_t gray_member_Listener_port(GraySocket listener) { return net_address_port(listener, false); }
bool gray_member_Listener_is_open(GraySocket listener) { return net_is_open(listener); }
