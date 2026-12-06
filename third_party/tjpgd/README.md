# TJpgDec R0.03

ChaN's Tiny JPEG Decompressor (http://elm-chan.org/fsw/tjpgd/), as LVGL 9.2.2
ships it in `src/libs/tjpgd/` (LVGL splits `jd_decomp` into `jd_mcu_load` and
`jd_mcu_output` and adds `jd_restart`). Taken from there with the LVGL
configuration include and its `LV_USE_TJPGD` guard removed, and the grayscale
branch of `jd_mcu_output` that ChaN's R0.03 has and LVGL's copy leaves out put
back (marked in the code; the luma is clipped to 0..255); `tjpgdcnf.h` is
Sketch-O-Tron's (grayscale output).

Licence (ChaN, kept in `tjpgd.c`): free software with no warranty, no
restriction on use; redistributions of source code must retain the copyright
notice. LVGL's changes are under LVGL's MIT licence.

Used by `core/image/decode.cpp` for baseline JPEG files: it decodes block by
block in a 4 KB work area, so a 160 x 160 picture needs the 25.6 KB grey image
and little more (REQ-CHAT-20261205-017).
