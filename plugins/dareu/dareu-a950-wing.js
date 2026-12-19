// @min-host-version: 1.4
// Dareu A950 Wing / Air, 2.4 GHz receiver and USB cable. Read-only battery request.
// https://github.com/Tsifrokayf/Device-Battery-Tray/blob/f093712853f79d8aa54ba6f58d50f7e4bb38fc00/lamzu_tray.py

const REPORT_LENGTH = 17;
const WIRED_PID = 0x1193;
const BATTERY_REQUEST = [0x08, 0x04, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x49];

export function Name() {
    return "Dareu A950 Wing";
}

export function VendorId() {
    return 0x260D;
}

export function ProductId() {
    return [0x1175, WIRED_PID];
}

export function GetBattery() {
    if (device.usagePage() !== 0xFF02 || device.usage() !== 0x02) {
        return null;
    }

    try {
        device.write(BATTERY_REQUEST, REPORT_LENGTH);
        for (let attempt = 0; attempt < 5; attempt++) {
            const reply = device.read(REPORT_LENGTH, 100);
            if (reply?.length !== REPORT_LENGTH || reply[0] !== 0x08 ||
                reply[1] !== 0x04 || reply[2] !== 0 || reply[6] > 100) {
                continue;
            }
            const checksum = reply.reduce((sum, byte) => sum + byte, 0) & 0xFF;
            if (checksum === 0x55) {
                return { name: Name(), percentage: reply[6], charging: reply[7] === 1,
                         wired: device.productId() === WIRED_PID };
            }
        }
    } catch {
        return null;
    }
    return null;
}
