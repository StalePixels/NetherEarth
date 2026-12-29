; sp.py asset: data/tiles.bin
; symbol: art_tiles
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove art_tiles art
; art_tiles is the first byte of data/tiles.bin. No length is stored after the data.

SECTION BANK_15_H

PUBLIC _art_tiles

_art_tiles:
    BINARY "../../data/tiles.bin"
