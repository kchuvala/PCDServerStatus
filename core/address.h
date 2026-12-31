/**
 * @file    address.h
 * @brief   Validation of the ping target: dotted-quad IPv4 addresses and
 *          DNS host names.  Pure functions, no global state.
 * @ingroup mod_address
 */
#pragma once
#include "platform.h"

/** What kind of text the address box contains. */
enum AddressKind {
    ADDR_INVALID,     ///< Neither an IPv4 address nor a valid host name.
    ADDR_IPV4,        ///< A dotted-quad IPv4 address such as 192.168.1.10.
    ADDR_HOSTNAME     ///< A DNS host name such as "example.com" or "server01".
};

bool ParseIPv4(const wchar_t* s, BYTE out[4]);
bool IsValidHostName(const wchar_t* s);
AddressKind ClassifyAddress(const wchar_t* s, BYTE* ip);
std::wstring AddrToText(DWORD addr);
