#!/usr/bin/env python3
"""Copy web/index.html into firmware/house_unit/web_page.h so the house ESP32 can serve it.
Run after every change to web/index.html:   python tools/embed_web.py
"""
from pathlib import Path

root = Path(__file__).resolve().parent.parent
html = (root / "web" / "index.html").read_text(encoding="utf-8")
delim = "PONDHTML"
assert ")" + delim not in html, "delimiter clash"
out = root / "firmware" / "house_unit" / "web_page.h"
out.write_text(
    "// AUTO-GENERATED from web/index.html by tools/embed_web.py - do not edit by hand.\n"
    "#pragma once\n#include <pgmspace.h>\n"
    f"const char WEB_PAGE[] PROGMEM = R\"{delim}(" + html + f"){delim}\";\n",
    encoding="utf-8",
)
print(f"wrote {out.relative_to(root)} ({len(html.encode('utf-8'))} bytes of HTML)")
