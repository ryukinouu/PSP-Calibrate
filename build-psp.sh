#!/bin/sh
# Builds the PSP parts. Runs inside the pspdev/pspdev container:
#   MSYS_NO_PATHCONV=1 docker run --rm -v "$P:/src:ro" -v "$P/out/psp:/out" pspdev/pspdev sh /src/build-psp.sh
# /src is the repository (read-only), /out receives calibrate.prx and EBOOT.PBP (and the
# .elf files, for looking into).
set -e
rm -rf /tmp/b
mkdir -p /tmp/b
cp -r /src/psp /tmp/b/
cd /tmp/b/psp/plugin
make
psp-size calibrate.elf
cp calibrate.prx calibrate.elf /out/
cd /tmp/b/psp/app
make
psp-size Calibrate.elf
cp EBOOT.PBP Calibrate.elf /out/
