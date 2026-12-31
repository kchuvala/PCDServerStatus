/**
 * @file    startup.cpp
 * @brief   Builds the start-up settings from the defaults, the settings file and the command line.
 * @ingroup mod_cmdline
 */
#include "startup.h"
#include "settings.h"

/**
 * @brief  Work out the settings the program starts with, and whether it should start at all.
 *
 * The settings are built in this order: the built-in defaults; the settings file
 * (g_iniPath, or the file named with --config; skipped by --defaults); then the
 * individual command-line options in the order given.  With --save or --save-only
 * the result is written to the settings file.  The caller must set g_iniPath to the
 * default settings file before calling.
 *
 * @param[in]  n         Number of arguments (not counting the program name).
 * @param[in]  args      The arguments.
 * @param[in]  fullPath  Converts the --config file name to a full path.
 * @param[out] o         The command-line options that are not settings (help, save ...).
 * @param[out] message   Text to show the user (usage, or the errors found), if any.
 * @param[out] isError   true if @p message reports an error.
 * @param[out] exitNow   true if the program should exit now with the returned code
 *                       instead of opening its window.
 * @return Process exit code: 0 (ok), 1 (cannot write the settings file), 2 (bad options
 *         or a missing settings file).
 */
int BuildStartupSettings(int n, wchar_t** args, FullPathFn fullPath, CmdOptions& o,
                         std::wstring& message, bool& isError, bool& exitNow)
{
    exitNow = false; isError = false; message.clear();
    o = CmdOptions();
    o.help = o.useDefaults = o.hasConfig = o.save = o.saveOnly = false;

    // Pass 1: which settings file, and are there any errors?
    Settings scratch = g;
    std::wstring errors;
    ParseCommandLine(n, args, scratch, o, errors);
    if (!errors.empty()) {
        message = L"Invalid command line:\n" + errors + L"\nUse --help to list the options.";
        isError = true; exitNow = true; return 2;
    }
    if (o.help) {
        message = CommandLineUsage();
        exitNow = true; return 0;
    }

    // The settings file: the one named on the command line, or the default one.
    if (o.hasConfig) g_iniPath = fullPath ? fullPath(o.configFile) : o.configFile;

    SetDefaults();
    if (!o.useDefaults) {
        bool found = LoadSettings();
        if (!found && o.hasConfig && !o.save && !o.saveOnly) {
            message = L"Settings file not found:\n  " + g_iniPath;
            isError = true; exitNow = true; return 2;
        }
    }

    // Pass 2: the individual options override what the file said.
    CmdOptions again = CmdOptions();
    again.help = again.useDefaults = again.hasConfig = again.save = again.saveOnly = false;
    ParseCommandLine(n, args, g, again, errors);

    if (o.save || o.saveOnly) {
        if (!SaveSettings()) {
            message = L"Could not write settings to:\n  " + g_iniPath;
            isError = true; exitNow = true; return 1;
        }
        if (o.saveOnly) { exitNow = true; return 0; }
    }
    return 0;
}
