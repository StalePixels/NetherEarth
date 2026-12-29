; sp.py asset: data/fire.bin
; symbol: art_fire
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_fire art
; art_fire is the first byte of data/fire.bin. No length is stored after the data.

SECTION BANK_15_H

PUBLIC _art_fire

_art_fire:
    BINARY "../../data/fire.bin"
