/**
 * @file    startup.h
 * @brief   Start-up settings processing shared by every front end: defaults, settings file, command line.
 * @ingroup mod_cmdline
 */
#pragma once
#include "cmdline.h"

/** Turns the settings file name given on the command line into a full path. */
typedef std::wstring (*FullPathFn)(const std::wstring& name);

int BuildStartupSettings(int n, wchar_t** args, FullPathFn fullPath, CmdOptions& o,
                         std::wstring& message, bool& isError, bool& exitNow);
