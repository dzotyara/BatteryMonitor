// @min-host-version: 1.4
// WLmouse 2.4 GHz receivers, read-only battery query.
// Protocol: https://github.com/OpenMouse-Project/mouse-protocol/blob/93c4cc601d448ea481eb59d7b785eec75ae16ec2/src/drivers/wlmouse/hid.ts

const REPORT_LENGTH = 65; // One report ID byte plus 64 data bytes.
const BATTERY_REQUEST = [0x00, 0x00, 0x00, 0x02, 0x02, 0x00, 0x83];
const MODELS = new Map([
    [0xA868, "WLmouse Beast X Mini Pro"],
    [0xA870, "WLmouse Beast X Pro"],
    [0xA878, "WLmouse Sword X 8K"],
    [0xA880, "WLmouse Beast X Max"],
    [0xA883, "WLmouse Beast X 8K"],
    [0xA885, "WLmouse Beast X Mini"],
]);

export function Name() {
    return "WLmouse Beast X / Sword X";
}

export function VendorId() {
    return 0x36A7;
}

export function ProductId() {
    return Array.from(MODELS.keys());
}

export function GetBattery() {
    const name = MODELS.get(device.productId());
    if (!name || device.usagePage() !== 0xFFFF || device.usage() !== 0) {
        return null;
    }

    try {
        device.sendFeature(BATTERY_REQUEST, REPORT_LENGTH);

        // The receiver can echo the request while waiting for the mouse.
        for (let attempt = 0; attempt < 6; attempt++) {
            device.pause(60);
            const report = device.getFeature(REPORT_LENGTH);
            if (!report?.length) {
                continue;
            }

            // hidapi can return the payload with or without the zero report ID.
            const offset = report[0] === 0 ? 1 : 0;
            if (report.length < offset + 8 || report[offset + 2] !== 0x02 ||
                report[offset + 3] !== 0x02 || report[offset + 4] !== 0x00 ||
                report[offset + 5] !== 0x83) {
                continue;
            }

            const status = report[offset];
            if (status === 0xA2) {
                return null;
            }
            if (status === 0xA1) {
                const percentage = report[offset + 7];
                return percentage <= 100
                    ? { name, percentage, charging: report[offset + 6] === 1 }
                    : null;
            }
        }
    } catch {
        // The host can try another HID path if this interface cannot read the report.
        return null;
    }
    return null;
}
