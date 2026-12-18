#!/bin/sh
set -eu
export PATH="${VITASDK:?Set VITASDK}/bin:$PATH"
common="$VITASDK/share/gcc-arm-vita-eabi/samples/common"
python3 engine/generate.py "$1" generated
python3 lift.py "$1" > lifted.h
arm-vita-eabi-gcc -O3 -fno-math-errno -Wl,-q,-z,nocopyreloc -DVITA_TEST -I"$common" main.c "$common/debugScreen.c" -lSceDisplay_stub -lSceCtrl_stub -lSceAudio_stub -lSceProcessmgr_stub -lm -o test.elf
vita-elf-create test.elf test.velf
vita-make-fself test.velf eboot.bin
vita-mksfoex -s TITLE_ID=RRRV00001 -s APP_VER=00.18 "RRR Recomp Test" param.sfo
vita-pack-vpk -s param.sfo -b eboot.bin RRR-Test-0.18.vpk
