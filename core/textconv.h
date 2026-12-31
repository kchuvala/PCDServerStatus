/**
 * @file    textconv.h
 * @brief   Conversion between wide strings and UTF-8 (for the non-Windows front end).
 * @ingroup mod_app
 *
 * The core keeps its text in wide strings (UTF-16 on Windows, UTF-32 elsewhere).  Linux
 * files, the command line and GTK use UTF-8, so these helpers convert at the edges.  They
 * are only needed where wchar_t is 32 bits wide.
 */
#pragma once
#include <string>

#ifndef _WIN32
std::string  WideToUtf8(const std::wstring& w);
std::wstring Utf8ToWide(const std::string& s);
#endif
