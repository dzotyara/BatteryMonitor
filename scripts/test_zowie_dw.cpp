// Run from the repo root: c++ -std=c++20 scripts/test_zowie_dw.cpp -o test_zowie && ./test_zowie
#include "../src/providers/hid/ZowieDwProtocol.h"

#include <cassert>

using ZowieDw::Report;
using Responses = std::array<Report, 4>;

static std::optional<int> sample(const Responses &responses, int size = 16)
{
    const std::uint8_t commands[] = {0x40, 0x25, 0x15, 0x25};
    unsigned index = 0;
    return ZowieDw::readCentivolts([&](const Report &request, Report &reply) {
        assert(index < responses.size());
        const Report expected{0x08, 0xB4, commands[index]};
        assert(request == expected);
        reply = responses[index++];
        return size;
    });
}

int main()
{
    const Responses valid{{
        {0x09, 0x85, 0x11, 0, 0xC8},
        {0x09, 0x25, 0x26, 0xC8},
        {0x09, 0x01, 0x84, 0, 0xC8},
        {0x09, 0x25, 0x26, 0xC8}
    }};
    assert(sample(valid) == 388);
    auto old = valid;
    old[0][2] = 0x07;
    old[1][2] = old[3][2] = 0x24;
    assert(sample(old) == 388);
    for (int length : {-1, 0, 5, 15}) assert(!sample(valid, length));
    for (int i = 0; i < 4; ++i) {
        for (int field : {0, 3, 4, 15}) {
            auto broken = valid;
            broken[i][field] ^= 1;
            assert(!sample(broken));
        }
    }
    for (int i : {1, 3}) {
        auto offline = valid;
        offline[i][1] = offline[i][2] = 0;
        assert(!sample(offline));
    }
    auto changed = valid;
    changed[3][2] = 0x24;
    assert(!sample(changed));
    auto unknown = valid;
    unknown[0][2] = 0x99;
    assert(!sample(unknown));
    for (int cv : {0, 300, 500, 65535}) {
        auto invalid = valid;
        invalid[2][1] = static_cast<std::uint8_t>(cv >> 8);
        invalid[2][2] = static_cast<std::uint8_t>(cv);
        assert(!sample(invalid));
    }
    using ZowieDw::bars;
    static_assert(bars(367) == 0 && bars(368) == 1);
    static_assert(bars(375) == 1 && bars(376) == 2);
    static_assert(bars(388) == 2 && bars(389) == 3);
}
