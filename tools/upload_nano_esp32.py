"""Upload firmware to an Arduino Nano ESP32 using esptool instead of DFU.

Why: with our firmware, PlatformIO's 1200 bps touch reboots the board into the
ESP32-S3 ROM download mode (USB VID:PID 303A:1001), not into Arduino DFU
(2341:0070), so the stock DFU upload fails with "No DFU capable USB device".

What it does:
  1. If the board runs the application (Arduino USB 2341:0070), send a 1200 bps
     touch so it reboots into the ROM download mode.
  2. Wait for the ESP32-S3 download port (303A:1001).
  3. Write ONLY the application image into both OTA app slots (app0 and app1),
     so it runs no matter which slot otadata selects. The Arduino bootloader,
     partition table and the factory (DFU recovery) partition are left intact.
  4. Hard reset and wait for the application's serial port to come back.

Usage: python upload_nano_esp32.py --esptool <esptool.py> [--port COMx] <firmware.bin>
"""

import argparse
import subprocess
import sys
import time

import serial
from serial.tools import list_ports

ARDUINO_USB = (0x2341, 0x0070)  # application running (TinyUSB CDC + DFU runtime)
ESP_ROM_USB = (0x303A, 0x1001)  # ESP32-S3 USB-Serial/JTAG, ROM download mode

# Application slots from the board's partition table (app3M_fat9M_fact512k_16MB.csv).
APP_SLOT_OFFSETS = ("0x10000", "0x310000")

UPLOAD_BAUD = "921600"
WAIT_FOR_ROM_PORT_S = 15
WAIT_FOR_APP_PORT_S = 15


def ports_with_id(usb_id):
    vid, pid = usb_id
    return [p.device for p in list_ports.comports() if p.vid == vid and p.pid == pid]


def usb_id_of(port_name):
    for p in list_ports.comports():
        if p.device.lower() == port_name.lower() and p.vid is not None:
            return (p.vid, p.pid)
    return None


def wait_for_port(usb_id, timeout_s):
    deadline = time.time() + timeout_s
    while time.time() < deadline:
        found = ports_with_id(usb_id)
        if found:
            return found[0]
        time.sleep(0.2)
    return None


def touch_1200(port):
    print(f"[upload] 1200 bps touch on {port} -> reboot into download mode")
    try:
        s = serial.Serial(port, 1200)
        s.dtr = False
        s.close()
    except serial.SerialException as exc:
        # The port often disappears while closing; that is expected.
        print(f"[upload] (port closed during touch: {exc})")


def find_download_port(requested_port):
    rom_ports = ports_with_id(ESP_ROM_USB)
    if rom_ports:
        print(f"[upload] board already in download mode on {rom_ports[0]}")
        return rom_ports[0]

    app_port = None
    if requested_port:
        requested_id = usb_id_of(requested_port)
        if requested_id == ESP_ROM_USB:
            return requested_port
        if requested_id == ARDUINO_USB:
            app_port = requested_port
    if app_port is None:
        app_ports = ports_with_id(ARDUINO_USB)
        app_port = app_ports[0] if app_ports else None

    if app_port is None:
        print("[upload] ERROR: Nano ESP32 not found on USB.")
        print("[upload] Connect the board, or force download mode: connect B1 to GND,")
        print("[upload] press RST, then disconnect B1 and run the upload again.")
        sys.exit(1)

    touch_1200(app_port)
    rom_port = wait_for_port(ESP_ROM_USB, WAIT_FOR_ROM_PORT_S)
    if rom_port is None:
        print(f"[upload] ERROR: download port did not appear within {WAIT_FOR_ROM_PORT_S} s.")
        print("[upload] Force download mode: connect B1 to GND, press RST, disconnect B1, retry.")
        sys.exit(1)
    print(f"[upload] download mode on {rom_port}")
    return rom_port


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--esptool", required=True, help="path to esptool.py")
    parser.add_argument("--port", default="", help="optional serial port (COMx)")
    parser.add_argument("firmware", help="application image (firmware.bin)")
    args = parser.parse_args()

    port = find_download_port(args.port.strip())

    flash_args = []
    for offset in APP_SLOT_OFFSETS:
        flash_args += [offset, args.firmware]

    cmd = [
        sys.executable, args.esptool,
        "--chip", "esp32s3",
        "--port", port,
        "--baud", UPLOAD_BAUD,
        "--before", "default_reset",
        "--after", "hard_reset",
        "write_flash", "-z",
    ] + flash_args
    result = subprocess.run(cmd)
    if result.returncode != 0:
        print(f"[upload] ERROR: esptool failed with code {result.returncode}")
        sys.exit(result.returncode)

    app_port = wait_for_port(ARDUINO_USB, WAIT_FOR_APP_PORT_S)
    if app_port:
        print(f"[upload] firmware running, serial log on {app_port}")
    else:
        print("[upload] WARNING: application serial port did not appear; press RST if needed.")


if __name__ == "__main__":
    main()
