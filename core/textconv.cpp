/**
 * @file    textconv.cpp
 * @brief   Wide string <-> UTF-8 conversion for the non-Windows front end.
 * @ingroup mod_app
 */
#include "textconv.h"

#ifndef _WIN32
/**
 * @brief  Convert a wide string (UTF-32) to UTF-8.
 *
 * @param[in] w  The wide string.
 * @return The UTF-8 text; characters outside the Unicode range become U+FFFD.
 */
std::string WideToUtf8(const std::wstring& w)
{
    std::string out;
    out.reserve(w.size());
    for (wchar_t wc : w) {
        unsigned long c = (unsigned long)wc;
        if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) c = 0xFFFD;
        if (c < 0x80) out += (char)c;
        else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
        else { out += (char)(0xF0 | (c >> 18)); out += (char)(0x80 | ((c >> 12) & 0x3F)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
    }
    return out;
}

/**
 * @brief  Convert UTF-8 text to a wide string (UTF-32).
 *
 * Invalid bytes are converted to U+FFFD rather than failing.
 *
 * @param[in] s  The UTF-8 text.
 * @return The wide string.
 */
std::wstring Utf8ToWide(const std::string& s)
{
    std::wstring out;
    out.reserve(s.size());
    size_t i = 0, n = s.size();
    while (i < n) {
        unsigned char b = (unsigned char)s[i];
        unsigned long c; int extra;
        if (b < 0x80)               { c = b; extra = 0; }
        else if ((b & 0xE0) == 0xC0) { c = b & 0x1F; extra = 1; }
        else if ((b & 0xF0) == 0xE0) { c = b & 0x0F; extra = 2; }
        else if ((b & 0xF8) == 0xF0) { c = b & 0x07; extra = 3; }
        else { out += (wchar_t)0xFFFD; i++; continue; }
        if (extra > 0 && i + extra >= n) { out += (wchar_t)0xFFFD; break; }   // truncated sequence
        bool ok = true;
        for (int k = 1; k <= extra; k++) {
            unsigned char cb = (unsigned char)s[i + k];
            if ((cb & 0xC0) != 0x80) { ok = false; break; }
            c = (c << 6) | (cb & 0x3F);
        }
        if (!ok) { out += (wchar_t)0xFFFD; i++; continue; }
        out += (wchar_t)c;
        i += extra + 1;
    }
    return out;
}
#endif
