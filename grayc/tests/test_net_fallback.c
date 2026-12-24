/* Deterministic resolver and clock for the real TCP and HTTP runtime.
 * Only the successful address reaches the system connect call, on loopback. */
#include "../src/stdlib/net.h"
#include "../src/stdlib/http.h"
#include "../src/runtime/net_rt.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

static struct addrinfo entries[4];
static struct sockaddr_in ips[4];
static struct sockaddr_in6 loopback6;
static int attempts, lookups;
static bool refuse_all, stalled, drop_response;
static int64_t elapsed;

static int fixture_lookup(const char *host, const char *service, const struct addrinfo *hints,
                          struct addrinfo **out) {
    if (!strcmp(host, "127.0.0.1")) return getaddrinfo(host, service, hints, out);
    lookups++;
    if (!strcmp(host, "missing.test")) return EAI_NONAME;
    bool mixed = !strcmp(host, "mixed.test");
    assert(mixed || !strcmp(host, "multi.test") || !strcmp(host, "unsupported.test"));
    assert(hints->ai_family == AF_UNSPEC);
    const unsigned int order[] = {2, 2, 1, 3};
    for (int i = 0; i < 4; i++) {
        ips[i].sin_family = AF_INET;
        ips[i].sin_addr.s_addr = htonl(0x7f000000u + order[i]);
        entries[i].ai_family = !strcmp(host, "unsupported.test") ? AF_UNSPEC : AF_INET;
        entries[i].ai_addr = (struct sockaddr *)&ips[i];
        entries[i].ai_addrlen = sizeof(ips[i]);
        entries[i].ai_next = i < 3 ? &entries[i + 1] : NULL;
    }
    if (mixed) {
        loopback6.sin6_family = AF_INET6;
        inet_pton(AF_INET6, "::1", &loopback6.sin6_addr);
        for (int i = 0; i < 2; i++) {
            entries[i].ai_family = AF_INET6;
            entries[i].ai_addr = (struct sockaddr *)&loopback6;
            entries[i].ai_addrlen = sizeof(loopback6);
        }
    }
    *out = entries;
    return 0;
}

static void fixture_free(struct addrinfo *list) {
    if (list != entries) freeaddrinfo(list);
}

static int fixture_connect(int fd, const struct sockaddr *address, gray_socklen_t size) {
    const struct sockaddr_in *ip = (const struct sockaddr_in *)address;
    attempts++;
    if (!stalled && !refuse_all && address->sa_family == AF_INET && ip->sin_addr.s_addr == htonl(0x7f000001u))
        return connect(fd, address, size);
#if GRAY_RUNTIME_WINDOWS
    WSASetLastError(stalled ? WSAEWOULDBLOCK : WSAECONNREFUSED);
#else
    errno = stalled ? EINPROGRESS : ECONNREFUSED;
#endif
    return -1;
}

static double fixture_clock(void) {
    if (!stalled) return gray_runtime_uptime();
    /* The first clock read starts the budget. By the first wait or dial
     * after dispatching DNS, 250 ms have elapsed. */
    if (!elapsed) { elapsed = 250; return 0; }
    return (double)elapsed / 1000;
}

static int fixture_wait(int fd, bool writing, int ms) {
    if (!stalled) return gray_sock_wait(fd, writing, ms);
    assert(ms == 250);
    elapsed += ms;
    return 0;
}

/* Simulate an unavailable mode before bind, without opening a wildcard port. */
static bool fixture_mode(int fd, bool dual_stack) {
    if (dual_stack) return false;
    return gray_sock_ipv6_mode(fd, false);
}

/* Substitute only in this test translation unit. */
#define getaddrinfo fixture_lookup
#define freeaddrinfo fixture_free
#define connect fixture_connect
#define gray_sock_ipv6_mode fixture_mode
#define gray_sock_wait fixture_wait
#define gray_runtime_uptime fixture_clock
#include "../src/stdlib/net.c"
#undef gray_runtime_uptime
#undef gray_sock_wait
#undef gray_sock_ipv6_mode
#undef connect
#undef freeaddrinfo
#undef getaddrinfo

static void *respond(void *context) {
    GraySocket listener = *(GraySocket *)context;
    GrayArena *arena = gray_arena_create(GRAY_DEFAULT_ARENA_SIZE);
    gray_default_arena = arena;
    GraySocket peer = gray_net_accept(arena, listener);
    assert(peer.id);
    gray_net_set_timeout(peer, 2000);
    char request[2048] = {0};
    size_t used = 0;
    while (!strstr(request, "\r\n\r\n")) {
        GrayString part = gray_net_recv(arena, peer, sizeof(request) - used - 1);
        assert(part.len > 0);
        memcpy(request + used, part.data, part.len);
        used += part.len;
    }
    char expected[128];
    snprintf(expected, sizeof(expected), "GET /path?q=1 HTTP/1.1\r\nHost: multi.test:%lld\r\n",
             (long long)gray_member_Listener_port(listener));
    assert(strstr(request, expected));
    if (!drop_response) gray_net_send(peer, gray_string_lit("HTTP/1.1 503 Unavailable\r\nContent-Length: 0\r\n\r\n"));
    gray_net_close(peer);
    gray_arena_destroy(arena, __FILE__, __LINE__);
    free(arena);
    return NULL;
}

int main(void) {
    GrayArena *arena = gray_arena_create(GRAY_DEFAULT_ARENA_SIZE);
    gray_default_arena = arena;
    GrayString host = gray_string_lit("multi.test");
    GrayString local = gray_string_lit("127.0.0.1");
    GrayResult_array result = gray_net_resolve_all_result(arena, host);
    assert(!result.v1 && result.v0.len == 3);
    GrayString *values = result.v0.data;
    assert(gray_string_eq(values[0], gray_string_lit("127.0.0.2")));
    assert(gray_string_eq(values[1], local));
    assert(gray_string_eq(values[2], gray_string_lit("127.0.0.3")));
    assert(gray_string_eq(gray_net_resolve(arena, host), values[0]));
    assert(gray_net_resolve_all_result(arena, gray_string_lit("unsupported.test")).v1->code == GRAY_ERR_NotFound);
    assert(gray_net_dial_result(arena, gray_string_lit("missing.test"), 80).v1->code == GRAY_ERR_NotFound);

    GraySocket listener = gray_net_listen(arena, 0, local);
    assert(listener.id);
    int64_t port = gray_member_Listener_port(listener);
    GrayListenerConfig dual = {.host = gray_string_lit("::"), .backlog = 128, .dual_stack = true};
    GrayResult_socket unsupported = gray_net_listen_config_result(arena, dual);
    assert(!unsupported.v0.id && unsupported.v1 && unsupported.v1->code == GRAY_ERR_Unsupported);

    GrayString mixed = gray_string_lit("mixed.test");
    result = gray_net_resolve_all_result(arena, mixed);
    assert(!result.v1 && result.v0.len == 3);
    values = result.v0.data;
    assert(gray_string_eq(values[0], gray_string_lit("::1")) && gray_string_eq(values[1], local));
    GrayResult_socket fallback = gray_net_dial_result(arena, mixed, port);
    assert(!fallback.v1 && gray_string_eq(gray_member_Socket_remote_host(fallback.v0), local));
    gray_net_close(gray_net_accept(arena, listener));
    gray_net_close(fallback.v0);
    attempts = 0;
    lookups = 0;
    refuse_all = true;
    GrayResult_socket failed = gray_net_dial_result(arena, local, port);
    assert(failed.v1 && failed.v1->code == GRAY_ERR_ConnectionRefused && attempts == 1 && !lookups);
    attempts = 0;
    failed = gray_net_dial_result(arena, host, port);
    assert(failed.v1 && failed.v1->code == GRAY_ERR_ConnectionRefused && attempts == 3);

    stalled = true;
    attempts = 0;
    GraySocketConfig config = {.connect_timeout_ms = 1000};
    failed = gray_net_dial_config_result(arena, host, port, config);
    assert(failed.v1 && failed.v1->code == GRAY_ERR_Timeout && attempts == 3 && elapsed == 1000);
    stalled = refuse_all = false;
    attempts = 0;
    GrayResult_socket client = gray_net_dial_config_result(arena, host, port, config);
    assert(!client.v1 && attempts == 2);
    gray_net_close(gray_net_accept(arena, listener));
    gray_net_close(client.v0);

    attempts = 0;
    pthread_t worker;
    int started = pthread_create(&worker, NULL, respond, &listener);
    assert(!started);
    GrayString url = gray_string_format(arena, "http://multi.test:%lld/path?q=1", (long long)port);
    GrayResult_http reply = gray_http_get_result(arena, url, NULL, 4096);
    assert(!reply.v1 && reply.v0.status == 503 && attempts == 2);
    pthread_join(worker, NULL);

    /* A dropped reply is past the retry boundary, even for a GET. */
    drop_response = true;
    attempts = 0;
    started = pthread_create(&worker, NULL, respond, &listener);
    assert(!started);
    reply = gray_http_get_result(arena, url, NULL, 4096);
    assert(reply.v1 && attempts == 2);
    pthread_join(worker, NULL);
    gray_net_close(listener);
    gray_arena_destroy(arena, __FILE__, __LINE__);
    free(arena);
    puts("TCP and HTTP fallback passed");
    return 0;
}
