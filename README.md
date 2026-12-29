# Nether Earth Enhancer

A mod for the ZX Spectrum Next of the Spectrum game Nether Earth, by Argus Press Software, with 256-colour pictures, hardware sprites and a world that scrolls smoothly. The rules, the numbers and the enemy are those of the original. The start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE).

Two sides fight over a strip of land with 24 factories and 4 warbases. You fly a small ship, build robots from parts, and give them orders. The Insignians do the same, from three warbases to your one. Take or destroy all of theirs before they do that to yours.

<img src="docs/screenshots/fight.png" width="320" height="256" alt="Robots of both sides fight around a factory"> <img src="docs/screenshots/title.png" width="320" height="256" alt="The title, over the world"> <img src="docs/screenshots/warbase.png" width="320" height="256" alt="The ship beside its warbase, with four robots">

## Get the game

The game is on SPUN, the Next's package manager: [Nether Earth Enhancer](https://spun.nextbestnetwork.com/catalogue/1au2bk). On a Next with SPUN:

```
.spun get 1au2bk
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/1au2bk/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/nether_earth](https://www.stalepixels.com/dev/spooge/nether_earth/).

## Start it

Open `NetherEarth.nex` in the NextZXOS Browser. The first run downloads the original tape image through the Next's WiFi and saves it beside the NEX. Later runs need no network. You can also put the file there yourself:

| File | Bytes | CRC32 |
|---|---|---|
| `NETHEREA.TAP` | 48738 | `22425B73` |

The program checks it at each start, and never writes over a file that is on the card.

## Controls

| | Keys |
|---|---|
| Up, down, left, right | Q, A, O, P |
| Fire: the ship goes up, and a choice in a menu | SYMBOL SHIFT |
| Pause, until another key | 1 |
| Save the game | 5 |
| Leave the game | I |

Key 4 in the title changes them. A Kempston or a Sinclair joystick works too: choose it with 2 or 3.

## Play

**The ship** rises while you hold fire and sinks without it. It cannot fly into something that is higher.

**Build a robot.** Land on the H of your warbase. Up and down choose a part, and fire puts it in or takes it out. A robot needs something to move on and at least one weapon, and can have three of the four weapons. Then go left to START. When a part's own goods are not enough, general goods pay the rest.

| Part | Price | |
|---|---|---|
| Bipod | 3 | slow, and only over open and rough ground |
| Tracks | 5 | faster, and over mountains |
| Anti-grav | 10 | the fastest, and over pits too |
| Cannon | 2 | the weakest shot |
| Missiles | 4 | go farther |
| Phasers | 4 | the strongest shot |
| Nuclear | 20 | destroys a building, all near it, and the robot |
| Electronics | 3 | the robot sees and shoots farther |

**Give orders.** Land on a robot of yours. You can drive it yourself, give it an order that it follows alone, or fire its weapons.

**Take a building.** A robot that stands in front of the gate long enough takes it for its side. Every day at midnight a warbase gives 5 general goods, and a factory 2 of its own kind. A flag shows who has it.

**The radar** has your robots in light blue, theirs in red, and your ship in white.

A saved game is `NetherEarth.sav`, beside the NEX. Key 5 in the title loads it. There is one, and each save replaces it.

## Build

You need Docker, git, GNU make and Python 3.9 or later.

```
git submodule update --init
make            build/debug/NetherEarth.nex
make release    build/release/NetherEarth.nex
```

The build does not need the original. [docs/map.md](docs/map.md) describes it, [AGENTS.md](AGENTS.md) says how the program works, and [gfx/README.md](gfx/README.md) has the pictures and their masks. The tools read the original in `original/`.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE). The original game belongs to its owners, and nothing of it is here.
