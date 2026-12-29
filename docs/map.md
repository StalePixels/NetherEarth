# The original

Nether Earth is one block of 48361 bytes on a tape. This page says where each thing is in it, how to decode it, and how the game behaves. `tools/map/map.json` has every byte of the file, and `tools/map/check.py` decodes it to `build/map/items/`.

Addresses are those of the original's memory. From 0x4000 to 0xFCE8, the offset in the file is 376 + (address - 0x4000). Numbers of pictures are places in the table at 0xD6E8.

## The file

| Block | What it is |
|---|---|
| `NethrEarth`, BASIC | loads the next block, changes 3 bytes of it to a jump into the ROM's loader, and starts it |
| `N1`, code at 0xFCDA | a loader of 180 bytes. It loads the game to 0x4000 and goes on at 0xA600 |
| no header | the game |

Nothing is packed or changed. The tape has no loading screen: the data lies over the screen while it loads.

| Addresses | What is there |
|---|---|
| 0x4000 to 0x667F | left over from the making of the tape: an old copy of the code, moved, and rests. Unused |
| 0x6680 | the font, 96 characters of 8 bytes, from code 0. Letters are capitals only |
| 0x6980 | the pictures |
| 0xA600 | code, with texts between it |
| 0xA848 | the short texts of the orders, 27 bytes each |
| 0xBDA9 | the lists of the world |
| 0xC665 | the music |
| 0xD6A8 | tables |

## Pictures

The table at 0xD6E8 has two addresses for each of 51 pictures: the picture, and the same moved by 4 pixels. At the address are the height, the width in bytes, and then rows from the bottom up, with an AND byte before each pixel byte. A picture that has one address twice is only at even places.

| Numbers | What they show |
|---|---|
| 0, 1 | the ship, its shadow |
| 2 to 5 | rough ground |
| 6, 7 | stones. A wreck and a blast leave them |
| 8 to 11 | mountains |
| 12 to 14 | pits. Only anti-grav goes over them |
| 15, 17 | low blocks |
| 16, 18 | high blocks. 16 has the gate of a factory or a warbase |
| 19, 20 | the ship again. Nothing uses them |
| 21 | the fence at both ends of the world |
| 22, 23 | tracks, for left and right, and for up and down |
| 24, 25 | bipod, the same |
| 26 | anti-grav |
| 27 to 30 | cannon: right, left, down, up |
| 31, 32 | missiles, for left and right, and for up and down |
| 33 to 36 | phasers: right, left, down, up |
| 37 | nuclear |
| 38 to 41 | electronics: right, left, down, up |
| 42, 43 | flags: human, Insignian |
| 44 | the pad of a warbase |
| 45 to 50 | shots: phaser, missile, cannon, each for left and right and for up and down |

The table at 0xD6C8 gives the picture for a part and a direction: part * 4 + the number of the direction, plus 22.

### Where they go

The view is 160 x 160 pixels. Cell (x, y) of the world has its picture's bottom left corner at

    8 * (x - view) + 4 * y - 96    across
    8 * y - 4 * (x - view) + 100 - height    down

The ground is drawn from far to near: by x - y from large to small, and then by y from small to large. A thing comes after the ground of its cell. The ship's shadow comes before everything. A thing that is wider than its cell waits until the ground beside it is drawn. The original does that by moving its mark in the world, so a robot at the edge of the view can have its mark in a wrong cell for a pass.

Colours are few: black on yellow, a blue strip at the south edge, black outside. The panel is cyan, green, yellow and white. The two sides have the same robots, in the same colours.

## The world

512 x 16 cells at 0xDD00, 512 bytes a row, one byte each:

| Bits | |
|---|---|
| 0 to 4 | the piece of ground, a number of a picture. 0 is open ground |
| 5 | the piece starts in another cell. A piece takes 2 x 2 cells, and its own cell is the bottom left one |
| 6 | a robot, a shot or a thing is here |
| 7 | the ship is here |

- 0xBDA9 and 0xBE79: lists of pieces, `piece, x, y`, up to a 0. The second one starts at x = 256. With bit 7, the piece is the number of a shape.
- 0xBF46 and 0xBF6E: lists of buildings, `kind, x, y`, up to a byte with bit 7. Kind 0 is a warbase, 1 to 6 a factory: electronics, nuclear, phasers, missiles, cannon, chassis.
- 0xBF9C: 11 addresses of shapes: warbase, factory, mountains. A shape is a row of `piece, step in x, step in y`, up to a step of 0, 0. A piece 0 only moves.

The place of a building is the ground in front of its gate. A warbase has its pad 4 rows up, a human flag 4 columns to the left of that and an Insignian one 4 to the right. A factory has its sign 2 rows up, and its flags 2 columns to the sides of that. An enemy's warbase has no pad.

The heights of pieces are at 0xD7BC, those of things with the roof under them at 0xB0C1, those of parts at 0xD7B4.

## State

| Address | |
|---|---|
| 0xD7D3 | 5 shots of 9 bytes: cell, x, y, direction, range, kind, height |
| 0xDA00 | 48 robots of 16 bytes, 24 of the player and then 24 of the enemy: cell, x, y, direction, steps, parts, face, height, mode, order, strength, ground, target, wait |
| 0xFD00 | the seed, 4 bytes |
| 0xFD0A, 0xFD0D, 0xFD0E, 0xFD10 | the view's x; the ship's y, x and height |
| 0xFD22, 0xFD4A | goods of the player and of the enemy: general, electronics, nuclear, phasers, missiles, cannon, chassis |
| 0xFD35 to 0xFD37 | minute, hour, day |
| 0xFD3A, 0xFD42 | buildings of each kind: player, enemy. Then the number of robots |
| 0xFD70 | 4 warbases and 24 factories of 5 bytes: x, y, kind with its owner (0x40 human, 0x20 enemy, 0x80 in ruins), passes that something is in it |
| 0xFF01 | 56 things of 3 bytes: cell, kind |

A direction is a bit: 1 right, 2 left, 4 down, 8 up. Parts are bits too, from bipod in bit 0 to electronics in bit 7.

## Time

A pass does all of this, then waits until 10 interrupts have gone by since the last one. The work takes about 8 of them, so there are 5 passes in a second, always.

1. the ship, unless a menu is open
2. the enemy's builder
3. the robots, from the first to the last
4. the shots
5. the picture
6. the clock, new goods, the end, buildings that change hands
7. menus, when the ship is on a robot or a pad

A pass is 5 minutes of the game. A day has 288 of them.

## Random numbers

32 bits, `s0` to `s3`, start as 0x39 0x30 0x39 0x30. The bit that goes in is bit 6 of (`s0` AND 0x48) + 0x38. It goes into bit 0 of `s3`, and each byte's bit 7 goes on into the byte before. The byte that the last pick named, AND 3, is the new pick, and the result is byte `pick`. A new game sets the seed and not the pick. The clock takes one number in each pass, so the seed goes on.

## Rules

### The ship

One cell in a pass, x from 14 to 501, y from 1 to 15. Fire takes it up by 2, to 48. Without fire it goes down by 1. It stops at the height of the ground under 2 x 2 cells and of all things in the 3 x 3 cells around it, and cannot go sideways into something higher than itself. After a menu it goes up for 5 passes by itself, less one for each pass with up or down.

The view follows it: when it is 13 columns from the left edge or 22 of them, the view goes one column. The radar shows 128 columns and moves by 64.

### Robots

A robot has one chassis, 1 to 3 of cannon, missiles, phasers and nuclear, and perhaps electronics. Prices: bipod 3, tracks 5, anti-grav 10, cannon 2, missiles 4, phasers 4, nuclear 20, electronics 3. A part takes the goods of its own kind first and general goods for the rest.

A step takes these passes (0xB61D):

| | bipod | tracks | anti-grav |
|---|---|---|---|
| open ground | 6 | 4 | 3 |
| rough ground and stones | 8 | 6 | 3 |
| mountains | 9 | 7 | 4 |

A bipod goes over pieces up to 7, tracks up to 11 and so over mountains, anti-grav up to 14 and so over pits. In front it needs 2 cells of such ground, and no thing in the cells around those. The ship is in its way when it is lower than the robot's top.

At each step, in this order:

1. **It looks for enemies**, in 4 directions, 8 cells far. Straight on it looks 10 cells far, or 12 with electronics, and in the rows beside too. The first thing in a line hides what is behind it.
2. **An enemy is not in front:** it turns to one of those that it sees, and does no more for 2 steps.
3. **An enemy is in front:** it goes on if it can. If one of its side's two shots is free, it takes a random number, and may fire: a phaser before a missile, a missile before the cannon. When it fires, it stands.
4. **No enemy:** it goes on for 3 to 6 steps in its direction. After that, or when its way is not free, it decides.

A turn is a quarter, and takes a step. To turn round takes two.

### Orders

| | |
|---|---|
| 0 stop and defend | it stands |
| 1 advance, 2 retreat | to the right or left, for 0 to 50 miles. A mile is 2 columns. With none left it stops |
| 3 destroy robots | the nearest enemy robot by columns. It keeps it while it is nearer than 50 columns |
| 4 destroy factories, 5 destroy warbases | needs a nuclear bomb. At the building it blows itself up |
| 6 capture neutral factories, 7 enemy factories, 8 enemy warbases | the nearest one that no robot of its side with this order goes to |

To a building it goes round by 3 rows below it. It takes the direction with chance: often straight on, sometimes a free way to the side. Within 8 columns it goes the exact number of steps. At the building it turns down and waits.

When a thing has been in the place of a building for 144 passes, and it is a robot, the building is its side's.

### Shots

A shot starts one step of 2 cells in front of the robot, at height 10, and goes 2 cells in a pass. Range: 5 passes, missiles 7, and 1 more with electronics. It ends at ground of its height. It hits the first thing in the 3 x 3 cells around it. A robot loses

    (60 - its height - its ground) / 4 * (kind + 1)        cannon 1, missile 2, phaser 3

of its 100. At 0 it burns for 4 passes, there on every second one, and leaves stones on open ground. Shots hit robots of both sides.

### Nuclear bombs

One building goes, the first in the table that is near: a warbase within 6 columns and 6 rows of the row 5 below, less than 10 together; a factory within 4 and 4 of the row 1 below, less than 7 together. All its blocks become stones. Then every robot in 9 x 9 cells without the corners is gone, and high blocks and fences in them become stones.

### Goods

Each side starts with 20 general goods. At midnight each warbase gives 5 general goods, and each factory 2 of its own kind. A side has 99 of a kind at most.

### The enemy

In each pass one of its 24 places comes up, or none, by chance.

- **A robot is there:** if it has an order, it thinks again once in 32 times. With a nuclear bomb it takes order 4 or 5, else 6, 7 or 8. With nothing to go to it takes 3.
- **The place is free:** a random warbase with nothing at its gate makes a robot from random parts, with one chassis, not all weapons, and more parts when it has 8 or 16 robots. It pays like the player, but uses no more than half of its general goods, or 11.

### The end

The game is won when the enemy has no warbase, and lost when the player has none.

### Menus

They open when the ship stands on one of the player's robots, or on a free pad. The world goes on during a robot's menu, and that robot waits. It does not during the construction of a robot.

- Direct control: the player drives the robot, and the ship goes with it. Fire ends it.
- Orders: the list above, with a distance for 1 and 2.
- Combat: a bomb, or a shot with one of its weapons, one at a time. A shot of the player has a place of its own among the five.

### Faults

- A robot that gets a new building goes once by bytes after the table: to the first factory for a warbase, and to nowhere for a factory.
- Only the low byte of a distance counts near a target.
- The first row of the world is safe from a bomb.
- With 24 robots, a landing on the pad gives the enemy's first robot full strength and no order.

## Controls

0xD3CC has 8 rows of port, bit and character: pause, abort, save, fire, up, down, left, right. The defaults are 1, I, 5, symbol shift, Q, A, O, P. A Kempston joystick or keys 6 to 0 work beside them. Pause waits for another key. Abort goes back to the title.

## Texts

A text ends with a 0. Codes in it: 1 row column; 2 colour; 3 next line; 4 size, height in the high half and width in the low one. The size 0x00 is the plain one.

A saved game on tape has the shots, the things and all from 0xD92B on, with a sum.

## Sound

Everything is on the beeper.

- **Key and menu tones** (0xCCAC): 256 half waves of 13 * n + 47 T-states. n is 20 for a move, 100 or 120 for a choice, 200 to start a robot, 250 for no.
- **A robot starts:** n from 80 down to 20 in steps of 5.
- **Shots** (0xD5C4), in the interrupt: bit 4 of bytes of the ROM, one each 13 * (n + 2) T-states for about 6500 T-states in every frame. n counts from 1 to 127, one a frame.
- **Misses, hits, wrecks:** 30 random bits in each frame, for 4, 6 or 56 frames.
- **A blast** (0xBAEE): 61 rounds of 144 bytes of the ROM, each held longer than in the round before, while the colours of the view change.

### Music

The title has two channels and a drum, from the interrupt (0xC4A7). A channel is a list:

| Code | |
|---|---|
| 1 address | goes on there |
| 2 address | plays the list there, up to a 6 |
| 3 address | the drum goes on there |
| 4, 5 | the channel is on, or off |
| 9 and up, frames | a tone of 122 * code T-states, for so many frames |

Channel 1 starts at 0xC678, channel 2 at 0xC702, the drum at 0xC665. The drum's list has `frames, 0` for a tick of noise, `frames, 2, n` for a falling tone, `frames, other` for more noise, and `1 address`.
