// Check of launcher\src\version.h: g++ -std=c++17 -Ilauncher/src launcher/tests/version_test.cpp -o version_test && ./version_test
#include "version.h"

#include <cstdio>

int main() {
    int bad = 0;
    auto check = [&bad](const char *a, const char *b, bool want) {
        if (version_newer(a, b) == want) return;
        std::printf("FAIL version_newer(%s, %s) is not %d\n", a, b, (int)want);
        ++bad;
    };
    check("v0.3.10", "v0.3.9", true);
    check("v0.3.9", "v0.3.10", false);
    check("v0.3.1", "v0.3", true);
    check("v0.3.0", "v0.3", false);
    check("v0.3", "v0.3.0", false);
    check("v1.0", "v0.9.9", true);
    check("v0.3.1", "v0.3.1", false);
    check("v0.3.1-rc1", "v0.3.1", false);
    check("v0.4.0", "0.3.1", true);
    check("", "v0.3", false);
    check("v0.4", "", false);
    check("v1", "v0.3", false);
    check("v1.2.3.4", "v0.3", false);
    check("v1.2.", "v0.3", false);
    check("latest", "v0.3", false);
    std::printf("%d failed\n", bad);
    return bad ? 1 : 0;
}
