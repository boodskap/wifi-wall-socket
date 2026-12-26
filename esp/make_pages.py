#!/usr/bin/env python3
"""Puts the two web pages into wifi_switch/pages.h. Run it after changing page.html or settings.html."""
import pathlib
here = pathlib.Path(__file__).resolve().parent
page = next(p for p in (here / "page.html", here.parent / "firmware" / "page.html", here.parent / "page.html") if p.exists())
out = "// Made by make_pages.py from page.html and settings.html. Change those, not this.\n#pragma once\n#include <Arduino.h>\n"
for name, file in (("PAGE", page), ("SETTINGS_PAGE", here / "settings.html")):
    text = file.read_text(encoding="utf-8").strip()
    assert ')PAGE"' not in text
    out += 'static const char %s[] PROGMEM = R"PAGE(%s)PAGE";\n' % (name, text)
(here / "wifi_switch" / "pages.h").write_text(out, encoding="utf-8")
