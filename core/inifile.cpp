/**
 * @file    inifile.cpp
 * @brief   Portable INI file access (for platforms without the Windows profile API).
 * @ingroup mod_settings
 *
 * Implements IniFileExists(), IniReadString() and IniWriteString() on top of ordinary file
 * I/O.  Section and key names are matched without regard to case, like the Windows
 * profile functions, and the rest of a file (other sections, comments, unknown keys) is
 * preserved when a value is written.  Files are UTF-8.  Compiles to nothing on Windows.
 */
#include "settings.h"

#ifndef _WIN32
#include "textconv.h"
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <cerrno>
#include <cwctype>

/**
 * @brief  Remove leading and trailing white space from a narrow string.
 *
 * @param[in] s  The string.
 * @return The trimmed copy.
 */
static std::string Trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
    return s.substr(a, b - a);
}

/**
 * @brief  Convert ASCII letters to lower case (for case-insensitive comparison).
 *
 * @param[in] s  The string.
 * @return The lower-case copy.
 */
static std::string Lower(std::string s)
{
    for (auto& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}

/**
 * @brief  Read the whole settings file into a list of lines.
 *
 * @param[out] lines  Receives the lines without line terminators.
 * @return true if the file could be opened.
 */
static bool ReadLines(std::vector<std::string>& lines)
{
    std::ifstream f(WideToUtf8(g_iniPath), std::ios::binary);
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    return true;
}

/**
 * @brief  Parse a "[section]" line.
 *
 * @param[in]  line  The line.
 * @param[out] name  Receives the section name, lower-cased.
 * @return true if the line is a section header.
 */
static bool IsSection(const std::string& line, std::string& name)
{
    std::string t = Trim(line);
    if (t.size() >= 2 && t.front() == '[' && t.back() == ']') { name = Lower(Trim(t.substr(1, t.size() - 2))); return true; }
    return false;
}

/**
 * @brief  Parse a "key=value" line.
 *
 * @param[in]  line   The line.
 * @param[out] key    Receives the key, lower-cased.
 * @param[out] value  Receives the value, trimmed.
 * @return true if the line is a key/value pair (not a comment or blank).
 */
static bool IsKeyValue(const std::string& line, std::string& key, std::string& value)
{
    std::string t = Trim(line);
    if (t.empty() || t[0] == ';' || t[0] == '#' || t[0] == '[') return false;
    size_t eq = t.find('=');
    if (eq == std::string::npos) return false;
    key = Lower(Trim(t.substr(0, eq)));
    value = Trim(t.substr(eq + 1));
    return true;
}

/**
 * @brief  Test whether the settings file exists.
 *
 * @return true if the file named by g_iniPath can be read.
 */
bool IniFileExists()
{
    struct stat st;
    return stat(WideToUtf8(g_iniPath).c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

// Implements IniReadString() as declared in settings.h.
std::wstring IniReadString(const wchar_t* sec, const wchar_t* key, const wchar_t* def)
{
    std::vector<std::string> lines;
    if (!ReadLines(lines)) return def;
    std::string wantSec = Lower(WideToUtf8(sec)), wantKey = Lower(WideToUtf8(key));
    bool inSec = false;
    for (const std::string& l : lines) {
        std::string name, k, v;
        if (IsSection(l, name)) { inSec = (name == wantSec); continue; }
        if (inSec && IsKeyValue(l, k, v) && k == wantKey) {
            if (v.size() >= 2 && ((v.front() == '"' && v.back() == '"') || (v.front() == '\'' && v.back() == '\'')))
                v = v.substr(1, v.size() - 2);
            std::wstring w = Utf8ToWide(v);
            if (w.size() > 511) w.resize(511);
            return w;
        }
    }
    return def;
}

/**
 * @brief  Create the folder that will hold the settings file, if it does not exist.
 *
 * @return true if the folder exists afterwards.
 */
static bool EnsureFolder()
{
    std::string path = WideToUtf8(g_iniPath);
    size_t slash = path.rfind('/');
    if (slash == std::string::npos || slash == 0) return true;
    std::string dir = path.substr(0, slash);
    for (size_t i = 1; i <= dir.size(); i++) {
        if (i == dir.size() || dir[i] == '/') {
            std::string part = dir.substr(0, i);
            if (mkdir(part.c_str(), 0755) != 0 && errno != EEXIST) return false;
        }
    }
    return true;
}

// Implements IniWriteString() as declared in settings.h.
bool IniWriteString(const wchar_t* sec, const wchar_t* key, const wchar_t* val)
{
    std::vector<std::string> lines;
    ReadLines(lines);                                  // a missing file simply starts empty
    std::string secName = WideToUtf8(sec), keyName = WideToUtf8(key);
    std::string wantSec = Lower(secName), wantKey = Lower(keyName);
    std::string newLine = keyName + "=" + WideToUtf8(val);

    bool inSec = false, secFound = false;
    size_t insertAt = lines.size();                    // where a new key goes (end of its section)
    bool replaced = false;
    for (size_t i = 0; i < lines.size(); i++) {
        std::string name, k, v;
        if (IsSection(lines[i], name)) {
            if (inSec) break;                          // reached the next section
            inSec = (name == wantSec);
            if (inSec) { secFound = true; insertAt = i + 1; }
            continue;
        }
        if (inSec) {
            if (IsKeyValue(lines[i], k, v) && k == wantKey) { lines[i] = newLine; replaced = true; break; }
            if (!Trim(lines[i]).empty()) insertAt = i + 1;   // after the section's last non-blank line
        }
    }
    if (!replaced) {
        if (secFound) lines.insert(lines.begin() + insertAt, newLine);
        else {
            if (!lines.empty() && !Trim(lines.back()).empty()) lines.push_back("");
            lines.push_back("[" + secName + "]");
            lines.push_back(newLine);
        }
    }

    if (!EnsureFolder()) return false;
    std::ofstream f(WideToUtf8(g_iniPath), std::ios::binary | std::ios::trunc);
    if (!f) return false;
    for (const std::string& l : lines) f << l << "\n";
    return (bool)f;
}

/**
 * @brief  Record the window placement in the settings (default: nothing to record).
 *
 * The Linux front end supplies its own version; this weak definition lets programs
 * without a window (the unit tests) link.
 *
 * Output: none (void).
 */
__attribute__((weak)) void CaptureWindowSettings() {}
#endif  // !_WIN32
