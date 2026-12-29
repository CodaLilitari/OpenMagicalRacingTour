# Notes on sight.c

Written from `description.md`, `kr_port.h` and `kr.h` only. Not compiled and not run.

## How it is built

- One `view_volume`: five inward directions, five offsets and a view range that can be absent.
  It comes in three forms: as stored in the camera (spheres, object tree, report), with offsets
  from the eye now (ground), and from the eye in units of 16 without a range (scenery).
- One `judge(volume, centre, radius)` returns the first reason for refusal, or "in sight". The
  reasons are in the report's order, which is also the order of the price list, so the price
  and the counters both follow from that one answer.
- The ten `PORT` bodies only hold the order of events: charge, read, judge, charge, act.
- The camera-space directions and the world directions are plain functions that charge nothing.
  So 0x8C06D660 can renew the former for a wider picture at no cost in time.
- The trees are walked by recursion, at most 512 levels deep. Deeper nodes are ignored.

## Choices where the description left something open

1. `sight_report` keeps no counters (nothing in the file may change between calls). It judges
   everything again from memory as it is at the time of the call. Consequences:
   - Objects created during the frame count as "exists_or_done", not as "in_sight".
   - "moving_parts" is `null`: memory does not say which spheres the game tests for them.
     This part of section 7.2 is **not delivered**. It would need counters that change.
   - "lights" assumes the game tests the lights in the two lists in use. A list is followed
     until address 0, its own head, something outside RAM, or 1,024 steps; only entries with
     bit 0x10 count.
   - "objects_drawn" is the one word at +0x180AC, so it belongs to the view drawn last, not to
     each view.
   - Scenery is not reached when the word at game record +0x180C0 is not 0.
   - Ground is judged with the eye now, as 0x8C070040 does.
2. The report returns the length of the whole line, like `snprintf`, even if it was cut.
3. "The first of these leads to a model": the first word of the list is the model's address.
4. In 0x8C070580 the camera word and light record word are read again at each item, and so are
   the flags of a light after 0x8C0B4F40 has returned. The two arrays' addresses and counts are
   read when their turn as a whole begins. A negative count is treated as 0.
5. 0x8C06FCC0 and 0x8C070040 work out their volume once, after the start charges.
6. The block count is written once, at the end. 0x8C1A8134 is written after each tested node.
7. The price of 0x8C06D2A0 goes by the size of the signed low 16 bits of the zoom. Above the
   last step of the table the last price is used.
8. A side counts as widened if the host's number is above 0; negative numbers count as 0.
9. The right limit follows the table in 7.1 to the letter: an inner right edge gets one pixel
   more if either side is widened.

## What I would test first

1. That it compiles with the project's warnings.
2. The tables in 8.1, 8.2 and 8.8 (directions, offsets), then the sphere limits in 8.3.
3. The times in 8.9: 120/96/72 for one block, 72/48/72 for one sphere, 345 and 357.
4. 0x8C1A8134 = -1212 (8.5), and the 1,100-block list with the word after it untouched.
5. 8.6: a script that marks a later object, or shortens the view range.
6. A whole-run comparison with the original at 4:3, then the brute-force tests of 8.8.
7. The report with no level loaded, with a short buffer, and its light counts against a count of
   real calls to 0x8C0703E0, since point 1 rests on an assumption.

