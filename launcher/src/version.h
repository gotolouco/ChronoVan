// version.h - release tags: "v0.3.10" is newer than "v0.3.9", "v0.3" is "v0.3.0". Header only, no SDL:
// launcher\tests\version_test.cpp checks it. tools\update.ps1 (Get-VersionKey) accepts the same shapes.
#pragma once
#include <string>

// major, minor and patch of "vX.Y[.Z][-anything]"; false when s is not that
inline bool version_parse(const std::string &s, long out[3]) {
    size_t i = !s.empty() && s[0] == 'v' ? 1 : 0;
    out[0] = out[1] = out[2] = 0;
    for (int part = 0; part < 3; ++part) {
        int digits = 0;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9' && digits < 6) { out[part] = out[part] * 10 + (s[i] - '0'); ++i; ++digits; }
        if (!digits) return false;
        if (part == 2 || i >= s.size() || s[i] != '.') return part > 0 && (i == s.size() || s[i] == '-');
        ++i;
    }
    return false;
}

// true when a is strictly newer than b; false when either is not a version (never offer what cannot be compared)
inline bool version_newer(const std::string &a, const std::string &b) {
    long x[3], y[3];
    if (!version_parse(a, x) || !version_parse(b, y)) return false;
    for (int i = 0; i < 3; ++i)
        if (x[i] != y[i]) return x[i] > y[i];
    return false;
}
