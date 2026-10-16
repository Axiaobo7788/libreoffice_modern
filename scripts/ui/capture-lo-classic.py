#!/usr/bin/env python3
"""Capture one owned LibreOffice X11 client window for Classic qualification.

The window must match a profile marker in its process command line, a title
fragment, and WM_CLASS.  Failing closed on those three identities prevents a
visual-reference run from capturing an unrelated desktop window.
"""

from __future__ import annotations

import argparse
import ctypes
import ctypes.util
import re
import subprocess
import time
from pathlib import Path

from PIL import Image


ULONG = ctypes.c_ulong
INT = ctypes.c_int
POINTER = ctypes.c_void_p


class ClientData(ctypes.Union):
    _fields_ = [
        ("bytes", ctypes.c_char * 20),
        ("shorts", ctypes.c_short * 10),
        ("longs", ctypes.c_long * 5),
    ]


class ClientMessage(ctypes.Structure):
    _fields_ = [
        ("type", INT),
        ("serial", ULONG),
        ("send_event", INT),
        ("display", POINTER),
        ("window", ULONG),
        ("message_type", ULONG),
        ("format", INT),
        ("data", ClientData),
    ]


class XEvent(ctypes.Union):
    _fields_ = [("client", ClientMessage), ("padding", ctypes.c_long * 24)]


class XImage(ctypes.Structure):
    _fields_ = [
        ("width", INT), ("height", INT), ("xoffset", INT), ("format", INT),
        ("data", POINTER), ("byte_order", INT), ("bitmap_unit", INT),
        ("bitmap_bit_order", INT), ("bitmap_pad", INT), ("depth", INT),
        ("bytes_per_line", INT), ("bits_per_pixel", INT),
        ("red_mask", ULONG), ("green_mask", ULONG), ("blue_mask", ULONG),
    ]


def window_properties(window: str) -> str:
    return subprocess.check_output(
        ["xprop", "-id", window, "_NET_WM_PID", "_NET_WM_NAME", "WM_CLASS"],
        stderr=subprocess.DEVNULL,
        text=True,
        errors="replace",
    )


def find_owned_window(profile_marker: str, title: str, window_class: str) -> tuple[int, int, str]:
    root = subprocess.check_output(
        ["xprop", "-root", "_NET_CLIENT_LIST"], text=True, errors="replace")
    matches: list[tuple[int, int, str]] = []
    marker = profile_marker.encode()
    for window in re.findall(r"0x[0-9a-f]+", root):
        try:
            properties = window_properties(window)
        except subprocess.CalledProcessError:
            continue
        pid_match = re.search(r"_NET_WM_PID\(CARDINAL\) = (\d+)", properties)
        if not pid_match or title not in properties or window_class not in properties:
            continue
        pid = int(pid_match.group(1))
        command_line = Path("/proc") / str(pid) / "cmdline"
        if command_line.is_file() and marker in command_line.read_bytes():
            matches.append((int(window, 16), pid, properties))
    if len(matches) != 1:
        raise RuntimeError(f"expected one owned LibreOffice window, found {len(matches)}")
    return matches[0]


def xlib() -> ctypes.CDLL:
    library = ctypes.CDLL(ctypes.util.find_library("X11"))
    library.XOpenDisplay.argtypes = [ctypes.c_char_p]
    library.XOpenDisplay.restype = POINTER
    library.XDefaultRootWindow.argtypes = [POINTER]
    library.XDefaultRootWindow.restype = ULONG
    library.XMoveResizeWindow.argtypes = [POINTER, ULONG, INT, INT, ctypes.c_uint, ctypes.c_uint]
    library.XRaiseWindow.argtypes = [POINTER, ULONG]
    library.XSync.argtypes = [POINTER, INT]
    library.XInternAtom.argtypes = [POINTER, ctypes.c_char_p, INT]
    library.XInternAtom.restype = ULONG
    library.XSendEvent.argtypes = [POINTER, ULONG, INT, ctypes.c_long, ctypes.c_void_p]
    library.XGetGeometry.argtypes = [
        POINTER, ULONG, ctypes.POINTER(ULONG), ctypes.POINTER(INT), ctypes.POINTER(INT),
        ctypes.POINTER(ctypes.c_uint), ctypes.POINTER(ctypes.c_uint),
        ctypes.POINTER(ctypes.c_uint), ctypes.POINTER(ctypes.c_uint),
    ]
    library.XGetImage.argtypes = [
        POINTER, ULONG, INT, INT, ctypes.c_uint, ctypes.c_uint, ULONG, INT]
    library.XGetImage.restype = ctypes.POINTER(XImage)
    library.XDestroyImage.argtypes = [ctypes.POINTER(XImage)]
    library.XCloseDisplay.argtypes = [POINTER]
    return library


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--profile-marker", required=True)
    parser.add_argument("--title", required=True)
    parser.add_argument("--window-class", default="libreofficedev-writer")
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--width", type=int, default=1280)
    parser.add_argument("--height", type=int, default=800)
    parser.add_argument("--settle-seconds", type=float, default=1.0)
    args = parser.parse_args()

    if args.width < 320 or args.height < 240 or args.settle_seconds < 0:
        raise ValueError("capture geometry or settle delay is invalid")
    window, pid, properties = find_owned_window(
        args.profile_marker, args.title, args.window_class)

    library = xlib()
    display = library.XOpenDisplay(None)
    if not display:
        raise RuntimeError("X11 display is unavailable")
    root = library.XDefaultRootWindow(display)
    event = XEvent()
    event.client.type = 33  # ClientMessage
    event.client.display = display
    event.client.window = window
    event.client.message_type = library.XInternAtom(display, b"_NET_WM_STATE", 0)
    event.client.format = 32
    event.client.data.longs[:] = [
        0,  # remove
        library.XInternAtom(display, b"_NET_WM_STATE_MAXIMIZED_VERT", 0),
        library.XInternAtom(display, b"_NET_WM_STATE_MAXIMIZED_HORZ", 0),
        1,
        0,
    ]
    library.XSendEvent(display, root, 0, (1 << 20) | (1 << 19), ctypes.byref(event))
    library.XSync(display, 0)
    time.sleep(0.5)
    library.XMoveResizeWindow(display, window, 40, 40, args.width, args.height)
    library.XRaiseWindow(display, window)
    library.XSync(display, 0)

    actual_width = ctypes.c_uint()
    actual_height = ctypes.c_uint()
    root_return = ULONG()
    x = INT()
    y = INT()
    border = ctypes.c_uint()
    depth = ctypes.c_uint()
    for _ in range(30):
        time.sleep(0.1)
        library.XGetGeometry(
            display, window, ctypes.byref(root_return), ctypes.byref(x), ctypes.byref(y),
            ctypes.byref(actual_width), ctypes.byref(actual_height),
            ctypes.byref(border), ctypes.byref(depth))
        if (actual_width.value, actual_height.value) == (args.width, args.height):
            break
    if (actual_width.value, actual_height.value) != (args.width, args.height):
        raise RuntimeError(
            f"window manager did not apply client size: "
            f"{actual_width.value}x{actual_height.value}")
    time.sleep(args.settle_seconds)

    raw = library.XGetImage(
        display, window, 0, 0, actual_width, actual_height, 2**64 - 1, 2)
    if not raw:
        raise RuntimeError("XGetImage failed")
    image = raw.contents
    if image.bits_per_pixel != 32 or image.byte_order != 0 or image.red_mask != 0xFF0000:
        raise RuntimeError("unsupported XImage pixel layout")
    pixels = ctypes.string_at(image.data, image.bytes_per_line * image.height)
    captured = Image.frombytes(
        "RGB", (image.width, image.height), pixels, "raw", "BGRX", image.bytes_per_line)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    captured.save(args.output)
    library.XDestroyImage(raw)
    library.XCloseDisplay(display)

    title_match = re.search(r"_NET_WM_NAME.*= (.*)", properties)
    print({
        "window": hex(window), "pid": pid, "size": captured.size,
        "title": title_match.group(1) if title_match else args.title,
        "output": str(args.output),
    })
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
