; sp.py asset: data/ground.bin
; symbol: art_ground
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_ground art
; art_ground is the first byte of data/ground.bin. No length is stored after the data.

SECTION BANK_15_H

PUBLIC _art_ground

_art_ground:
    BINARY "../../data/ground.bin"
