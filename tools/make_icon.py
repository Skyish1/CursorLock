#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""CursorLock 图标生成器。

与 src/ui/tray.cpp 的 CreateAppIcon() 使用完全相同的几何系数与颜色
（外圆环 + 中心点 + 十字线，琥珀金 RGB(232,180,74)，见 src/ui/theme.h::AppIconAmber），直接按目标尺寸渲染，
生成带 alpha 通道的多尺寸 CursorLock.ico（16 / 24 / 32 / 48 / 256）。

CursorLock.rc 把它作为 IDI_APPICON 嵌入 exe，因此资源管理器、任务栏、
Alt+Tab 与窗口标题栏都会显示这个图标。

无任何第三方依赖：只用标准库 struct / zlib 手写 PNG 打包的 ICO 容器。

用法：
    python tools/make_icon.py [输出 .ico 路径]

注意：如果修改 src/ui/tray.cpp 里 CreateAppIcon() 的形状或 src/ui/theme.h 的颜色，
请同步修改本文件并重新生成，保持「文件图标」与「运行时图标」一致。
"""

import os
import struct
import sys
import zlib

GOLD = (232, 180, 74)   # 与 src/ui/theme.h 里 AppIconAmber 一致
SIZES = (16, 24, 32, 48, 256)


def icon_cov(d, r):
    """与 IconCov() 一致的线性覆盖率（1px 过渡带 -> 抗锯齿）。"""
    t = r + 0.5 - d
    if t <= 0.0:
        return 0.0
    if t >= 1.0:
        return 1.0
    return t


def render(size):
    """渲染 size x size 的 RGBA 字节串（自上而下，R,G,B,A 顺序）。"""
    r_out = size * 0.455
    ring_w = size * 0.105
    r_in = size * 0.175
    arm_half = size * 0.055
    inner_ring = r_out - ring_w * 0.5
    c = (size - 1) * 0.5
    stride = size * 4
    buf = bytearray(stride * size)

    for y in range(size):
        dy = y - c
        row = y * stride
        for x in range(size):
            dx = x - c
            d = (dx * dx + dy * dy) ** 0.5
            a_ring = icon_cov(d, r_out) * (1.0 - icon_cov(d, r_out - ring_w))
            a_dot = icon_cov(d, r_in)
            a = a_ring if a_ring > a_dot else a_dot
            if d <= r_out:
                a_c = max(icon_cov(abs(dy), arm_half),
                          icon_cov(abs(dx), arm_half)) * (1.0 - icon_cov(d, inner_ring))
                if a_c > a:
                    a = a_c
            if a > 0.0:
                i = row + x * 4
                buf[i] = GOLD[0]        # R
                buf[i + 1] = GOLD[1]    # G
                buf[i + 2] = GOLD[2]    # B
                buf[i + 3] = int(a * 255.0 + 0.5)   # A
    return bytes(buf)


def _chunk(tag, data):
    blob = tag + data
    return struct.pack(">I", len(data)) + blob + struct.pack(">I", zlib.crc32(blob) & 0xFFFFFFFF)


def make_png(size, rgba):
    """把 RGBA 字节串编码成 PNG。"""
    stride = size * 4
    raw = bytearray()
    for y in range(size):
        raw.append(0)          # filter type: None
        raw += rgba[y * stride:(y + 1) * stride]
    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n"
            + _chunk(b"IHDR", ihdr)
            + _chunk(b"IDAT", zlib.compress(bytes(raw), 9))
            + _chunk(b"IEND", b""))


def make_ico(images):
    """images = [(size, png_bytes), ...] -> ICO 文件字节。"""
    entries = b""
    body = b""
    offset = 6 + 16 * len(images)
    for size, png in images:
        dim = 0 if size >= 256 else size      # ICO 用 0 表示 256
        entries += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(png), offset)
        body += png
        offset += len(png)
    return struct.pack("<HHH", 0, 1, len(images)) + entries + body


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(here), "CursorLock.ico")
    images = [(s, make_png(s, render(s))) for s in SIZES]
    with open(out, "wb") as f:
        f.write(make_ico(images))
    print("wrote %s (%d bytes, sizes=%s)" % (out, os.path.getsize(out), ",".join(str(s) for s in SIZES)))


if __name__ == "__main__":
    main()
