"""DeepSeek Pocket C3 USB mouse bridge for Windows. Requires pyserial."""
import ctypes
import os
import re
import sys
import time

FRAME = re.compile(rb"DP([MG])1 (-?[0-9]{1,2}) (-?[0-9]{1,2}) ([01])")


def decode(line):
    match = FRAME.fullmatch(line.strip())
    if not match:
        return None
    mode, raw_x, raw_y, raw_left = match.groups()
    dx, dy, left = map(int, (raw_x, raw_y, raw_left))
    if abs(dx) <= 15 and abs(dy) <= 15:
        return mode == b"G", dx, dy, bool(left)
    return None


# PC scan codes for the physical W, S, A, D positions.
SCAN_CODES = (0x11, 0x1F, 0x1E, 0x20)


def update_keys(send, old, new):
    for index, code in enumerate(SCAN_CODES):
        bit = 1 << index
        if (old ^ new) & bit:
            send(0, code, 0x0008 if new & bit else 0x000A, 0)
    return new


def main():
    if os.name != "nt":
        sys.exit("Эта версия программы работает в Windows.")
    try:
        import serial
        from serial.tools import list_ports
    except ImportError:
        sys.exit("Установи зависимость: py -m pip install pyserial")

    ports = list(list_ports.comports())
    for item in ports:
        print(f"{item.device} — {item.description}")
    port = sys.argv[1] if len(sys.argv) > 1 else input("COM-порт Pocket: ").strip()
    if not port:
        sys.exit("Укажи COM-порт своего Pocket.")
    mouse = ctypes.windll.user32.mouse_event
    mouse.argtypes = [ctypes.c_uint32, ctypes.c_int32, ctypes.c_int32,
                      ctypes.c_uint32, ctypes.c_size_t]
    mouse.restype = None
    keyboard = ctypes.windll.user32.keybd_event
    keyboard.argtypes = [ctypes.c_ubyte, ctypes.c_ubyte, ctypes.c_uint32, ctypes.c_size_t]
    keyboard.restype = None
    keys = 0
    held = False
    last_frame = 0.0
    try:
        with serial.Serial(port=None, baudrate=115200, timeout=0.15) as device:
            device.port = port
            device.rts = False
            device.dtr = False
            device.open()
            device.reset_input_buffer()
            print("На Pocket открой Экран ПК → USB-мышь или Игровой контроллер. Ctrl+C — выход.")
            while True:
                line = device.read_until(b"\n", 64)
                if line.strip() == b"DPM1 END":
                    break
                frame = decode(line)
                if frame is None:
                    if time.monotonic() - last_frame > 0.5:
                        keys = update_keys(keyboard, keys, 0)
                        if held:
                            mouse(4, 0, 0, 0, 0)
                            held = False
                    continue
                game, dx, dy, down = frame
                mask = 0
                if game:
                    mask = (dy < -1) | ((dy > 1) << 1) | ((dx < -1) << 2) | ((dx > 1) << 3)
                    dx = dy = 0
                keys = update_keys(keyboard, keys, mask)
                last_frame = time.monotonic()
                flags = 1 if dx or dy else 0
                if down != held:
                    flags |= 2 if down else 4
                if flags:
                    mouse(flags, dx, dy, 0, 0)
                held = down
    except KeyboardInterrupt:
        pass
    except (OSError, serial.SerialException) as error:
        sys.exit(f"Порт {port}: {error}")
    finally:
        update_keys(keyboard, keys, 0)
        if held:
            mouse(4, 0, 0, 0, 0)


if __name__ == "__main__":
    main()
