/**
 * @file    gtk_ping.cpp
 * @brief   The ping monitor (Linux): host-name lookup and ICMP echo on a worker thread.
 * @ingroup mod_ping
 *
 * The echo is sent through an unprivileged ICMP "ping socket" when the system allows it
 * (net.ipv4.ping_group_range), otherwise through a raw socket (root or CAP_NET_RAW), and
 * as a last resort by running the system's ping command.  The result is handed to the
 * user-interface thread with g_idle_add(), where it is applied with ApplyPingResult().
 */
#include "app.h"
#include "pingstate.h"
#include "address.h"
#include <thread>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <poll.h>
#include <time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <arpa/inet.h>
#include <netdb.h>

/** @return Milliseconds from a monotonic clock. */
static double NowMs()
{
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

/**
 * @brief  Resolve a host name or dotted-quad text to an IPv4 address.
 *
 * @param[in] host  UTF-8 host name or IPv4 address.
 * @return The address in network byte order (as stored by AddrToText()), or 0 if it cannot be resolved.
 */
static DWORD ResolveIPv4(const std::string& host)
{
    in_addr a;
    if (inet_pton(AF_INET, host.c_str(), &a) == 1) return a.s_addr;
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* list = NULL;
    DWORD addr = 0;
    if (getaddrinfo(host.c_str(), NULL, &hints, &list) == 0) {
        for (addrinfo* p = list; p; p = p->ai_next)
            if (p->ai_family == AF_INET && p->ai_addr) { addr = ((const sockaddr_in*)p->ai_addr)->sin_addr.s_addr; break; }
    }
    if (list) freeaddrinfo(list);
    return addr;
}

/**
 * @brief  Compute the Internet checksum of a buffer.
 *
 * @param[in] data  The data.
 * @param[in] len   Length in bytes.
 * @return The 16-bit one's-complement checksum.
 */
static unsigned short Checksum(const unsigned char* data, size_t len)
{
    unsigned long sum = 0;
    for (; len > 1; len -= 2, data += 2) sum += (unsigned long)(data[0] << 8 | data[1]);
    if (len) sum += (unsigned long)(data[0] << 8);
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return (unsigned short)~sum;
}

/**
 * @brief  Send one ICMP echo request through a socket and wait for the reply.
 *
 * @param[in]  addr       Destination, network byte order.
 * @param[in]  timeoutMs  How long to wait for the reply.
 * @param[out] rttMs      Receives the round-trip time in milliseconds on success.
 * @param[out] usable     Set to false if no ICMP socket could be created (the caller then tries another method).
 * @return true if an echo reply was received.
 */
static bool SocketEcho(DWORD addr, DWORD timeoutMs, DWORD* rttMs, bool* usable)
{
    bool raw = false;
    int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP);        // unprivileged ping socket
    if (s < 0) { s = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP); raw = true; }
    if (s < 0) { *usable = false; return false; }
    *usable = true;

    const unsigned short id = (unsigned short)(getpid() & 0xFFFF), seq = 1;
    unsigned char pkt[8 + 32] = {};
    pkt[0] = ICMP_ECHO; pkt[1] = 0;
    pkt[4] = id >> 8; pkt[5] = id & 0xFF; pkt[6] = seq >> 8; pkt[7] = seq & 0xFF;
    memcpy(pkt + 8, "PCDServerStatus ping", 20);
    unsigned short ck = Checksum(pkt, sizeof(pkt));
    pkt[2] = ck >> 8; pkt[3] = ck & 0xFF;

    sockaddr_in dst = {};
    dst.sin_family = AF_INET;
    dst.sin_addr.s_addr = addr;
    double start = NowMs();
    bool ok = false;
    if (sendto(s, pkt, sizeof(pkt), 0, (sockaddr*)&dst, sizeof(dst)) == (ssize_t)sizeof(pkt)) {
        for (;;) {
            double left = timeoutMs - (NowMs() - start);
            if (left <= 0) break;
            pollfd pfd = { s, POLLIN, 0 };
            if (poll(&pfd, 1, (int)left + 1) <= 0) break;
            unsigned char buf[1024];
            sockaddr_in from; socklen_t fl = sizeof(from);
            ssize_t n = recvfrom(s, buf, sizeof(buf), 0, (sockaddr*)&from, &fl);
            if (n <= 0) continue;
            const unsigned char* icmp = buf;
            if (raw) {                                        // a raw socket delivers the IP header too
                if (n < 20) continue;
                icmp = buf + (buf[0] & 0x0F) * 4;
                n -= (icmp - buf);
            }
            if (n < 8 || from.sin_addr.s_addr != addr) continue;
            if (icmp[0] != ICMP_ECHOREPLY) continue;
            if (raw && (icmp[4] != (id >> 8) || icmp[5] != (id & 0xFF))) continue;
            ok = true;
            break;
        }
    }
    *rttMs = ok ? (DWORD)(NowMs() - start) : 0;
    close(s);
    return ok;
}

/**
 * @brief  Ping by running the system's ping command (used when no ICMP socket is allowed).
 *
 * @param[in]  addr   Destination, network byte order.
 * @param[out] rttMs  Receives the round-trip time in milliseconds on success.
 * @return true if the command reported a reply.
 */
static bool CommandEcho(DWORD addr, DWORD* rttMs)
{
    in_addr a; a.s_addr = addr;
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &a, ip, sizeof(ip));
    std::string cmd = std::string("ping -n -c 1 -W 3 ") + ip + " 2>/dev/null";
    FILE* p = popen(cmd.c_str(), "r");
    if (!p) return false;
    char line[256]; double t = -1;
    while (fgets(line, sizeof(line), p)) {
        const char* m = strstr(line, "time=");
        if (m) t = atof(m + 5);
    }
    int rc = pclose(p);
    if (rc != 0 || t < 0) return false;
    *rttMs = (DWORD)t;
    return true;
}

/**
 * @brief  Report a finished ping to the user-interface thread (idle callback).
 *
 * @param[in] data  The heap-allocated PingResult (freed here).
 * @return G_SOURCE_REMOVE.
 */
static gboolean PingDoneIdle(gpointer data)
{
    PingResult* r = (PingResult*)data;
    PingResult res = *r;
    delete r;
    if (ApplyPingResult(res)) { g_lastSig.clear(); OnTick(); InvalidateDisplay(); }
    return G_SOURCE_REMOVE;
}

/**
 * @brief  Worker thread body: resolve the host, send one echo, report the result.
 *
 * @param[in] host  UTF-8 host name or IPv4 address.
 * @param[in] gen   The ping generation this ping belongs to.
 * Output: none (void).
 */
static void PingThread(std::string host, DWORD gen)
{
    PingResult* res = new PingResult();
    res->gen = gen; res->ok = false; res->unresolved = false; res->rtt = 0;
    res->addr = ResolveIPv4(host);
    if (res->addr == 0) {
        res->unresolved = true;
    } else {
        DWORD rtt = 0; bool usable = true;
        bool ok = SocketEcho(res->addr, PING_TIMEOUT, &rtt, &usable);
        if (!usable) ok = CommandEcho(res->addr, &rtt);
        res->ok = ok; res->rtt = rtt;
    }
    g_idle_add(PingDoneIdle, res);
}

/**
 * @brief  Start a ping to the configured address on a worker thread.
 *
 * An address that is neither an IPv4 address nor a valid host name is marked INVALID
 * without sending anything.
 *
 * Output: none (void).
 */
void StartPing()
{
    if (ClassifyAddress(g.address, NULL) == ADDR_INVALID) {
        MarkAddressInvalid();
        InvalidateDisplay();
        return;
    }
    g_pingBusy = true;
    try {
        std::thread(PingThread, U8(g.address), g_pingGen).detach();
    } catch (...) {
        g_pingBusy = false;
        ScheduleNextPing();
    }
}
