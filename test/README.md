# Tests

The tape must be in `original/`. A 48K ROM is needed for the rules.

| Variable | |
|---|---|
| `NETHER_HARNESS` | the folder of pinesy-harness |
| `NETHER_IMAGES` | a folder for SD card images |
| `NETHER_BUILD` | `debug`, the default, or `release` |

## The rules

```
cc -O2 -DHOST -o build/test/rules test/rules/rules.c test/z80.c src/rules/*.c
build/test/rules 48.rom original/NETHEREA.TAP SEED PASSES [-e]
```

It plays a game by the seed twice: with the original's own code in a small Z80, and with `src/rules`. After each pass the whole state and the world must be the same. The player flies, builds, gives orders, drives, fires and uses bombs. With `-e` the player builds all the time.

## The program

`test/next/play.sh STEPS` starts the NEX from NextZXOS in the emulator, without sound, and plays the steps of a file. `test/next/drive.lua` has the list of steps. Pictures and the log are in `build/runs/`.

| Steps | What they check |
|---|---|
| `build.txt` | the construction of a robot, the menu when the ship lands on it |
| `menu.txt` | orders with a distance, a search, driving, a shot, the way out |
| `battle.txt`, `fight.txt` | 20 and 14 robots in a fight, with the time of each part of a frame |
| `profile.txt` | the functions that the time goes to |
| `blast.txt` | a bomb at a factory |
| `fly.txt` | a flight along the world with a picture in every frame |
| `keys.txt` | the choice of keys, and a lost game |
| `sixty.txt` | the speed of the game at 60 Hz |
| `shots.txt` | the scenes of `docs/screenshots/` |
| `save.txt` | a saved game that comes back byte for byte |
| `end.txt` | the end of a game, and the title after it |
| `sound.txt` | writes what the AY and the DAC get, for `test/sound.py` |

`test/sound.py` compares each note with the lists on the tape, and a tone with its length and pitch.

## The files

- `tools/map/check.py` decodes every item of the map from the tape.
- `tools/masks.py check` compares the pictures with their masks.
- `tools/clean.py FILE ...` looks for parts of the tape in the NEX and in other files.
