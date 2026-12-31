/**
 * @file    helptext.h
 * @brief   The list of keyboard and mouse shortcuts shown on every front end's help screen.
 * @ingroup mod_help
 */
#pragma once
#include "platform.h"

/** One line of the help screen: a key (or keys) and what it does. */
struct HelpRow {
    const wchar_t* keys;   ///< The key or keys, e.g. L"O or o".
    const wchar_t* text;   ///< What the key does.
};

const HelpRow* HelpRows(int* count);
