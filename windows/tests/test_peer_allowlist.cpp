#include "PeerAllowlist.h"

#include <cstdio>

using namespace tv::peer_allowlist;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

int main() {
    const std::string laptop = "laptop-qggll9an.tail4cdd10.ts.net";

    check(allows(std::nullopt, laptop), "absent key allows any peer");
    check(allows(std::nullopt, ""), "absent key allows peer without DNS name");

    const List list = std::vector<std::string>{"Laptop-QGGLL9AN", "realme-gt-6.tail4cdd10.ts.net"};
    check(allows(list, laptop), "first label matches case-insensitively");
    check(allows(list, "REALME-GT-6.tail4cdd10.ts.net"), "full name matches case-insensitively");
    check(!allows(list, "home-server.tail4cdd10.ts.net"), "unlisted peer is rejected");
    check(!allows(list, "laptop-qggll9an-1.tail4cdd10.ts.net"), "suffixed name is rejected");
    check(!allows(list, "laptop.tail4cdd10.ts.net"), "prefix of a listed name is rejected");
    check(!allows(list, "realme-gt-6.other.ts.net"), "same label on another tailnet is rejected for full-name entry");
    check(!allows(list, ""), "peer without DNS name is rejected");

    check(!allows(List{std::vector<std::string>{}}, laptop), "empty list allows nobody");
    check(!allows(List{std::vector<std::string>{""}}, laptop), "blank entry allows nobody");

    if (failures == 0) std::puts("peer allowlist tests passed");
    return failures == 0 ? 0 : 1;
}
