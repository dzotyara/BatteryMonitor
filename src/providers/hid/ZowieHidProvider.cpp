#include "ZowieHidProvider.h"
#include "HidApiLock.h"
#include "ZowieDwProtocol.h"
#include "src/scripting/HidProbe.h"
#include "util/Logger.h"

#include <memory>
#include <windows.h>
#include <hidapi_winapi.h>

namespace
{
// Coordinate with other DW monitors using the same request/reply channel.
// Skip this poll if busy instead of blocking the other HID providers.
class QueryLock
{
public:
    QueryLock() : handle(CreateMutexW(nullptr, FALSE, L"Local\\ZowieU2DW.HidQuery.v1"))
    {
        if (handle) {
            const DWORD result = WaitForSingleObject(handle, 0);
            acquired = result == WAIT_OBJECT_0 || result == WAIT_ABANDONED;
        }
    }

    ~QueryLock()
    {
        if (acquired) ReleaseMutex(handle);
        if (handle) CloseHandle(handle);
    }

    QueryLock(const QueryLock &) = delete;
    QueryLock &operator=(const QueryLock &) = delete;
    explicit operator bool() const { return acquired; }

private:
    HANDLE handle;
    bool acquired = false;
};

using HidHandle = std::unique_ptr<hid_device, decltype(&hid_close)>;

int exchange(hid_device *output, hid_device *input,
             const ZowieDw::Report &request, ZowieDw::Report &reply)
{
    // Drop queued replies before each command. Never spin on a noisy interface.
    for (int i = 0; i < 8; ++i) {
        const int pending = hid_read_timeout(input, reply.data(), reply.size(), 0);
        if (pending < 0) return -1;
        if (pending > 0) continue;

        if (hid_write(output, request.data(), request.size()) != static_cast<int>(request.size())) {
            return -1;
        }
        return hid_read_timeout(input, reply.data(), reply.size(), 900);
    }
    return -1;
}
} // namespace

std::vector<BatteryDevice> ZowieHidProvider::readDevices()
{
    std::lock_guard<std::recursive_mutex> hidLock(hidApiMutex());
    if (hid_init() != 0) return {};

    HidProbe probe({0x04A5}, {0x800A});
    std::string inputPath, outputPath;
    for (auto &iface : probe.candidates()) {
        const bool input = iface.usagePage == 0xFF04;
        if (!input && iface.usagePage != 0xFF03) continue;

        // Pure input collections also populate inDataLen but return false.
        HidProbe::fillReportLengths(&iface);
        const auto length = input ? iface.inDataLen : iface.outDataLen;
        if (length + 1 != ZowieDw::Report{}.size()) continue;
        auto &path = input ? inputPath : outputPath;
        if (!path.empty()) {
            LOG_VERBOSE("[ZOWIE] ambiguous DW receiver interfaces");
            return {};
        }
        path = iface.path;
    }
    if (inputPath.empty() || outputPath.empty()) return {};

    QueryLock lock;
    if (!lock) return {};
    HidHandle input(hid_open_path(inputPath.c_str()), hid_close);
    HidHandle output(hid_open_path(outputPath.c_str()), hid_close);
    GUID inId{}, outId{};
    if (!input || !output || hid_winapi_get_container_id(input.get(), &inId) != 0 ||
        hid_winapi_get_container_id(output.get(), &outId) != 0 || !IsEqualGUID(inId, outId)) {
        LOG_VERBOSE("[ZOWIE] could not pair DW input and output collections");
        return {};
    }

    const auto voltage = ZowieDw::readCentivolts([&](const auto &request, auto &reply) {
        return exchange(output.get(), input.get(), request, reply);
    });
    if (!voltage) {
        LOG_VERBOSE("[ZOWIE] no valid EC-DW battery sample (offline or unsupported firmware)");
        return {};
    }

    constexpr BatteryLevel levels[] = { BatteryLevel::Empty, BatteryLevel::Low,
                                        BatteryLevel::Medium, BatteryLevel::Full };
    BatteryDevice mouse;
    mouse.type = BatteryDevice::Type::Hid;
    mouse.id = L"zowie:04A5:800A";
    // The enhanced receiver is shared across DW models. Use the EC2-DW profile.
    mouse.name = L"ZOWIE DW (EC2-DW)";
    mouse.connected = true;
    mouse.batteryMillivolts = *voltage * 10;
    mouse.level = levels[ZowieDw::bars(*voltage)];
    return {mouse};
}
