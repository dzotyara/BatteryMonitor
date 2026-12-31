#pragma once

#include "src/core/IBatteryProvider.h"

class ZowieHidProvider final : public IBatteryProvider
{
public:
    std::wstring displayName() const override { return L"ZOWIE DW"; }
    std::vector<BatteryDevice> readDevices() override;
};
