/**
 * @file    ping.cpp
 * @brief   The ping monitor: ICMP echo on a worker thread, host-name resolution, schedule and status text.
 * @ingroup mod_ping
 */
#include "ping.h"
#include "settings.h"
#include "timefmt.h"
#include "display.h"
#include "pingstate.h"

/** Work item handed to the ping thread (allocated by StartPing(), freed by the thread). */
struct PingJob {
    HWND    hwnd;                 ///< Window that receives the WM_PING_DONE message.
    wchar_t host[ADDR_CHARS];     ///< IPv4 address or host name to ping.
    DWORD   gen;                  ///< Value of g_pingGen when the ping was started.
};

/**
 * @brief  Resolve a host name or IPv4 address text to an IPv4 address.
 *
 * A dotted-quad is converted directly; anything else is looked up with the
 * system resolver (DNS, hosts file, etc.), which can take several seconds, so
 * this must be called from a worker thread.  Only IPv4 results are used.
 *
 * @param[in] host  IPv4 address or host name.
 * @return The address in network byte order, or 0 if it could not be resolved.
 */
static DWORD ResolveIPv4(const wchar_t* host)
{
    BYTE b[4];
    if (ParseIPv4(host, b))
        return (DWORD)b[0] | ((DWORD)b[1] << 8) | ((DWORD)b[2] << 16) | ((DWORD)b[3] << 24);

    ADDRINFOW hints = {};
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    ADDRINFOW* list = NULL;
    DWORD addr = 0;
    if (GetAddrInfoW(host, NULL, &hints, &list) == 0) {
        for (ADDRINFOW* p = list; p; p = p->ai_next) {
            if (p->ai_family == AF_INET && p->ai_addr) {
                addr = ((const sockaddr_in*)p->ai_addr)->sin_addr.S_un.S_addr;
                break;
            }
        }
    }
    if (list) FreeAddrInfoW(list);
    return addr;
}

/**
 * @brief  Worker thread that resolves the target and sends one ICMP echo request.
 *
 * Runs off the UI thread so a slow DNS lookup or an unreachable host never
 * freezes the window.  When finished it posts WM_PING_DONE to the window with
 * lParam pointing to a heap-allocated PingResult (the window procedure frees it).
 *
 * @param[in] p  Pointer to a heap-allocated PingJob; ownership passes to the
 *               thread, which deletes it.
 * @return Always 0.
 */
static DWORD WINAPI PingThread(LPVOID p)
{
    PingJob* j = (PingJob*)p;
    PingResult* res = new PingResult();
    res->gen = j->gen;

    res->addr = ResolveIPv4(j->host);
    if (res->addr == 0) {
        res->unresolved = true;
    } else {
        HANDLE h = IcmpCreateFile();
        if (h != INVALID_HANDLE_VALUE) {
            char data[32] = "PCDServerStatus ping";
            alignas(8) BYTE reply[sizeof(ICMP_ECHO_REPLY) + sizeof(data) + 8 + 64];
            DWORD n = IcmpSendEcho(h, res->addr, data, (WORD)sizeof(data), NULL,
                                   reply, (DWORD)sizeof(reply), PING_TIMEOUT);
            if (n > 0) {
                PICMP_ECHO_REPLY r = (PICMP_ECHO_REPLY)reply;
                if (r->Status == IP_SUCCESS) { res->ok = true; res->rtt = r->RoundTripTime; }
            }
            IcmpCloseHandle(h);
        }
    }

    if (!PostMessageW(j->hwnd, WM_PING_DONE, 0, (LPARAM)res))
        delete res;                        // window already gone
    delete j;
    return 0;
}

/**
 * @brief  Begin a ping of the configured address or host name.
 *
 * Checks that the text is an IPv4 address or a valid host name and launches
 * PingThread (which does the name lookup).  Invalid text sets the state to
 * PS_INVALID and schedules the next attempt.
 *
 * @param[in] hwnd  Window that receives the WM_PING_DONE message.
 * Output: none (void).
 */
void StartPing(HWND hwnd)
{
    if (ClassifyAddress(g.address, NULL) == ADDR_INVALID) {
        MarkAddressInvalid();
        InvalidateDisplay(hwnd);
        return;
    }
    PingJob* j = new PingJob;
    j->hwnd = hwnd;
    wcsncpy(j->host, g.address, ADDR_CHARS - 1);
    j->host[ADDR_CHARS - 1] = 0;
    j->gen  = g_pingGen;
    g_pingBusy = true;
    HANDLE th = CreateThread(NULL, 0, PingThread, j, 0, NULL);
    if (!th) {
        delete j;
        g_pingBusy = false;
        ScheduleNextPing();
        return;
    }
    CloseHandle(th);
}
