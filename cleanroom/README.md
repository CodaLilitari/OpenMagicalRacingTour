# New code for the game, written in a clean room

The player runs the game's own code. Setup recompiles it from your disc, on your computer. A few of its routines are replaced by the C in this folder. That C is new: whoever wrote it has never seen the original.

| Part | What it does | Routines | New for you |
| --- | --- | ---: | --- |
| [Sight](sight.c) | Decides what the camera sees: which pieces of ground and scenery are drawn, and which objects and lights come to life | 10 | 16:9 without gaps at the sides, and a [readout](../docs/replays.md#local-mcp-tools) of what is left out and why |

[The description](sight.md) is all that the author had, together with two toolkit headers. [Notes](sight-notes.md) are the author's own.

## How a part is written

| Role | May see the original program | Hands on |
| --- | --- | --- |
| Describer | yes | A description of what the routines do, without code |
| Checker | yes | The same description, checked against the program, with everything taken out that only shows how the original is written |
| Author | **no** | New C, written from the checked description alone |
| Tester | yes | Which results were wrong: inputs, expected and actual results, never code |

1. The author of a part has no other role in it.
2. The author works where no copy of the original, of recompiled code or of anything written from it can be read, and without a way to look for one.
3. Every instruction and every answer is kept, and so is a list of what the author was given.
4. Nobody edits the author's C afterwards. Changes go through the description, or back to the author as a wrong result.

For Sight, the describer, the checker and the author were three separate agents of Claude, by Anthropic. Red coordinated and tested. The author could only read and edit files, and every copy of the original and of older code on that computer was hidden meanwhile. The full record is with Andrei.

**Who has read the original:** Red, Vespera and Coda. They describe, check, test and connect new parts. They do not write them.

## Checks

```sh
python3 -B -m unittest tests.test_cleanroom        # made-up levels, no game needed
python3 -B tools/cleanroom.py table                # after a change: the list of routines
```

With your own disc, the toolkit compares the new code with the original program while the game runs. `BOOT` and `DISC` come from `tools/build_dc.py`. `D` is a folder outside Git, since it holds code made from the game.

```sh
python3 -B tools/cleanroom.py check BOOT DISC --work D --every 1
SIGHT_ZERO=1 python3 -B tools/cleanroom.py runs BOOT DISC --work D --define KR_FRAME_CLOCK
```

`check` compares every call. For Sight that is 380,416 calls in 16 runs: the same results, in the same order, after the same time. `runs` plays the game twice, with the new code and without, and compares every frame.

Two things look like differences and are none:

- **An interrupt inside the routine for the camera's directions comes up to 24 cycles later.** The description leaves open in which steps it spends its time. `check` counts these.
- **The original leaves numbers behind in its working memory, and six other routines read some of them without having set them first.** What they get is chance. The new code leaves nothing there, so on the usual clock a long run can part from the original by a few cycles, and then it is another race. `SIGHT_ZERO=1` gives those six routines a zero in both runs, and the frame clock takes the cycles out. [The test's own file](../tests/sight_check.c) lists the places.

## Connecting a part

[`native/mrt_sight.c`](../native/mrt_sight.c) tells Sight how wide the picture is. For a wider picture it also changes one number in each of [thirteen drawing routines](../native/wide-us-v1.001.csv), which otherwise throw away what lies to the left or right of 4:3. That code stays the game's own. What is in sight changes the race a little, because the game creates many things only when they come into sight. That has two consequences:

- Online, the wider sight is on only if every player shows 16:9.
- [Recordings](../docs/replays.md) were made in 4:3. They ask for the original sight with `OMRT_SIGHT=original`, also when they are shown in 16:9.

`--no-cleanroom` builds a player with the camera from the disc.
