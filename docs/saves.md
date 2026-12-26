# Saves

*Status: Lane B verified (24 December 2026) on both `kr_headless` (`KR_MAPLE_MEMORY`) and `kr_play` (`--memory`). Creating, overwriting, and reloading a 5-block VMU save (`WDWORLDQ_MRT`) across separate processes works byte-for-byte identically on both runners.*

*Walt Disney World Quest: Magical Racing Tour* (US V1.001, `T36804N`) saves Adventure progress, audio/controller options, character/initials, and per-track Best Times into a single 5-block Dreamcast VMU data file (`WDWORLDQ_MRT`) managed by Shinobi 1.43's backup library (`bu*`) over the Maple bus.

![VMU save and load flow across separate processes: profile setup, VMU slot selection, writing WDWORLDQ_MRT, confirmation, Process 2 Load Game showing BCD 0%, and loaded character Amanda Sparkle on Big Thunder Mountain](screenshots/vmu-saves.png)

## Saving and Loading Now

- **Live player (`kr_play`)**: pass `--memory FOLDER`. Katana creates a formatted 128 KiB unit at `FOLDER/A1.bin` in Port A Expansion Socket 1 on first run (and uses `A2.bin`–`D2.bin` if present).
- **Headless runner (`kr_headless`)**: set `KR_MAPLE_MEMORY=FOLDER` with the same folder rules.
- **VMU detected at New Game**: With `A1.bin` attached (and at least 5 empty blocks), choosing **Adventure → New Game** (or **Time Trial → New Game**) bypasses the `"NO MEMORY CARD PRESENT"` warning automatically and proceeds straight into the intro / character setup.
- **Saving**: On the Walt Disney World Park Map, press **Start → SAVE GAME**, select one of the three internal slots (`EMPTY` or an existing slot to trigger `"OVERWRITE SAVED GAME?" → YES`), and wait for `"SAVING GAME / DO NOT REMOVE VMU OR TURN POWER OFF"` → `"GAME SAVED / OKAY"`.
- **Loading in a fresh process**: On subsequent runs with the same `A1.bin`, **LOAD GAME** becomes active (lit in colour) under both **Adventure** and **Time Trial**. Selecting **LOAD GAME** displays the saved slots (e.g. `BCD 0% / EMPTY / EMPTY / GO BACK`), restores the saved character, initials, audio/vibration options, unlocked tracks, and Best Times table, and leaves `A1.bin` completely untouched (read-only).

## What the Game Writes

Measured from `A1.bin` written by `kr_headless` and `kr_play --memory` (both produce the identical 128 KiB image `457b5bec…`):

| Field | Value |
| --- | --- |
| VMU filename | `WDWORLDQ_MRT` (`0x8C0F750C`, also `0x8C11C2F0`), data file (`type = 0x33`, `protect = 0`, `header = 0`) |
| Block count & chain | **5 blocks**: `199 → 198 → 197 → 196 → 195` (allocated top-down in the 200-block user area) |
| Directory & FAT | Directory entry 0 in block `253`; FAT updated in block `254` |
| VMU LCD description (`+0x00..0x0F`) | `"WDworldquest:MRT"` (`0x8C0F74D4`, 16 bytes) |
| Console file manager description (`+0x10..0x2F`) | `"Walt Disney World Quest:MRT     "` (`0x8C0F74E8`, 32 bytes) |
| App ID (`+0x30..0x3F`) | `"WDWORLDQ_MRT\0\0\0\0"` (16 bytes) |
| VMS header geometry (`+0x40..0x4F`) | `icons = 1` (512-byte 32×32 4-bpp icon), `anim_speed = 1`, `eyecatch = 0`, standard VMS CRC-16 (`+0x46`, computed on initial creation — `0xACB3` — while subsequent in-place slot overwrites update each 512-byte slot's own checksum at `+0x0002` without rewriting the 640-byte VMS header), `payload_len = 1,536` bytes (`640 + 1,536 = 2,176` bytes padded to 5 × 512 = 2,560 bytes) |
| Timestamp | Virtual RTC clock (`2000-01-01 00:00:35`, weekday 5 / Saturday on initial save) |
| Bus traffic per save | Each of the 7 blocks (`199..195`, `253`, `254`) goes out as four 128-byte Block Writes (`0x0C`, phases 0–3) followed by Get Last Error (`0x0D`, phase 4), all replying `0x07`, followed by a 5-block read-back (`0x0B`) of `199..195` |

### Internal Payload Layout (`1,536` bytes = 3 × 512-byte Slots)

Each of the three save slots shown in `CHOOSE A FILE TO SAVE YOUR PROGRESS` / `CHOOSE A FILE TO LOAD` occupies 512 bytes (`+0x000`, `+0x200`, `+0x400` relative to VMS byte `640`). Empty slots are all zeroes. Active slots contain:

| Offset (in 512 B slot) | Size | Field (observed from `create` and `overwrite` runs) |
| --- | ---: | --- |
| `+0x0000` | 2 | Active flag (`0x0001`) |
| `+0x0002` | 2 | Slot checksum (updates whenever options/progress change) |
| `+0x0004` | 4 | Save version (`9`) |
| `+0x0008` | 4 | Slot index |
| `+0x000C` | 4 | Random token, copied to `+0x01C8` and compared on load |
| `+0x0010` | 4 | SFX, music, voice, rumble mask. Default `[100, 60, 80, 0x0F]`. Lowering Sound twice and Music once yields `[70, 47, 80, 0x0F]`. |
| `+0x0014` | 1 | Adventure completion percentage |
| `+0x0015` | 1 | Selected character ID (`2` = Amanda Sparkle, visually verified on Big Thunder Mountain starting grid after Load Game) |
| `+0x0018` | 4 | Slot magic `0xABACABCD` |
| `+0x001C` | 4 | Null-terminated 3-letter player initials (e.g. `"bcd\0"`) |
| `+0x0020` | 4 | Unlocked-track mask (`0x80` in the new profile) |
| `+0x0024` | 416 | Thirteen 32-byte track records, each with four bytes of status and counters, three seven-byte race records and one seven-byte best lap |
| `+0x01C4` | 4 | Global progress bits |
| `+0x01C8` | 4 | Duplicate of the token from `+0x000C` |

[Kart](../port/kart.c) returns a 424-byte region starting at `kt + 0x28C`. [The card writer](../port/mcard.c) copies it to slot offsets `0x20..0x1C7`. For zero-based track index `i`, read the status at `0x24 + 32*i`, the race entries at `0x28 + 32*i` plus 0, 7 and 14, and the lap at `0x3D + 32*i`. Each time entry holds four bytes of initials including the terminator, followed by minutes, seconds and tenths. The initial time is `99:59.9`. Index 6 starts with status 3 and is excluded from the ordinary track status count in `0x8C08CF80`.

In a three-lap Adventure run on Big Thunder Mountain, index 7 contained `04 21 09` and `01 16 07` (hex). These match the on-screen race time of 4:33.9 and best lap of 1:22.7. The finish was second place, with completion still at 0%. The initial and updated options survived fresh-process loads. The 424-byte progress region was identical after changing only the options, saving and loading again. A separate first-place run recorded 4:02.5 and a 1:14.7 best lap. The slot showed 5% and an unlocked-track mask of `0x184`. A fresh player entered Dinosaur, and another player entered Blizzard Beach from the save with updated audio settings. Both loads left the test card unchanged.

The next save after opening the map changed one progress byte at `0x1C5`. The final word went from `0x4061` to `0xC261`, both with and without an options change. [The park map](../port/parkmap.c) checks the newly accessible entries and marks bits `i + 7` for its reveal effects. Entries 2 and 8 account for the two new bits. All thirteen track records and the unlocked-track mask stayed unchanged. See [the validation notes](validation.md).

## Game Memory Card Stack (SH-4 Addresses)

From `1ST_READ.BIN` string cross-references and the [handoff](handoff.md) / library boundary survey:

- **Menu UI (`..\menu\memcard.c`)**: `0x8C0B95E0`–`0x8C0BA77C` (save/load slot picker, overwrite confirmation, card selection, error messages).
- **Card abstraction (`..\mcard\mcard.c`, `..\mcard\mcgame.c`)**: `0x8C0BABEC`–`0x8C0BB9E8` and `0x8C0BCC54`–`0x8C0BCF84` (three-slot profile management, `WDWORLDQ_MRT` filename at `0x8C11C2F0`).
- **Dreamcast VMS wrapper**: `0x8C05E502`–`0x8C05F0B4` (builds VMS header with `WDworldquest:MRT` / `Walt Disney World Quest:MRT     ` at `0x8C05E9F0`, drives Shinobi 1.43 `bu*` calls with completion callback `0x8C05EE00`, progress callback `0x8C05EF80`, mount work buffer `0x8C8C1200`, and load buffer `0x8C8C32E0`).
- **Shinobi 1.43 Backup library (`bu*`)**: `buInit` (`0x8C049990`), `buSetCompleteCallback` (`0x8C049C02`), `buSetProgressCallback` (`0x8C049C08`), `buMount` (`0x8C04A584`), `buGetDiskInfo` (`0x8C049C1A`), `buStat` (`0x8C049CC4`), `buIsExistFile` (`0x8C04A29C`), `buGetFileSize` (`0x8C049C9C`), `buGetFileInfo` (`0x8C049DB2`), `buSaveFile` (`0x8C04A388`), `buLoadFile` (`0x8C04A1AC`), `buIsReady` (`0x8C04A20C`), `buUnmount` (`0x8C049D84`).

## Automated Verification

[`tools/check_saves.py`](../tools/check_saves.py) verifies all three phases automatically against [`data/saves-us-v1.001.json`](../data/saves-us-v1.001.json) using a temporary VMU directory outside git:

```sh
python3 -B tools/check_saves.py PATH/kr_headless PATH/1ST_READ.BIN PATH/tracks
```

1. **Create**: fresh `A1.bin` → Adventure New Game (Amanda Sparkle, `BCD`) → Save Game Slot 0 → verifies Maple writes, 5-block FAT chain, VMS CRC-16, slot fields, and pinned SHA-256 (`457b5bec…` / `e6fa7515…`).
2. **Overwrite**: second fresh process loads `BCD 0%`, lowers Sound/Music in Options, overwrites Slot 0 (`YES`) → verifies updated option bytes, updated slot checksum (`0x5F62 → 0x5E1B`), and pinned overwrite SHA-256 (`172296b7…` / `bd808483…`).
3. **Read-only reload**: third fresh process loads the updated save → verifies only `0x0B` block reads cross the Maple bus and `A1.bin` is byte-for-byte unchanged.

`kr_play --memory` was also verified end-to-end with the same Phase 1 and Phase 3 inputs (`--unthrottled --mute --frames`), producing the exact same `A1.bin` (`457b5bec…`) byte for byte, displaying `GAME SAVED` in Process 1 and `BCD 0% / CHOOSE A FILE TO LOAD` in Process 2, and leaving `A1.bin` unchanged on reload.

Use `--native` with the combined build. The check verifies the inner slot checksum, version and duplicated random token, checks backup operations on the expected memory unit, then starts a third process to reload the file. With `KR_LOG_BACKUP` enabled, the game records the applied settings and character after a successful load. The checker compares those values against the overwritten slot and requires the entire `A1.bin` to remain unchanged during read-only reload. [Parser and corruption tests](../tests/test_saves.py) use synthetic data.
