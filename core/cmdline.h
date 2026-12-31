/**
 * @file    cmdline.h
 * @brief   Command-line options: parsing, validation and the usage text.
 * @ingroup mod_cmdline
 *
 * The parser works on an argument list and a Settings object only (no global
 * state, no windows), so it can be unit-tested.  main.cpp uses it like this:
 * parse once to find --config / --defaults, load the settings file, then parse
 * again to apply the individual options on top of the loaded settings.
 */
#pragma once
#include "settings.h"

/** Options that control how the program starts, rather than being settings. */
struct CmdOptions {
    bool         help;          ///< --help was given: show the usage text and exit.
    bool         useDefaults;   ///< --defaults: ignore any existing settings file.
    bool         hasConfig;     ///< A settings file was named (--config FILE or a bare file name).
    std::wstring configFile;    ///< The settings file named, as typed.
    bool         save;          ///< --save: write the resulting settings to the settings file.
    bool         saveOnly;      ///< --save-only: write the settings file and exit without opening a window.
};

bool ParseCommandLine(int argc, wchar_t** argv, Settings& s, CmdOptions& o, std::wstring& errors);
std::wstring CommandLineUsage();
