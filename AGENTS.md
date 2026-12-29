# NetherEarth

A NEX program for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/NetherEarth.nex`. `make release` builds `build/release/NetherEarth.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- A `.z80` file is unpacked to RAM at start-up, from its `page` in `game.cfg` on.
  A place in it is a place in the unpacked memory, in every table, tool and call.
  `tools/originals.py` gives the tools those bytes.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h` or `src/disk/regions.h`: `make`
writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's, and it fits in 1 MB. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## How the game works

| Path | What it is | Where |
|---|---|---|
| `src/main.c` | the start, a frame of play, the course of a game | main memory |
| `src/sys.c` | memory windows, time, bytes of the original | main memory |
| `src/asks.c` | what the rules ask for, noted for the view and the panel | main memory |
| `src/rules/state.c` | the state, and small questions about it | main memory |
| `src/input.c`, `src/files.c` | controls; the saved game | main memory |
| `src/sound.c` | the beeper on the DAC through the copper, the music on the AY | main memory |
| `src/rules/` | the rules | bank 16 |
| `src/view/` | the world on Layer 2, the sprites | bank 17 |
| `src/ui/` | text, panel, radar, menus, construction, title | bank 18 |
| `data/` | our own art: colours, open ground, frames, fire. `tools/art/own.py` makes it | page 31 |

`src/game.h` has the page plan and the interfaces between the banks. `src/rules/rules.h` has the state and the interface of the rules. `docs/map.md` describes the original.

Banks call each other through main memory with `FAR`. `sp.py audit` lists those calls, because it does not see through a macro.

### Time

A pass of the original takes 10 frames. Here it is cut in 10 slices, and a frame does one: the ship and the enemy's builder, the robots by eights, the shots, the clock. At 60 Hz a pass has 12 frames, and two of them have no slice. When a picture is late, the next frame does the slices that are missing.

A menu calls `play_frame` too, so the world goes on. `ship_held` stops only the ship.

### Rules

- `src/rules/` changes the state and never draws. What must be seen or heard, it asks for with the functions at the end of `rules.h`. It has no hardware in it and compiles for the computer too, with `HOST`.
- A comment that starts with `Fault` marks a mistake of the original that is here on purpose.
- The order of the calls of `chance()` is part of the rules.
- Tables of the original come from the player's file, with `orig()`. None is in the source.
- After a change there, run `test/rules` as `test/README.md` says.

### Picture

Layer 2 has 320 x 256 pixels and is a ring: the pixel at X, Y of the world is always at X mod 320, Y mod 256. The scroll registers put the window of 224 x 208 on it. `ground_moved` asks for the new edges, and `ground_step` draws one part of them in a frame. There are two rings. What is on the screen already is drawn in the hidden one and copied.

The order from far to near is x - y from large to small, then y from small to large.

What moves is on sprites, with 4 bits a pixel. `movers.c` cuts the pieces in front of a mover out of its picture. It packs only the patterns that a cut touches. Robots share 96 patterns and take 6 or 8 by their height. A robot that finds none is drawn with the ground, a cell at a time.

`lines_left()` says how much of the frame is left. When it is not enough, a robot keeps its old cut for a frame, and changed ground and the radar wait.

The colours are in `tools/art/palette.py`. Robots of both sides have the same pictures, and the palette offset of the sprite makes the difference. After a change of the art:

```
python3 tools/art/paint.py && tools/masks.py make && tools/masks.py check
python3 tools/art/own.py
python3 tools/art/sheet.py ground robot        build/art/, beside the original
```

After a change of the colours, also run `tools/masks.py palette` for the sets of `gfx/pictures.json`.

### Text

All texts are the original's, by address. `say()` follows the codes in them, and `place()` puts a row and a column of the original's screen where it belongs on ours. The only words of our own are those after a save.

### Sound

The interrupt works out when the speaker of the original changes, and makes a level of that for each video line. The copper writes the levels to the DAC. A noise is short, so only its lines go to the copper. The music plays from the original's lists.

### What is different from the original

- The window is 224 x 208 pixels, not 160 x 160, and motion is smooth between the cells.
- The sides have colours of their own.
- A tone does not stop the game. A blast does, as in the original.
- A saved game goes to the card.
- The original's drawing can move the mark of a robot at the edge of the view for a pass. Here nothing in the picture changes the state.

### Traps

- `ZXN_NEXTREG` takes one plain number. An expression needs `ZXN_NEXTREGA`.
- A DMA length of 0 means 64K.
- Only `play_in()` and `rom_in()` change MMU1. The interrupt uses MMU1 for the copper's list and puts it back.
- zsdcc multiplies a signed byte by an unsigned one wrongly. Make both unsigned first.

### Tests

`test/README.md` says what each needs and checks.
