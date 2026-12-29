/**
 * @file    address.cpp
 * @brief   Validation of the ping target (IPv4 address or host name).
 * @ingroup mod_address
 */
#include "address.h"

/**
 * @brief  Parse and validate a dotted-quad IPv4 address string.
 *
 * @param[in]  s    Text such as L"192.168.1.10".
 * @param[out] out  Receives the four octets, most significant first.
 * @return true if @p s is a valid address (each octet 0-255, no trailing text,
 *         and not 0.0.0.0); false otherwise (@p out is then unchanged).
 */
bool ParseIPv4(const wchar_t* s, BYTE out[4])
{
    int a, b, c, d; wchar_t extra;
    if (swscanf(s, L"%d.%d.%d.%d%c", &a, &b, &c, &d, &extra) != 4) return false;
    if (a < 0 || a > 255 || b < 0 || b > 255 || c < 0 || c > 255 || d < 0 || d > 255) return false;
    if (a == 0 && b == 0 && c == 0 && d == 0) return false;
    out[0] = (BYTE)a; out[1] = (BYTE)b; out[2] = (BYTE)c; out[3] = (BYTE)d;
    return true;
}

/**
 * @brief  Check whether text is a syntactically valid DNS host name.
 *
 * Accepts one or more dot-separated labels of 1-63 letters, digits, hyphens or
 * underscores (a label may not start or end with a hyphen), up to 253
 * characters, with an optional trailing dot.  ASCII only.  A name whose last
 * label is all digits (such as "999.1.1.1" or "123") is rejected, because it
 * would be a malformed IPv4 address, not a name.
 *
 * @param[in] s  Text to check (already trimmed).
 * @return true if @p s looks like a valid host name.
 */
bool IsValidHostName(const wchar_t* s)
{
    size_t len = wcslen(s);
    if (len > 0 && s[len - 1] == L'.') --len;          // allow one trailing dot
    if (len == 0 || len > 253) return false;

    size_t labelStart = 0;
    bool lastAllDigits = true;
    for (size_t i = 0; i <= len; ++i) {
        if (i == len || s[i] == L'.') {
            size_t n = i - labelStart;
            if (n == 0 || n > 63) return false;                       // empty or too long label
            if (s[labelStart] == L'-' || s[i - 1] == L'-') return false;
            lastAllDigits = true;
            for (size_t k = labelStart; k < i; ++k)
                if (s[k] < L'0' || s[k] > L'9') { lastAllDigits = false; break; }
            labelStart = i + 1;
        } else {
            wchar_t c = s[i];
            bool ok = (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                      (c >= L'0' && c <= L'9') || c == L'-' || c == L'_';
            if (!ok) return false;
        }
    }
    return !lastAllDigits;
}

/**
 * @brief  Decide whether the address text is an IPv4 address, a host name or
 *         neither.
 *
 * @param[in]  s    Address text (already trimmed).
 * @param[out] ip   Receives the four octets when the result is ADDR_IPV4
 *                  (may be NULL).
 * @return ADDR_IPV4, ADDR_HOSTNAME or ADDR_INVALID.
 */
AddressKind ClassifyAddress(const wchar_t* s, BYTE* ip)
{
    BYTE b[4];
    if (ParseIPv4(s, b)) {
        if (ip) memcpy(ip, b, 4);
        return ADDR_IPV4;
    }
    return IsValidHostName(s) ? ADDR_HOSTNAME : ADDR_INVALID;
}

/**
 * @brief  Format an IPv4 address as dotted-quad text.
 *
 * @param[in] addr  Address in network byte order (first octet in the low byte).
 * @return Text such as L"93.184.216.34".
 */
std::wstring AddrToText(DWORD addr)
{
    wchar_t b[20];
    _snwprintf(b, 20, L"%u.%u.%u.%u", (unsigned)(addr & 0xFF), (unsigned)((addr >> 8) & 0xFF),
               (unsigned)((addr >> 16) & 0xFF), (unsigned)((addr >> 24) & 0xFF));
    b[19] = 0;
    return b;
}
