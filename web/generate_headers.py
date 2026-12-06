#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Tự sinh các header PROGMEM từ web/*.html (chạy sau khi sửa HTML).

    python3 web/generate_headers.py

Sinh ra:
    SmartLock/web_ui.h      (PAGE_HTML <- web/index.html)
    wokwi/web_ui.h          (PAGE_HTML <- web/index.html, cho bản Wokwi)
    SmartLockCam/cam_view.h (VIEW_HTML <- web/cam.html)
"""
import os

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def read(rel):
    return open(os.path.join(BASE, rel), encoding="utf-8").read()

def write(rel, text):
    open(os.path.join(BASE, rel), "w", encoding="utf-8").write(text)

def wrap(var, html):
    return (
        "// TỰ ĐỘNG SINH TỪ web/ — KHÔNG SỬA TAY. Chạy: python3 web/generate_headers.py\n"
        f'const char {var}[] PROGMEM = R"rawliteral(\n'
        + html
        + ')rawliteral";\n'
    )

index_html = read("web/index.html")
cam_html = read("web/cam.html")

write("SmartLock/web_ui.h", wrap("PAGE_HTML", index_html))
write("wokwi/web_ui.h", wrap("PAGE_HTML", index_html))
write("SmartLockCam/cam_view.h", wrap("VIEW_HTML", cam_html))
print("đã sinh: SmartLock/web_ui.h, wokwi/web_ui.h, SmartLockCam/cam_view.h")
