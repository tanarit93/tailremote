#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Fork addition: optional viewer allowlist for Tailscale mode.
// settings.json: "allowedPeers": ["laptop-name", "phone.tailnet.ts.net"]
namespace tv::peer_allowlist {

inline std::string lower(std::string_view s) {
    std::string out(s);
    for (auto& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

// nullopt = key absent, any tailnet peer may connect (upstream behavior).
// A present key restricts viewers to the listed MagicDNS names, matched case-insensitively
// against the full name or its first label. A present but empty or malformed list allows nobody.
using List = std::optional<std::vector<std::string>>;

inline bool allows(const List& list, std::string_view peerDns) {
    if (!list) return true;
    if (peerDns.empty()) return false;
    const std::string full = lower(peerDns);
    const std::string label = full.substr(0, full.find('.'));
    for (const auto& entry : *list) {
        if (entry.empty()) continue;
        const std::string want = lower(entry);
        if (want == full || want == label) return true;
    }
    return false;
}

} // namespace tv::peer_allowlist
