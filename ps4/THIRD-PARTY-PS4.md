# Third-party components of the ORBIT PS4 build

Everything from the PS3 build (see THIRD-PARTY.txt: cJSON, Monocypher, QR Code generator, the
ORBIT font, ...) plus the following. No Sony SDK, no Sony files: the package contains no
sce_module/*.prx and no right.sprx; ORBIT only calls system libraries already on the console,
through the open-source OpenOrbis stubs.

| Component | Version | License | Use |
|---|---|---|---|
| OpenOrbis PS4 Toolchain (crt, library stubs, create-fself, create-gp4, PkgTool/LibOrbisPkg) | v0.5.4 | GPL-3.0 (toolchain), LGPL-3.0 (PkgTool/LibOrbisPkg) | build, start-up code, packaging |
| OpenOrbis musl libc fork | v0.5.4 | MIT | C library |
| zlib | 1.3.1 | zlib | compression (FreeType, images) |
| FreeType | 2.13.3 | FreeType License (FTL) | font rendering. Portions of this software are copyright (c) The FreeType Project (www.freetype.org). All rights reserved. |
| Mbed TLS | 2.28.10 | Apache-2.0 | TLS-PSK between consoles, HTTPS |
| GoldHEN Plugin SDK (https://github.com/GoldHEN/GoldHEN_Plugins_SDK), by SiSTRo, ctn123, OSM, jocover, bucanero, nik and the OpenOrbis team | main branch, 2025 | MIT (Copyright (c) 2022 GoldHEN) | 1.5.1: the GoldHEN jailbreak call (syscall 500, commands 0/2/3 and the jailbreak_backup layout) is written out in src/ps4_platform.c following the SDK's GoldHEN.h / GoldHEN.c / Syscall.c; the SDK library itself is not linked. Used once at start to read the installed games' param.sfo / icon0.png. Needs GoldHEN on the console. |

Source of the libraries: the official release archives (SHA-256 checked in tools/build_deps.sh).

## GoldHEN Plugin SDK license (MIT)

Copyright (c) 2022 GoldHEN

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and
associated documentation files (the "Software"), to deal in the Software without restriction,
including without limitation the rights to use, copy, modify, merge, publish, distribute,
sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or
substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT
NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT
OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
