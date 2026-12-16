#!/usr/bin/env python3
import argparse
import binascii
import struct
import sys
import time
from PIL import Image
import serial

SYNC = b"\xAA\x55"
CMD_FRAME_BEGIN = 0x01
CMD_FRAME_END   = 0x02
CMD_WRITE_RECT  = 0x03
CMD_SET_MODE    = 0x04
CMD_GET_INFO    = 0x05

RESP_ACK  = b"\x06"
RESP_NACK = b"\x15"


def crc16_ccitt(data: bytes) -> int:
    # Same CRC as the firmware: poly 0x1021, init 0xFFFF, MSB first.
    return binascii.crc_hqx(data, 0xFFFF)


def query_info(ser: serial.Serial):
    ser.write(SYNC + bytes([CMD_GET_INFO]))
    ser.flush()
    data = ser.read(7)
    if len(data) != 7:
        raise RuntimeError("MCU did not answer GET_INFO")
    width, height, max_pixels = struct.unpack("<HHH", data[:6])
    return width, height, max_pixels, data[6]


def image_to_rgb565_bytes(img_path: str, width: int, height: int,
                          background=(0, 0, 0), stretch: bool = False) -> bytes:
    img = Image.open(img_path)
    if img.mode in ("RGBA", "LA", "PA") or "transparency" in img.info:
        # Alpha is composed over the background colour: plain convert("RGB")
        # would keep the invisible RGB, which is often all zero.
        rgba = img.convert("RGBA")
        base = Image.new("RGBA", rgba.size, tuple(background) + (255,))
        img = Image.alpha_composite(base, rgba)
    img = img.convert("RGB")

    if stretch:
        canvas = img.resize((width, height), Image.Resampling.LANCZOS)
    else:
        # Keep the aspect ratio, then centre the result on a background canvas.
        scale = min(width / img.width, height / img.height)
        size = (max(1, round(img.width * scale)), max(1, round(img.height * scale)))
        resized = img.resize(size, Image.Resampling.LANCZOS)
        canvas = Image.new("RGB", (width, height), tuple(background))
        canvas.paste(resized, ((width - size[0]) // 2, (height - size[1]) // 2))

    raw_rgb = canvas.tobytes()
    out = bytearray(width * height * 2)

    j = 0
    for i in range(0, len(raw_rgb), 3):
        r = raw_rgb[i]
        g = raw_rgb[i + 1]
        b = raw_rgb[i + 2]
        rgb565 = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        out[j] = rgb565 & 0xFF
        out[j + 1] = (rgb565 >> 8) & 0xFF
        j += 2
    return bytes(out)


def send_cmd_wait_ack(ser: serial.Serial, payload: bytes, retries: int = 3) -> bool:
    for _ in range(retries):
        ser.write(SYNC + payload)
        ser.flush()
        resp = ser.read(1)
        if resp == RESP_ACK:
            return True
        time.sleep(0.02)
        ser.reset_input_buffer()
    return False


def draw_progress(done: int, total: int, elapsed: float) -> None:
    width = 30
    filled = int(width * done / total)
    bar = "#" * filled + "-" * (width - filled)
    sys.stdout.write(f"\r[{bar}] {100 * done / total:5.1f}%  y={done:3d}/{total}  {elapsed:5.2f}s")
    sys.stdout.flush()


def stream_framebuffer(ser: serial.Serial, fb_bytes: bytes, width: int, height: int,
                       rows_per_chunk: int, double_buffer: bool = True) -> None:
    if not send_cmd_wait_ack(ser, bytes([CMD_SET_MODE, 1 if double_buffer else 0])):
        raise RuntimeError("MCU did not ACK SET_MODE")

    t0 = time.perf_counter()

    if not send_cmd_wait_ack(ser, bytes([CMD_FRAME_BEGIN])):
        raise RuntimeError("MCU did not ACK FRAME_BEGIN")

    row_stride = width * 2
    for y in range(0, height, rows_per_chunk):
        h = min(rows_per_chunk, height - y)
        chunk = fb_bytes[y * row_stride : (y + h) * row_stride]
        body = struct.pack("<BHHHH", CMD_WRITE_RECT, 0, y, width, h) + chunk
        packet = body + struct.pack("<H", crc16_ccitt(body))

        if not send_cmd_wait_ack(ser, packet):
            print()
            raise RuntimeError(f"Failed to send chunk at y={y}")

        draw_progress(y + h, height, time.perf_counter() - t0)

    if not send_cmd_wait_ack(ser, bytes([CMD_FRAME_END])):
        raise RuntimeError("MCU did not ACK FRAME_END")

    elapsed = time.perf_counter() - t0
    mode = "double buffer" if double_buffer else "direct"
    print()
    print(f"[OK] Frame streamed in {elapsed:.2f} s ({len(fb_bytes) / 1024:.1f} KB, {mode})")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Stream an image to SSD1963 over USB Serial.")
    parser.add_argument("port", help="Serial port (e.g. COM5 or /dev/ttyACM0)")
    parser.add_argument("image", help="Path to input image (PNG, JPG, BMP)")
    parser.add_argument("--stretch", action="store_true",
                        help="Resize to the full panel, ignoring the aspect ratio "
                             "(default: fit and centre)")
    parser.add_argument("--background", default="000000",
                        help="Colour behind the alpha channel, RRGGBB (default 000000)")
    parser.add_argument("--single-buffer", action="store_true",
                        help="Draw on the visible page: the frame shows up while it is transferred "
                             "(default: double buffering, flipped in at FRAME_END)")
    args = parser.parse_args()

    if len(args.background) != 6:
        parser.error("--background wants six hex digits, e.g. FFFFFF")
    bg = tuple(int(args.background[i:i + 2], 16) for i in (0, 2, 4))

    with serial.Serial(args.port, baudrate=115200, timeout=1.0) as ser:
        time.sleep(0.2)
        ser.reset_input_buffer()

        width, height, max_pixels, pages = query_info(ser)
        print(f"[i] panel {width}x{height}, {pages} pages, {max_pixels} pixels per chunk")

        fb = image_to_rgb565_bytes(args.image, width, height, bg, args.stretch)
        rows_per_chunk = max(1, max_pixels // width)
        stream_framebuffer(ser, fb, width, height, rows_per_chunk,
                           double_buffer=not args.single_buffer)
