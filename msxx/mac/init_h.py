#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Whether the translated game's header knows the Mac (msxx/build.sh asks before it compiles).

Apple's object files have no aliases, so every translated function needs the header's Mac form. A header from a translator without
our patch lacks it, and 46,000 functions would fail to compile. No header yet is no mistake: the translation comes later.
"""
import pathlib
import sys

header = pathlib.Path(sys.argv[1])
if header.exists():
    text = header.read_text(encoding="utf-8")
    if "#if REX_PLATFORM_MAC" not in text or "(REX_PLATFORM_MAC && REX_ARCH_ARM64)" not in text:
        sys.exit(f"{header.name} was made by a translator without rexglue.patch. Delete the folder generated/ and translate again.")
