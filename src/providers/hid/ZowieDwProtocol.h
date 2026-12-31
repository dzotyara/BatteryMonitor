#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

// EC2-DW + 4K enhanced receiver. Read-only protocol and firmware observations:
// https://github.com/SHISGAY114514/pulse-wireless-battery/blob/86d6db6749377162e5a8763a2807294d1f47abcb/docs/PROTOCOLS.md
// https://github.com/SHISGAY114514/pulse-wireless-battery/blob/86d6db6749377162e5a8763a2807294d1f47abcb/docs/ZOWIE_SUPPORT.md
namespace ZowieDw
{
using Report = std::array<std::uint8_t, 16>;

enum class Query : std::uint8_t
{
    ReceiverFirmware = 0x40,
    MouseFirmware = 0x25,
    Battery = 0x15
};

inline std::optional<int> decode(Query query, const Report &reply)
{
    // Commands are not echoed. Firmware and voltage have different success offsets.
    const bool mouse = query == Query::MouseFirmware;
    const int marker = mouse ? 3 : 4;
    if (reply[0] != 0x09 || reply[marker] != 0xC8 || (!mouse && reply[3] != 0) ||
        !std::all_of(reply.begin() + marker + 1, reply.end(), [](auto b) { return b == 0; })) {
        return std::nullopt;
    }
    return (reply[1] << 8) | reply[2];
}

// exchange writes one complete report and returns the number of bytes read.
template<class Exchange>
std::optional<int> readCentivolts(Exchange exchange)
{
    const auto ask = [&](Query query) -> std::optional<int> {
        const Report request{0x08, 0xB4, static_cast<std::uint8_t>(query)};
        Report reply{};
        if (exchange(request, reply) != static_cast<int>(reply.size())) {
            return std::nullopt;
        }
        return decode(query, reply);
    };

    const auto receiver = ask(Query::ReceiverFirmware);
    if (receiver != 0x8511 && receiver != 0x8507) {
        return std::nullopt;
    }

    // The receiver retains the last voltage even with the mouse switched off.
    // Check the link on both sides of the sample and reject an empty/saturated cache.
    const auto before = ask(Query::MouseFirmware);
    if (before != 0x2526 && before != 0x2524) {
        return std::nullopt;
    }
    const auto voltage = ask(Query::Battery);
    if (!voltage || *voltage <= 300 || *voltage >= 500 || ask(Query::MouseFirmware) != before) {
        return std::nullopt;
    }
    return voltage;
}

// Approximate EC-DW startup LED bands from the receiver's 10 mV resolution.
// At 3.88 V keep two bars. Three bars do not imply a full charge.
constexpr int bars(int centivolts)
{
    return centivolts >= 389 ? 3 : centivolts >= 376 ? 2 : centivolts >= 368 ? 1 : 0;
}
} // namespace ZowieDw
