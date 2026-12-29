; sp.py asset: data/tilepal.bin
; symbol: art_tilepal
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_tilepal art
; art_tilepal is the first byte of data/tilepal.bin. No length is stored after the data.

SECTION BANK_15_H

PUBLIC _art_tilepal

_art_tilepal:
    BINARY "../../data/tilepal.bin"
