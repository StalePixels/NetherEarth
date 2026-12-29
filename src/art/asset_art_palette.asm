; sp.py asset: data/palette.bin
; symbol: art_palette
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_palette art
; art_palette is the first byte of data/palette.bin. No length is stored after the data.

SECTION BANK_15_H

PUBLIC _art_palette

_art_palette:
    BINARY "../../data/palette.bin"
