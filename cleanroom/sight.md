# What the camera can see

Ten routines of a Dreamcast kart game (US version 1.001) decide what each camera can see. They are to be built anew. This text says what has to be true of their results.

`0x` marks hexadecimal numbers. Offsets count bytes from the start of a record. Main memory begins at 0x8C000000 and is little-endian. An address is a 32-bit word, and [x] is the word stored at x. Signed numbers are two's complement. "Unsure" marks what is not known for certain; section 9 lists all such points.

| Word | What it means here |
| --- | --- |
| view | One camera's part of the screen. There are 1 to 4, numbered from 0. |
| eye | The position of a camera |
| sight pyramid | The part of space that a view shows. Its tip is the eye. Four slanted planes through the eye run along the left, right, top and bottom edge of the picture. |
| the five directions | Vectors of length 1 that belong to a camera: *ahead*, where it looks, and *left*, *right*, *top* and *bottom*, each at right angles to the plane of that edge and pointing into the pyramid |
| view range | How far away a thing may be and still be shown |
| zoom, H | How much the picture is enlarged. A larger H means a narrower pyramid. |
| ground block | Up to 255 ground triangles that are shown or left out as one |
| placed object | An entry in the level's data that says which object belongs where. The object itself does not exist before a camera has seen its place from near enough. |
| compartment | An end point of the object tree: the placed objects and the lights of one part of the level |
| scenery block | A piece of the distant scenery. Its coordinates are a sixteenth of world coordinates. |

## 1. Purpose

One to four players race at the same time, each with a camera and a view. A level is much too large to be drawn whole, so the game sorts out beforehand what each camera can see: which ground blocks, placed objects, lights and scenery blocks. Each of them has a sphere around it. A thing is left out if its sphere lies wholly outside one of the four slanted planes, wholly behind the eye or wholly beyond the view range. If any of it might be inside, it is kept: a thing too many costs a little time, a thing too few makes a hole in the picture.

Ground and placed objects are kept in two trees. Each node of a tree has a sphere around everything below it, so one test can settle a whole part of the level.

### When they are called

| Moment | Routine | Called from |
| --- | --- | --- |
| A level starts, for each view | 0x8C06D3E0 with zoom 320, then 0x8C06D2A0 | 0x8C06D480, 0x8C0859A0 |
| A player's camera is set up | 0x8C06D3E0 with the smallest driving zoom | 0x8C0A5D40 |
| Each frame, before things move | 0x8C0703E0 for the moving parts of the ground, only with the camera of view 0 | 0x8C09FC00 |
| Each frame, after things have moved, for each view | 0x8C06D660 | 0x8C085A20 |
| Drawing starts | 0x8C0852E0 for view 0, for the displays on the screen | 0x8C084040 |
| Drawing, for each view, in this order | 0x8C0852E0 | 0x8C084040 |
| | 0x8C06D2A0 | 0x8C084040 |
| | 0x8C0703E0 for lights | 0x8C08E0C0 |
| | 0x8C06FCC0, unless the word at game record +0x180C0 is not 0 | 0x8C083940 |
| | 0x8C070900. The objects are drawn right after it, by 0x8C0956E0. | 0x8C083C00 |
| | 0x8C070040. The ground is drawn right after it, by 0x8C0643E0. | 0x8C083AE0 |

The two calls marked "Each frame" are left out while the game is paused or a change of level is under way, and 0x8C070900 for view 0 while it is paused.

0x8C06FCC0 and 0x8C070040 are called through two words of the game record (+0x17E9C and +0x17EA0), which are set to these two addresses in every frame.

From this order it follows that 0x8C06D660 finds the camera-space directions that 0x8C06D2A0 left while the frame before was drawn. So the sight pyramid follows a change of zoom one frame late. With a 4:3 picture this has to stay as it is.

## 2. Units and number formats

- **World positions** are signed 16-bit whole numbers. x and y lie flat, z points up.
- **Camera space:** x points right, y down, z into the picture.
- **Directions and matrices** are signed 16-bit numbers in which 4096 stands for 1.0.
- **A direction times a position**, written D(n, p) from here on, is (n.x·p.x + n.y·p.y + n.z·p.z) / 4096 rounded down, toward minus infinity. The three products are added as whole numbers before the division. In other words, the sum is shifted right by 12 places with its sign kept, so a sum of −1 gives −1. The result is signed 32-bit. Nothing saturates, and with 16-bit positions and directions of length 1 nothing overflows.
- **The offset** of a direction n is D(n, eye). **The distance** of a point p from the plane that belongs to n is D(n, p) − offset. Each of the two is rounded by itself. D(n, p − eye) is not the same: it is sometimes 1 less, and that changes results.
- **Radii** are unsigned 16-bit for ground nodes, object nodes and spheres (0xFFFF is 65,535), but signed 16-bit for scenery blocks.
- **Scenery** has centres and radii in units of 16 world units. The eye is brought to that scale by dividing each coordinate by 16 and rounding down: −5 gives −1, −16 gives −1, −17 gives −2.
- **View range, offsets and zoom** are signed 32-bit.
- **Screen positions** are pixels of a picture 640 wide and 480 high, as floats.
- **Time** is in virtual cycles (section 6).

## 3. Records

Fields that none of the ten uses are left out, except where a tester may want them. "Others" are routines outside the ten.

### 3.1 Words at fixed addresses

| Address | Type | Meaning | Written by |
| --- | --- | --- | --- |
| 0x8C12380C | address | The game record | others |
| 0x8C13D094 | int32 | Number of views, 1 to 4 | others |
| 0x8C13D09C | int32 | Number of the view that is being drawn | 0x8C0852E0 |
| 0x8C1A9578, 0x8C0100A0 | int32, float | Zoom for drawing | 0x8C06D3E0, others |
| 0x8C1A89C8, 0x8C0100C4 | int32, float | Half of it | 0x8C06D3E0, others |
| 0x8C1A9574, 0x8C0100A4 | int32, float | Centre of the view on the screen, x | 0x8C0852E0, others |
| 0x8C1A8CF0, 0x8C0100A8 | int32, float | Centre of the view on the screen, y | 0x8C0852E0, others |
| 0x8C0100AC, 0x8C0100B0 | float | Left and right limit for triangles | 0x8C0852E0 |
| 0x8C0100B4, 0x8C0100B8 | float | Top and bottom limit for triangles | 0x8C0852E0 |
| 0x8C1CE0F0 | address | The light record, for 0x8C070580 | 0x8C070900 |
| 0x8C1CE0F4 | address | The camera, for 0x8C070580 | 0x8C070900 |
| 0x8C1CED28 | address | The block list. For testers: 0x8C070040 is given this address in r6. | others |

### 3.2 Game record

| Offset | Type | Meaning |
| --- | --- | --- |
| +0x28 | int32 | Depth slots per view. 128 more are set aside for each view. |
| +0x38 | address | Depth table of the view that is being drawn. Written by 0x8C0852E0. |
| +0x3C | address | Start of the depth tables of all views |
| +0x60 | address | The level record |
| +0x64 | address | The current camera (0x8C08E700 reads it, see 4.2) |
| +0x17DC0 | int32 | Which of two sets of depth tables is being filled, 0 or 1 |
| +0x180AC | int32 | For the report in 7.2: how many objects 0x8C0956E0 has drawn in this view |

### 3.3 Camera record

276 bytes. Those of views 0 to 3 are at 0x8C1CDE84, 0x8C1CDFB8, 0x8C1CDB9C and 0x8C1CDCD0.

| Offset | Type | Meaning |
| --- | --- | --- |
| +0x00 | 3 × int16 | Eye x, y, z |
| +0x64 | int32 | Always 0. Written by 0x8C06D660. |
| +0x68 | address | Matrix for drawing. 0x8C06FCC0 only hands it on. |
| +0x70 | address | Matrix from camera space to world space: nine int16 in three rows of three, row by row, 6 bytes a row. The first row gives world x, the second y, the third z. |
| +0x74 | int32 | View range |
| +0x78 | int32 | Zoom H. Written by 0x8C06D3E0 and others. |
| +0x7C | int32 | View number of this camera |

Each of the five directions stands in the record twice, as three int16 (x, y, z), and has an int32 offset:

| Direction | In camera space, written by 0x8C06D2A0 | In the world, written by 0x8C06D660 | Offset, written by 0x8C06D660 |
| --- | --- | --- | --- |
| ahead | +0x80 | +0x10 | +0x50 |
| left | +0x88 | +0x16 | +0x54 |
| right | +0x90 | +0x1C | +0x58 |
| top | +0x98 | +0x30 | +0x5C |
| bottom | +0xA0 | +0x36 | +0x60 |

Nobody writes the bytes +0x22 to +0x2F and +0x3C to +0x4F after the record has been cleared, and the two bytes after each camera-space direction are not used. Leave all of them alone.

### 3.4 Level record and ground record

| Record | Offset | Type | Meaning |
| --- | --- | --- | --- |
| level | +0x00 | address | The ground record |
| level | +0x20 | int32 | Number of scenery blocks |
| level | +0x24 | address | The first scenery block. The others follow, 24 bytes each. |
| level | +0x4E | uint16 | Depth at which fog begins, in world units |
| ground | +0x00 | address | Root of the ground tree |
| ground | +0x4C | address | Root of the object tree, 0 if there is none |

### 3.5 Ground node

| Offset | Type | Meaning |
| --- | --- | --- |
| +0x00 | 3 × int16 | Lowest x, y, z of the box around it |
| +0x06 | 3 × int16 | Highest x, y, z |
| +0x0C | uint8 | Bit 0x02: this is a ground block. Bits 0x04, 0x08, 0x10, 0x20: switched off in view 0, 1, 2, 3, with everything below it. |
| +0x0D | uint8 | For testers: number of triangles of a block |
| +0x0E | uint16 | Radius of the sphere |
| +0x10 | address | First child (in a block: its triangles) |
| +0x14 | address | Second child |

The centre of the sphere is (lowest + highest) / 2 for each coordinate, rounded down: −3 and 0 give −2.

### 3.6 Object node

| Offset | Type | Meaning |
| --- | --- | --- |
| +0x00 | 3 × int16 | Centre of the sphere |
| +0x06 | uint16 | Radius |
| +0x0E | int16 | Bit 0x0001 set: a node with two children. Clear: a compartment. |

| Offset | Node with children | Compartment |
| --- | --- | --- |
| +0x08 | | address of an array of addresses of placed objects |
| +0x0C | | int16, how many |
| +0x10 | | address of an array of addresses of lights |
| +0x14 | address of the first child | int16, how many lights |
| +0x18 | address of the second child | |

Object nodes cannot be switched off. Only the placed objects in them can.

### 3.7 Placed object

| Offset | Type | Meaning |
| --- | --- | --- |
| +0x00 | address | Definition of the object, 0 if there is none |
| +0x10 | 3 × int16 | Position |
| +0x18 | uint32 | Bit 0x08: the object exists already. Bit 0x10: done with, never to be created again. Bits 0x8000, 0x10000, 0x20000, 0x40000: switched off in view 0, 1, 2, 3. |

Its radius is found through the definition: the word at definition +0x10 is the address of a list of addresses, the first of these leads to a model, and the 16 bits at model +0x26 are the radius, taken as unsigned.

The int16 at definition +0x1A is the distance from which the object is created. The ten do not look at it.

### 3.8 Light and light record

| Record | Offset | Type | Meaning |
| --- | --- | --- | --- |
| light | +0x00, +0x04 | address | Neighbours in a list: the one before, the one after |
| light | +0x0B | uint8 | Bit 0x10: is in one of the two lists of lights in use. Bits 0x40 and 0x80: which list it belongs to. |
| light | +0x0C | sphere | Its reach (see 3.10) |
| light record | +0x294 | list head | Lights in use that have bit 0x40 |
| light record | +0x3D0 | list head | Lights in use that have bit 0x80 |

A list head has the address of the first light at +0x04.

### 3.9 Scenery block

24 bytes.

| Offset | Type | Meaning |
| --- | --- | --- |
| +0x00 | int16 | Bits 0x01, 0x02, 0x04: kind. Bits 0x08, 0x10, 0x20, 0x40: switched off in view 0, 1, 2, 3. |
| +0x02 | int16 | For testers: number of triangles |
| +0x0C | 3 × int16 | Centre, in units of 16 |
| +0x12 | int16 | Radius, in units of 16, signed |

### 3.10 Sphere

Three int16 for the centre at +0x00, a uint16 for the radius at +0x06. 8 bytes.

### 3.11 Block list

An int32 with the number of entries at +0x00, then from +0x04 on the addresses of the ground blocks. There is room for 1,024 and no more: what comes after belongs to somebody else.

### 3.12 View table

At 0x8C1CEEA0 + 208 × view number:

| Offset | Type | Meaning |
| --- | --- | --- |
| +0xC0, +0xC2 | int16 | Left edge x and top edge y |
| +0xC4, +0xC6 | int16 | Width and height |
| +0xC8, +0xCA | int16 | Half the width and half the height |

| Views | Left, top, width, height |
| --- | --- |
| 1 | 0, 0, 640, 480 |
| 2 | 0, 0, 640, 240 and 0, 240, 640, 240 |
| 3 or 4 | 0, 0, 320, 240 and 320, 0, 320, 240 and 0, 240, 320, 240 and 320, 240, 320, 240 |

## 4. The routines

Arguments are in r4 to r7. Only 0x8C0703E0 returns something, in r0. A routine calls nothing unless it says so under "Calls".

A bit that depends on the view always goes by the view number in the camera record (+0x7C), not by the one at 0x8C13D09C.

### The test that all of them share

A sphere has five distances, one for each direction of the camera, measured from its centre (see 2). With radius r it is **in sight** if all six of these hold:

- distance ahead > −r
- distance ahead < view range + r
- distance left > −r
- distance right > −r
- distance top > −r
- distance bottom > −r

All six are strict. A sphere that only touches a plane from outside, with a distance of exactly −r, is out, and so is one whose distance ahead is exactly view range + r. A sphere of radius 0 that lies exactly on a plane is out.

"Refused by left" and the like mean that this condition fails. Several can fail at once.

### 4.1 0x8C06D2A0: the five directions in camera space

**Given:** r4 = camera record.

**Leaves:** the five camera-space directions of the record. Only 0x8C06D660 reads them.

**Rule:** H is the low 16 bits of the zoom at +0x78, taken as signed. K and S depend on the number of views:

| Views | K | S |
| --- | --- | --- |
| 1, 3 or 4 | 15 | 2400 |
| 2 | 10 | 1600 |

| Direction | Value |
| --- | --- |
| ahead | (0, 0, 4096) |
| left | unit(K·H, 0, S) |
| right | unit(−K·H, 0, S) |
| top | unit(0, 20·H, S) |
| bottom | unit(0, −20·H, S) |

unit(v) is v brought to length 4096: with L the whole number nearest to √(x² + y² + z²), each component becomes component × 4096 / L with the fraction dropped, toward zero. This gives the game's own numbers, bit for bit, for every H from −810 to 810 (two views: −815 to 815). Values outside do not occur, and the result there is free. H = 0 gives (0, 0, 4096) for all five.

**What it means:** a point at (X, Y, Z) in camera space is drawn 2·H·X/Z pixels right of the view's centre and 2·H·Y/Z below it.

| Views | The pyramid reaches from the centre | The view needs |
| --- | --- | --- |
| 1 | 320 pixels to each side, 240 up and down | the same |
| 2 | 320 to each side, 160 up and down | 320 and 120 |
| 3 or 4 | 320 to each side, 240 up and down | 160 and 120 |

The game uses a zoom of 190 to 200 with one view and of 140 to 150 with more. The faster a kart goes, the smaller the zoom. At the start of a level and with a camera that a script moves it is 320.

### 4.2 0x8C06D3E0: change the zoom

More than visibility: all drawing depends on the four words that it sets.

**Given:** r4 = camera record, r5 = the new zoom, int32.

**Leaves:**

- the zoom in camera +0x78, in 0x8C1A9578 and, as a float, in 0x8C0100A0
- half of it, with the fraction dropped toward zero (−3 gives −1), in 0x8C1A89C8 and, as a float, in 0x8C0100C4
- everything that the two routines below leave

**Calls,** in this order and after the words above have been written:

1. 0x8C06D2A0 with r4 = the camera.
2. 0x8C08E700 with r4 = the level record. It works out a table for the fog again, unless the level's fog depths are still the same. For that it reads the zoom in the camera record that game record +0x64 points to, so the new zoom has to be stored first.

### 4.3 0x8C06D660: the five directions in the world

**Given:** r4 = camera record. Eye, matrix and camera-space directions are read from it.

**Leaves:** the five world directions, the five offsets, and 0 at +0x64. 0x8C06FCC0 and 0x8C070040 read the directions, 0x8C0703E0 and 0x8C0706A0 the directions and the offsets. So does 0x8C0956E0, outside the ten, which tests each object once more with the same conditions (and a signed radius) before it is drawn. 0x8C065F80 and 0x8C0AC680 use the ahead direction and its offset.

**Rule:** M is the matrix at [+0x70]. Coordinate i of a world direction is D(row i of M, camera-space direction), of which the low 16 bits are kept. Take it as it comes out, without bringing it to length 4096 again. Each offset is D(world direction, eye), with the world direction as it was just stored.

The camera-space directions must be taken as they are in the record. They belong to the zoom of the frame before (see 1). Section 7.1 has the one exception.

### 4.4 0x8C0852E0: switch to a view

More than visibility: it sets where everything in this view is drawn.

**Given:** r4 = view number.

**Leaves:**

- The view number in 0x8C13D09C. 0x8C0956E0 goes by it: only in view 0 does it take the mark "seen" (bit 0x200 in the word at object +0x10) from an object that is out of sight.
- The depth table of the view in game record +0x38. With n = [game record +0x28] + 128, it is [game record +0x3C] + 8 · n · (set · number of views + view number) + 1024, where set is the 0 or 1 at game record +0x17DC0.
- The centre of the view: x = left edge + half the width, y = top edge + half the height, as int32 and as float. It has to be written on every call, even if the view is the same as before, because 0x8C07A6E0 puts something else there at the end of a frame.
- The four limits for triangles, as floats: left = left edge, right = left edge + width − 1, top = top edge, bottom = top edge + height − 1. They are read by 0x8C0101FC and 0x8C010320 (see 4.11).

### 4.5 0x8C06FCC0: show the distant scenery

**Given:** r4 = level record, r5 = camera record, r6 = pool of drawing records, r7 = depth table.

**Rule:** a scenery block is drawn if all of this holds:

- Its bit 0x08 << view number is clear.
- Its sphere is in sight. Three things differ from the shared test. There is no view range. The radius is signed. And everything is in units of 16: the offsets are not the stored ones but D(world direction, eye / 16 rounded down).
- If it has kind bit 0x02: distance ahead > (fog depth at level +0x4E) / 16 − radius, with the division rounded down. A block with this bit that fails here is not drawn at all, whatever its other bits are.

**Calls:** for each block that is drawn, one of these four:

| Kind bits | Routine |
| --- | --- |
| 0x02 set | 0x8C06F1A0 |
| 0x04 set, 0x02 clear | 0x8C06F5E0 |
| only 0x01 set | 0x8C06F9C0 |
| none set | 0x8C064CC0 |

All four take r4 = [camera +0x68], r5 = the block, r6 = the pool and r7 = the depth table, and put the block's triangles into the pool and the table. They return nothing that is used.

**Order:** as the blocks lie in memory. The order in which records are put into a depth slot decides which of them lies in front, and when the pool runs short, the blocks that come later are the ones to go.

**Edges:** no blocks, or none in sight: nothing happens.

### 4.6 0x8C070040: list the ground blocks in sight

**Given:** r4 = ground record, r5 = camera record, r6 = address of the block list.

**Leaves:** the block list, and two leftovers that other routines read (section 5). 0x8C0643E0 draws the ground from the list, and 0x8C083AE0 keeps the count for its statistics.

**Rule:** a node is *open* if its bit 0x04 << view number is clear and its sphere is in sight. For this test the offsets are worked out from the eye as it is at the time of the call, not taken from the record. A ground block is listed if it and every node above it are open. So a node that is not open takes everything below it with it, even a block whose own sphere would be in sight.

**Order:** of two children of a node, everything below the one at +0x10 comes before everything below the one at +0x14. This order must be kept. It decides which record lies in front within a depth slot, and which triangles go when the space for corners runs out (0x8C062CE0 then gives no more, so it is the later ones). Some triangles also take two of their corners from the triangle drawn before them. Unsure whether that ever reaches from one block into the next.

**Limit:** 1,024 blocks. The first 1,024 in the order above are listed, the count stays at 1,024, and the rest is dropped without any sign. Nothing may be written after the last entry.

**Edges:**

- Nothing in sight: the count is 0. Entries after the count keep whatever was there.
- The root can be a block itself.
- A root or child address of 0: treat it as empty. Unsure whether it ever happens.

### 4.7 0x8C0703E0: is this sphere in sight?

**Given:** r4 = address of a sphere, r5 = camera record.

**Leaves:** r0 = 1 if the sphere is in sight, 0 if not. Nothing else.

**Rule:** the shared test, with the stored directions, the stored offsets and the stored view range.

### 4.8 0x8C070580: look after one compartment

More than visibility: it brings objects into existence and puts lights to use.

**Given:** r4 = the compartment. Camera and light record come from the words 0x8C1CE0F4 and 0x8C1CE0F0.

**Placed objects** have their turn first, in the order of the array. 0x8C0883A0 is called with r4 = the placed object and r5 = the camera if all of this holds:

- It has a definition.
- None of the bits 0x08, 0x10 and 0x8000 << view number is set in its flags.
- The sphere at its position, with the radius of its model, is in sight.

0x8C0883A0 creates the object, or every member of its group, if the eye is nearer to the position than the creation distance. Bit 0x08 then gets set. Creating takes from a pool of fixed size and runs scripts of the level.

**Because of these scripts, order and moment count.** Creating one object can mark a later one of the same list, or change the camera record. So flags, definition, position, radius and camera fields must be read when an object's turn comes, not beforehand.

**Lights** come after all placed objects, in the order of the array. If bit 0x10 of a light is clear and bit 0x40 or 0x80 is set, 0x8C0B4F40 is called with r4 = the list head and r5 = the light. It makes the light the first in that list. After that, bit 0x10 of the light is set, and its other bits stay. The list head is at light record +0x294 if bit 0x40 is set, otherwise at +0x3D0. A light with both bits goes to +0x294. Lights are not tested against the pyramid here.

**Edges:** either array can be empty. The addresses on the way to the radius can be taken as valid.

**Calls:** 0x8C0703E0 for the sphere test, 0x8C0883A0 and 0x8C0B4F40 as described. A sphere that is handed over by address has to lie in the game's memory, for example on the game's stack.

### 4.9 0x8C0706A0: go through the object tree

**Given:** r4 = root node, r5 = camera record.

**Rule:** a compartment is looked after if its sphere and the sphere of every node above it are in sight. The test is the shared one, with stored offsets and view range.

**Order:** everything below the child at +0x14 comes before everything below the child at +0x18. This decides which object gets the last place in a full pool and in what order scripts run, so it must be kept. A compartment is looked after as soon as it is reached. Nodes that come later must be tested only after that, since scripts may have changed something.

**Edges:** the root can be a compartment itself. For child addresses of 0, the same holds as in 4.6. Unsure how deep the trees are; being ready for 250 levels should be more than enough, here and in 4.6.

**Calls:** 0x8C070580 with r4 = the compartment.

### 4.10 0x8C070900: find placed objects and lights

**Given:** r4 = ground record, r5 = camera record, r6 = light record.

**Rule:** if the ground record has no object tree (+0x4C is 0), nothing happens at all, and the two words named next keep their old values. Otherwise the camera goes into 0x8C1CE0F4 and the light record into 0x8C1CE0F0, and then the tree is gone through.

**Calls:** 0x8C0706A0 with r4 = the root and r5 = the camera.

### 4.11 Not one of the ten: 0x8C0101FC, the limits for single triangles

This routine stays as it is, but the four limits from 4.4 are meant for it. For each corner of each ground triangle it writes a word with these bits at +0x18 of its output:

| Bit | Set if |
| --- | --- |
| 0x01 | screen x < left limit (0x8C0100AC) |
| 0x02 | screen x > right limit (0x8C0100B0) |
| 0x04 | screen y < top limit (0x8C0100B4) |
| 0x08 | screen y > bottom limit (0x8C0100B8) |
| 0x10 | depth < nearest depth (0x8C0100BC, 1.0) |
| 0x20 | depth > farthest depth (0x8C0100C0, the view range) |

A corner exactly on a limit gets no bit. 0x8C0643E0 throws a triangle away if all three corners share a bit. It sets the two depth limits itself. 0x8C010320 does the same for the corners of objects, with the same limits and bits.

A corner behind the eye comes out mirrored, so its left and right bits and its top and bottom bits are swapped. A triangle that passes under the camera can therefore be thrown away wrongly, at 4:3 too. The ten cannot cure that.

## 5. What has to match, and what may differ

**Has to match exactly:** every field and word that sections 3 and 4 mark as written by one of the ten; the block list with its order and count; which placed objects go to 0x8C0883A0, which lights to 0x8C0B4F40 and which scenery blocks to which drawing routine, each in the right order; r0 of 0x8C0703E0 (0 or 1); the two leftovers and the stack positions below; and the time (section 6).

**May differ:** how the arithmetic is done, in what order conditions are looked at, and when the fields of a tree node are read, as long as every result is the same.

Apart from its stack, a new version writes nothing into the game's memory that this text does not name.

### Leftovers that other routines read

| Where, after 0x8C070040 | What must be there | Who reads it, and when it matters |
| --- | --- | --- |
| 0x8C1A8170 to 0x8C1A818B, 28 bytes | A copy of bytes +0x1C to +0x37 of the camera record that was given | 0x8C0711E0 and 0x8C0634A0 (all 28 bytes) and 0x8C075CE0 (the first 16), when they draw a model. It matters only for a triangle with bit 0x10 or 0x20 in the byte at its offset +7, and in 0x8C075CE0 also for any object with bit 0x10 in the word at object +0x18. Unsure whether there are such triangles or objects. |
| 0x8C1A8134, int32 | D(right direction, centre) of the last ground node that was tested | 0x8C0C1C00, objects against objects. It matters only for the first triangle of a collision mesh in a frame, when an object passes through it and nothing else has written there since. |

A ground node is "tested" if every node above it is open and it is not itself switched off. "Last" goes by this order: a node comes before everything below it, and everything below +0x10 comes before everything below +0x14. If no node was tested, 0x8C1A8134 stays as it was. The 28 bytes are left in every case.

At a third place nothing has to be left. The original has numbers in the five int32 at 0x8C1A81CC, 0x8C1A81D0, 0x8C1A81D4, 0x8C1A81D8 and 0x8C1A81E0. After 0x8C06FCC0 they are the scenery offsets for ahead, left, right and top, and 0; 0x8C070040 sometimes changes them. 0x8C0C1820 reads them only if the first triangle of an object's collision mesh, or of a ground block, has bit 0x200 in the halfword at its offset +6. Unsure whether any has. If two runs ever part at a collision, look here first.

### Stack

Some library routines take another time when the game's stack pointer is aligned differently. So while one of the ten runs, the stack pointer has to stand as many bytes below its place on entry as the table in section 6 says, from after the 24 cycles for entering have been charged until the routine returns. It counts wherever a routine calls another one. In the five that call nothing it could count only for the code of an interrupt that comes while they run. Unsure whether it ever does.

## 6. Time

These amounts have to be exact. With several views, 0x8C0D8EA0 shortens and lengthens the view range of all cameras and the fog depths of the level according to the average frame rate. So the time that is charged changes what is in sight later on. (It does so only if there are at least as many views as the number at 0x8C191324 says. Unsure what that number is.)

All numbers are virtual cycles. What is due at the start includes the 24 for entering a routine, which the toolkit charges by itself. A routine that is called pays for itself.

| Routine | At the start | Later | Stack, bytes |
| --- | --- | --- | --- |
| 0x8C06D2A0 | depends on the zoom, see below | | 76 |
| 0x8C06D3E0 | 24 | | 8 |
| 0x8C06D660 | 192 | | 36 |
| 0x8C0852E0 | 24 | | 0 |
| 0x8C06FCC0 | 72 | 225 for each scenery block after the first, and the test of each block | 76 |
| 0x8C070040 | 72 | 209 for each node after the first, and the test of each node | 80 |
| 0x8C0703E0 | 24 | the test of the sphere | 76 |
| 0x8C070580 | 24 | 48 for each placed object after the first, 31 for each light after the first. A sphere test costs what 0x8C0703E0 costs. | 44, with room for a sphere in it |
| 0x8C0706A0 | 24 | 237 for each node after the first, and the test of each node | 1,104 |
| 0x8C070900 | 24 | | 8 |

What a test costs depends on how it ends. If several lines fit, the first one counts.

| Outcome | Scenery block | Ground node | Object node | Single sphere |
| --- | --- | --- | --- | --- |
| switched off in this view | 0 | 0 | | |
| refused by ahead (distance ahead not above −r) | 24 | 24 | 24 | 24 |
| refused by the view range | | 24 | 24 | 24 |
| refused by left or right | 48 | 24 | 24 | 24 |
| refused by top or bottom | 48 | 48 | 48 | 48 |
| in sight (scenery: also if the fog rule then leaves it out) | 48 | 48 | 48 | 48 |

"Node" means every node that is reached, also one that is switched off or refused. Nodes below a node that is not open, or not in sight, are not reached and cost nothing.

**0x8C06D2A0** costs this much in total, the 24 for entering included. A negative zoom costs as much as the positive one.

| Views | Zoom and price |
| --- | --- |
| 1, 3 or 4 | 0 to 81: 1,948. 82 to 108: 1,940. 109 to 165: 1,932. 166 to 221: 1,966. 222 to 263: 2,000. 264 to 351: 1,992. 352 to 391: 1,984. 392 to 522: 2,018. 523 to 810: 2,052. |
| 2 | 0 to 63: 1,880. 64 to 120: 1,914. 121 to 127: 1,906. 128 to 188: 1,940. 189 to 241: 1,974. 242 to 278: 1,966. 279 to 377: 1,958. 378 to 401: 1,992. 402 to 556: 2,026. 557 to 803: 2,018. 804 to 815: 2,052. |

**When:** time passes only when it is charged, and only then can an interrupt come. So the moments count as well:

- What is due at the start comes before anything else.
- The price of a further item comes when everything about the item before it is finished and nothing has been done for the item itself.
- The price of a test comes before anything is written or called because of its result.

So when another routine is called for an item, this item and all before it have been paid, and nothing that follows. Starts and tests are charged in steps of 24: 72 is three charges, 48 is two. The price of a further item is one charge. For 0x8C06D2A0 the steps are free, because nobody looks at its results before it returns. Keep them small, 24 or less, so that an interrupt does not come much later than it used to.

## 7. Two things the game does not have yet

### 7.1 A picture wider than 4:3

The host gives two whole numbers of pixels, 0 or more, counted in a picture 640 wide: how many more are shown on the left and how many on the right. Both are 0 by default. 16:9 needs 107 on each side, 21:9 needs 240.

**With 0 on both sides everything has to stay the same to the last bit,** time included. With more, nothing that falls inside the wider picture may be left out. Three of the ten have to take part: 0x8C06D2A0, 0x8C06D660 and 0x8C0852E0. The other seven follow, because all their tests go through the camera record. So do the last object test in 0x8C0956E0, the lights and the moving parts of the ground.

**W is the number of pixels by which a side moves out.** It is 0 if the host says 0 for that side, otherwise the host's number + 8. The 8 make up for the rounding of the directions, which can be worth 10 units at the end of the view range. A side with 0 keeps its edge direction and its limit.

**0x8C06D2A0** has to give left and right directions whose planes lie at least W pixels further out. For the left direction S becomes S + K·W/2 with the W of the left side, for the right direction the same with the W of the right side, with the fraction dropped. K, H and unit() stay as in 4.1, and ahead stays. The formula follows from the picture: the edge then lies 320 + W pixels from the centre. (With three or four views the pyramid already reaches 160 pixels past each side of the view, so less would do, but the same formula does no harm.)

If the number is above 0 on either side, the top and bottom edges need the 8 pixels as well, because their directions are rounded in the same way: for both of them S becomes S + 80. (At 4:3 the game loses things of less than a pixel there.)

**0x8C06D660** has to give the pyramid for the zoom of this frame, not of the frame before. With a number above 0 on either side, its result should be what it would be if 0x8C06D2A0 had just been called for the same camera. (It may renew the camera-space directions in the record on the way.) Otherwise things at the edge would come one frame late whenever the zoom gets smaller: from 200 to 190 the edge moves by 5%, which is 22 pixels in a 16:9 picture. The zoom of a frame should be final by then; unsure whether that is always so. With 0 on both sides it must not do this (see 4.3).

**0x8C0852E0** has to give limits for triangles that lie at least as far out as the picture is shown. With a number above 0 on either side:

| Limit | Value |
| --- | --- |
| left | left edge − W if the left edge of the view is 0, otherwise left edge |
| right | left edge + width − 1 + W if left edge + width is 640, otherwise left edge + width |
| top | top edge |
| bottom | top edge + height |

At the bottom, and at a right edge in the middle of the screen, this is one pixel more than at 4:3, where a triangle that lies wholly in the last row or column of pixels is thrown away. Further out is allowed everywhere: these limits only save work. Unsure how the host lays out three or four views in a wider picture. If it does something other than show more on the outer sides, the inner edges need the same care.

**The prices** of section 6 stay the same.

**What this gives,** with the game's zooms and up to 384 pixels a side, at every edge that has its 8 pixels:

- Every sphere whose centre is in the wider picture is in sight, if its radius is 1 or more and it is not refused by the view range. (In the last few units of the range, rounding decides, as it does at 4:3.) For scenery the radius has to be 3 or more of its units, because the eye is rounded there.
- A sphere whose centre is outside, but which reaches into the picture past one of the edges, is in sight if it does so by 1 unit or more (scenery: 3 of its units).
- If it reaches in by less than that, it can still be refused, but only close to the eye: within about 150 units, or 4,000 for scenery. It is the same at 4:3.

**Same for everybody.** What is in sight changes the game itself, not only the picture. Placed objects are created when they are seen, and computer drivers, shadows, scripts and the removal of objects go by the mark "seen". So both numbers have to be fixed for a whole run, and be the same for all players of an online game.

**What the ten cannot cure.** These will still cut a wider picture, so do not look for the fault in the ten:

- The four scenery drawing routines (0x8C064CC0, 0x8C06F1A0, 0x8C06F5E0, 0x8C06F9C0), the effects (0x8C07F920) and the drawing routines 0x8C0634A0, 0x8C0711E0 and 0x8C075440 throw away triangles that lie wholly at x < 0, x > 640, y < 0 or y > 480.
- The colours behind everything (0x8C07A6E0) cover only the view as the view table has it, and the hardware is told to cut off everything outside of it (0x8C0851E0, 0x8C0C6CA0).
- The transitions between scenes cover 0 to 640.
- With more in sight, the space for drawing records and corners is used up sooner, and what no longer fits is not drawn.

### 7.2 A report for testers

The host keeps these counters for each view:

| Part | Counters |
| --- | --- |
| Ground blocks | reached; listed; dropped because the list was full; left out, by reason |
| Ground nodes with children | reached; passed; left out, by reason |
| Object tree: nodes with children, and compartments, each | reached; passed; left out, by reason |
| Placed objects | reached; skipped because they exist or are done with; skipped because they have no definition; in sight; left out, by reason |
| Scenery blocks | reached; drawn; not drawn because nearer than the fog; left out, by reason |
| Lights, and moving parts of the ground, each | tested by 0x8C0703E0; in sight; left out, by reason |
| Objects drawn | the number at game record +0x180AC. When 0x8C070040 is called, it holds the count for this view. |

The reasons: switched off, behind the eye, too far, left, right, above, below. A thing that fails several conditions counts once, under the first of them in this order. For placed objects, the two ways of being skipped come before all reasons. In every line, "reached" (or "tested") must be the sum of the counters after it.

**Lights or moving parts:** a call of 0x8C0703E0 that does not come from 0x8C070580 is for a light if it falls between 0x8C0852E0 and 0x8C070040 of a view, otherwise for a moving part of the ground.

**When they start again:** the counters of a view go back to 0 when 0x8C0852E0 is called for it. The moving parts of the ground are the exception, because they are tested before the drawing of a frame starts. Their counters belong to view 0 and show the tests since the frame before was drawn (none while the game is paused). So they have to survive the two calls of 0x8C0852E0 for view 0.

What lies below a node that is left out is not reached, and not counted one by one. The number of all blocks in the tree, counted once when a level has started, shows how many were not reached.

The report must not write to the game's memory, must not take virtual time, and nothing in the game may depend on it. After a rewind it is right again with the next frame that is drawn.

## 8. Test ideas

### 8.1 Directions in camera space

Right is left with the first number negated. Bottom is top with the second number negated. Ahead is always (0, 0, 4096).

| Views | H | Left | Top |
| --- | --- | --- | --- |
| 1 | 140 | (2697, 0, 3082) | (0, 3109, 2665) |
| 1 | 145 | (2750, 0, 3035) | (0, 3155, 2611) |
| 1 | 150 | (2801, 0, 2987) | (0, 3198, 2558) |
| 1 | 190 | (3133, 0, 2638) | (0, 3463, 2187) |
| 1 | 195 | (3166, 0, 2597) | (0, 3488, 2146) |
| 1 | 200 | (3198, 0, 2558) | (0, 3512, 2107) |
| 1 | 320 | (3663, 0, 1831) | (0, 3835, 1438) |
| 2 | 140 | (2697, 0, 3082) | (0, 3556, 2032) |
| 2 | 145 | (2750, 0, 3035) | (0, 3586, 1978) |
| 2 | 150 | (2801, 0, 2988) | (0, 3614, 1927) |
| 2 | 320 | (3663, 0, 1831) | (0, 3973, 993) |

Three and four views give the same as one.

### 8.2 The pyramid in world space

| | Camera A | Camera B |
| --- | --- | --- |
| Matrix rows | (4096, 0, 0), (0, 0, 4096), (0, −4096, 0) | (3547, 356, −2017), (2048, −616, 3493), (0, −4034, −711) |
| Eye | (100, −200, 50) | (−1234, 567, 89) |
| Zoom, views, range | 190, 1, 12200 | 145, 2, 6000 |
| World ahead | (0, 4096, 0) | (−2017, 3493, −711) |
| World left | (3133, 2638, 0) | (886, 3963, −527) |
| World right | (−3133, 2638, 0) | (−3876, 1213, −527) |
| World top | (0, 2187, −3463) | (−663, 1147, −3876) |
| World bottom | (0, 2187, 3463) | (−1286, 2226, 3188) |
| Offsets ahead, left, right, top, bottom | −200, −53, −206, −150, −65 | 1075, 270, 1324, 274, 764 |

+0x64 is 0 in both.

### 8.3 Single spheres

The largest radius that is still out, and the smallest that is in:

| Camera | Centre | Out | In | Decided by |
| --- | --- | --- | --- | --- |
| A | (100, 800, 50) | | 0 | |
| A | (100, −450, 50) | 250 | 251 | ahead (−250) |
| A | (−2900, 1800, 50) | 1006 | 1007 | left |
| A | (3100, 1800, 50) | 1006 | 1007 | right |
| A | (100, 1300, 2550) | 1312 | 1313 | top |
| A | (100, 1300, −2450) | 1313 | 1314 | bottom |
| A | (100, 12400, 50) | 400 | 401 | range (12600) |
| B | (−1234, 1567, 89) | | 0 | |
| B | (−1234, 317, 89) | 242 | 243 | left |
| B | (1766, 2567, 89) | 2247 | 2248 | right |
| B | (−1234, 2067, 2589) | 1946 | 1947 | top |
| B | (−1234, 2067, −2411) | 1130 | 1131 | bottom |

Also: radius 0xFFFF at (100, −20000, 50) with camera A is in, because the radius is unsigned.

### 8.4 Scenery

- Eye coordinate −5: the test uses −1.
- Fog depth 4000, so 250 in units of 16, and a block of kind 0x02 with radius 20 straight ahead: at distance 230 it is not drawn, at 231 it is.
- Fog depth 40000: read as unsigned, so 2500.
- A block of kinds 0x02 and 0x04 together that is nearer than the fog: not drawn at all.
- Kinds 0x04 and 0x01 together: drawn by 0x8C06F5E0. No kind bit: by 0x8C064CC0.
- Radius −1 (0xFFFF): signed, so a block far to the side is out.
- No blocks: no call.

### 8.5 Ground

- A root with two children, each with two blocks, all in sight: the blocks come out in the order first-first, first-second, second-first, second-second.
- The same with the first child of the root switched off in view 0 (bit 0x04): only the two blocks of the second child in view 0, all four in view 1.
- A child whose own sphere is out, with a block below it whose sphere is in sight: the block is not listed.
- Lowest −3 and highest 0: centre −2.
- 1,100 blocks, all in sight: count 1,024, the first 1,024 in order, and the word after the list is unchanged.
- Nothing in sight: count 0.
- The root is a block: count 1 or 0.
- After every call the 28 bytes at 0x8C1A8170 are the camera's bytes from +0x1C on. With camera A of 8.2 and a single block whose centre is (3100, 1800, 50), 0x8C1A8134 holds −1212. With the root switched off it stays as it was.

### 8.6 Objects and lights

- No object tree: nothing changes, not even 0x8C1CE0F0 and 0x8C1CE0F4.
- Placed objects with bit 0x08, with bit 0x10, switched off in this view, switched off in another view, and without definition: only the one switched off in another view goes on to the test.
- Creating the first object sets bit 0x08 of the third in the same compartment: the third is not handed to 0x8C0883A0.
- Creating an object shortens the view range: the next one is tested with the new range.
- Three lights with bit 0x40, in the order a, b, c: the list then starts with c, b, a, and each has bit 0x10.
- A light with bits 0x40 and 0x80: goes to +0x294. A light with neither: nothing happens, and bit 0x10 stays clear. A light that has bit 0x10 already: left alone.

### 8.7 Switching views, changing the zoom

- Two views, view 1: centre (320, 360), limits left 0, right 639, top 240, bottom 479.
- Four views, view 3: centre (480, 360), limits 320, 639, 240, 479.
- [game record +0x28] = 1024, set 1, two views, view 1: depth table = start + 8 · 1152 · 3 + 1024 = start + 28672.
- 0x8C0852E0 twice for the same view, with the centre changed in between: the centre is right again.
- Zoom 145 through 0x8C06D3E0: 145, 145.0, 72 and 72.0.
- While paused, 0x8C06D660 is not called: the pyramid stays as it is.
- The zoom changes from 200 to 190: the pyramid of that frame still belongs to 200.

### 8.8 The wider picture

These numbers follow from the formula in 7.1. Left edge direction for a W on that side, and top edge direction with its 8 pixels. Right is left with the first number negated, bottom is top with the second number negated.

| Views | H | Left, W = 107 | Left, W = 115 | Left, W = 240 | Left, W = 248 | Top, with its 8 |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 140 | (2246, 0, 3425) | (2216, 0, 3443) | (1831, 0, 3663) | (1811, 0, 3674) | (0, 3066, 2716) |
| 1 | 190 | (2723, 0, 3059) | (2694, 0, 3084) | (2299, 0, 3389) | (2277, 0, 3404) | (0, 3429, 2238) |
| 1 | 200 | (2800, 0, 2988) | (2772, 0, 3014) | (2380, 0, 3333) | (2358, 0, 3349) | (0, 3481, 2158) |
| 1 | 320 | (3407, 0, 2273) | (3387, 0, 2302) | (3082, 0, 2697) | (3063, 0, 2718) | (0, 3819, 1479) |
| 2 | 140 | (2246, 0, 3425) | (2216, 0, 3443) | (1832, 0, 3664) | (1811, 0, 3674) | (0, 3512, 2107) |
| 2 | 150 | (2354, 0, 3351) | (2325, 0, 3371) | (1934, 0, 3611) | (1912, 0, 3621) | (0, 3574, 2001) |

- Both numbers 0: everything the same as before, in every test above.
- Only the left number above 0, one view: right edge direction and right limit unchanged, top and bottom with their 8 pixels.
- One view, 107 on each side, with the 8 pixels: limits left −115, right 754, top 0, bottom 480.
- Zoom from 200 to 190 with a number above 0: the pyramid of that frame belongs to 190.
- Brute force: random cameras and random points that fall on the wider picture and within the range. A sphere of radius 1 around each must be in sight, for scenery one of radius 3. (Stay a few units short of the end of the range.)
- Brute force for triangles: any triangle with a corner on the wider picture must not get a bit that all three corners share. (If the number on the right is 0, leave out the last column of pixels there.)

### 8.9 Report, time and memory

- The report's counters add up as section 7.2 says, for every view and frame.
- With the report switched on and off: the same game memory and the same time.
- One ground block as root, in sight: 0x8C070040 takes 120 cycles. Refused by left: 96. Switched off: 72.
- One sphere: 72 cycles in sight, 48 refused by the range, 72 refused by the bottom edge only.
- Two scenery blocks, the first switched off, the second drawn: its drawing routine is called 345 cycles after 0x8C06FCC0 was called.
- An object tree with a root and two compartments, all in sight: 0x8C070580 is called for the first of them 357 cycles after 0x8C0706A0 was called.
- Whole runs, compared frame by frame with the original: all memory the same, except for the game's stack below its pointer and for working areas that the original wrote to and nobody reads.

## 9. What is not known for certain

| Point | What would settle it |
| --- | --- |
| Whether a root or child address in one of the trees is ever 0, and how deep the trees are (4.6, 4.9) | Load every level and walk both trees |
| Whether the first triangle of a ground block, or of an object's collision mesh, ever takes corners from the triangle before it, that is, has bit 0x200 in the halfword at its offset +6 (4.6, 5) | Look at the first triangle of every block and mesh |
| Whether any triangle or object has the bits that make the 28 leftover bytes matter (5). Leaving them there is right either way. | Look through all models, or watch reads of 0x8C1A8170 to 0x8C1A818B |
| Whether the stack position ever matters in the five routines that call nothing (5). Keeping it is right either way. | Compare whole runs with and without it |
| The number at 0x8C191324 (6) | Read it in a running game with two views |
| Whether the eye can change between 0x8C06D660 and the drawing of a view, and whether scripts that run while an object is created ever change a camera record (4.6, 4.8). The rules hold either way. | Compare the camera records at these moments, in recorded runs |
| Whether the zoom can still change between 0x8C06D660 and the drawing of a view (7.1) | Watch camera +0x78 between the two, in recorded runs |
| How the host lays out three or four views in a wider picture, hands over the two numbers of pixels, and takes the counters of the report (7.1, 7.2) | Ask whoever writes the host |
| Whether the wider picture is free of gaps in the running game (7.1). The rules follow from geometry. | Play with a wider picture and look at the edges, also with several views |
