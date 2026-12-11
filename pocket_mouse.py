"""DeepSeek Pocket C3 USB mouse bridge for Windows. Requires pyserial."""
import ctypes
import os
import re
import sys
import time

FRAME = re.compile(rb"DPM1 (-?[0-9]{1,2}) (-?[0-9]{1,2}) ([01])")


def decode(line):
    match = FRAME.fullmatch(line.strip())
    if not match:
        return None
    dx, dy, left = map(int, match.groups())
    if abs(dx) <= 15 and abs(dy) <= 15:
        return dx, dy, bool(left)
    return None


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
    held = False
    last_frame = 0.0
    try:
        with serial.Serial(port=None, baudrate=115200, timeout=0.15) as device:
            device.port = port
            device.rts = False
            device.dtr = False
            device.open()
            device.reset_input_buffer()
            print("На Pocket открой Экран ПК → USB-мышь. Ctrl+C — выход.")
            while True:
                line = device.read_until(b"\n", 64)
                if line.strip() == b"DPM1 END":
                    break
                frame = decode(line)
                if frame is None:
                    if held and time.monotonic() - last_frame > 0.5:
                        mouse(4, 0, 0, 0, 0)
                        held = False
                    continue
                dx, dy, down = frame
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
        if held:
            mouse(4, 0, 0, 0, 0)


if __name__ == "__main__":
    main()
