# Symbol tables

Three evidence-backed symbol tables live in `symbols/`, one for each release:

| File | Build | Address space | Entries |
| --- | --- | --- | --- |
| [mrt_dc_us_v1.001.csv](../symbols/mrt_dc_us_v1.001.csv) | Dreamcast US (`1ST_READ.BIN`, T-36804N) | Dreamcast SH-4 (`0x8C010000`) | 673 |
| [mrt_psx_us.csv](../symbols/mrt_psx_us.csv) | PlayStation US (`SLUS_011.06`, SLUS-01106) | PlayStation MIPS (`PSX 0x80010000`) | 201 |
| [mrt_win_uk.csv](../symbols/mrt_win_uk.csv) | Windows UK (`WDWRacing.exe`, LTI Gray Matter) | Windows x86 PE32 (`Win32 0x00400000`) | 185 |

Every table uses the `katana-recomp` CSV schema (`address,name,kind,confidence,comment`, `#` comments). Dreamcast SH-4 addresses are the project default; PlayStation (`PSX 0x80...`) and Windows (`Win32 0x004...`) addresses are always marked explicitly.

## Confidence levels

- **`confirmed`**: directly named by a string inside the binary (e.g. Audio64 error strings, Win32 `GAMELOOP_*()` trace prints, DC `signal_opcode_table` names, built-in `object_script_table` entries), exact hardware/header entry point, or an unambiguous 1:1 call-graph + table cross-match across platforms.
- **`likely`**: strong indirect evidence (e.g. CRI error string naming the function, Shinobi `gdFs` vtable slot or hardware signature, paired call-site position in `GAMELOOP_DisplayFrame`).
- **`guess`**: plausible identification where multiple sibling functions share a string (such as the three `mwPlyStartXX` stubs or shared Audio64 error-message helpers) or where a library thunk has not yet been fully verified.

## Using with `katana-recomp`

The Dreamcast CSV plugs directly into `katana-recomp/tools/boundary.py`:

```sh
python3 katana-recomp/tools/boundary.py /path/to/1ST_READ.BIN \
  --game 0x8C05C6A0:0x8C0DAD20 \
  --names symbols/mrt_dc_us_v1.001.csv
```

With the game-code boundary set to `0x8C05C6A0:0x8C0DAD20`, `boundary.py` reports **226** library boundary functions called by game code (**97** reaching Dreamcast hardware, **129** pure-software helpers).

## Dreamcast `1ST_READ.BIN` memory map

See [library-boundary.md](library-boundary.md) for the full boundary breakdown and runtime profile.

| Range | Module / library | Evidence |
| --- | --- | --- |
| `0x8C010000`–`0x8C01002F` | Boot stub (`start`) | CCR setup (`0xFF00001C`), jumps to `syStart` (`0x8C05BDD8`) |
| `0x8C010030`–`0x8C01061F` | Game SH-4 assembly 3D math/transform module | 10 pure-software `ftrv xmtrx`/color-pack routines; `0x8C0103D4` calls C game code `0x8C0633E0` |
| `0x8C010620`–`0x8C0223FF` | Kamui2 (`16,3,2,4 Jul 23 1999`), KAMUI-Darkness (`1,3,0,4`) | Version banners (`kmInitDevice` `0x8C0146E0`, `0x8C01B33E`), PVR/TA/VRAM access |
| `0x8C022400`–`0x8C026A3F` | Sega Sound Driver (`sd*` for `MANATEE2.DRV`) | `"MBLK"`/`"SDRV"` handles, uploads `MANATEE2.DRV` for CRI Sofdec movie audio |
| `0x8C026A40`–`0x8C043FFF` | CRI Sofdec (`mwPly 2.01`, `mwMng 2.00`, `mwRnv2 2.10km2`), ADX / ADXF (`5.53`) | 31+ named `mw*`/`ADX*`/`ADXF*` functions + YUV/MPEG decoding |
| `0x8C044000`–`0x8C05C68E` | Shinobi 1.43 (`gdFs 1.07`, `pd 1.46`, `pdLcd 1.03`, `pdVib 1.01`, `sy*`, `bu 1.44`, `syStart`) + SHC stdio | Banners, ISO-9660 `"CD001"`, `KATANA_FLASH____`, BootROM vectors, `stdin`/`stdout` |
| **`0x8C05C6A0`–`0x8C0DAD1F`** | **Game code** (`main` at `0x8C05DA80`, Crystal Dynamics Gex engine + Dreamcast port) | 1,759 32-byte-aligned GCC functions, 23 `.c` assert paths, 133 signal handlers, 16 object scripts, debug menus |
| `0x8C0DAD20`–`0x8C0E329E` | Audio64 (`Ver 9.0.b.3 Nov 01 1999`, `ac*`/`am*` for `AUDIO64.DRV`) | 193+ error-string-attributed functions |
| `0x8C0E32C0`–`0x8C0E4526` | Shinobi 1.43 upper tail (`syBt*`, `syRtc*`, `syG2*`, BIOS trampolines) | BootROM/FlashROM vectors, AICA RTC (`0xA0710000`), Holly G2 DMA (`syG2DmaSuspend`/`Resume`/`Init`) |
| `0x8C0E4528`–`0x8C0EFFFF` | SHC/Shinobi `libc`/`libm` and GCC `crt`/`libgcc`/EH | `memcpy`, `memset`, `printf`/`sprintf`/`vsprintf`, `sqrtf`, `__main`, `__sdivsi3`, `__udivsi3`, `__fixunssfsi` |
| `0x8C0F11B0`–`0x8C0F739A` | CRI Sofdec SH-4 assembly MPEG/IDCT/YUV helpers | Called via function pointers from `0x8C03xxxx` |

### Source-file ranges in Dreamcast game code

Assert strings inside `1ST_READ.BIN` pin **23** original C translation units in link order:

| Source file | Observed function range | Functions referencing path |
| --- | --- | --- |
| `..\Backpack.c` | `0x8C06E860`–`0x8C06ED00` | 7 |
| `..\Fx.c` | `0x8C0811E0` | 1 |
| `..\Gameloop.c` | `0x8C082960` | 1 (module spans `0x8C082560`–`0x8C085200`) |
| `..\Instance.c` | `0x8C086F40`–`0x8C088040` | 3 |
| `..\Kart.c` | `0x8C088FC0`–`0x8C08CDA0` | 4 |
| `..\Load3d.c` | `0x8C08E8E0` | 1 |
| `..\Signal.c` | `0x8C0996E0`–`0x8C09CAE0` | 5 (133 opcode handlers in `0x8C098AA0`–`0x8C09C500`) |
| `..\Spline.c` | `0x8C09CD80`–`0x8C09F320` | 8 |
| `..\racer\ai.c` | `0x8C09FE60`–`0x8C0A5A00` | 28 |
| `..\racer\carcam.c` | `0x8C0A7180`–`0x8C0A7A20` | 2 |
| `..\racer\racer.c` | `0x8C0A7F60`–`0x8C0ADC40` | 7 |
| `..\local\localstr.c` | `0x8C0B4E40` | 1 |
| `..\menu\menu.c` | `0x8C0B50E0`–`0x8C0B5820` | 13 |
| `..\menu\menus.c` | `0x8C0B5DA0`–`0x8C0B5F40` | 3 |
| `..\menu\menuutil.c` | `0x8C0B8380` | 1 |
| `..\menu\memcard.c` | `0x8C0B9540`–`0x8C0BAB00` | 8 |
| `..\mcard\mcard.c` | `0x8C0BABA0`–`0x8C0BB460` | 10 |
| `..\mcard\mcpsx.c` | `0x8C0BBC60`–`0x8C0BCAC0` | 19 |
| `..\mcard\mcgame.c` | `0x8C0BCBA0`–`0x8C0BCF00` | 6 |
| `..\collide\col_inst.c` | `0x8C0BE0E0` | 1 |
| `..\ascripts\Magic.c` | `0x8C0CB560`–`0x8C0CC540` | 2 |
| `..\ascripts\Powerup.c` | `0x8C0CEE40`–`0x8C0CFC60` | 4 |
| `..\Sound.c` | `0x8C0D6EE0`–`0x8C0D7040` | 2 |

## 3-way cross-platform engine matches

Windows `WDWRacing.exe` retains debug trace strings (`"G2Anim_Install()"`, `"GAMELOOP_ProcessInstances()"`, etc.) before every major subsystem call inside `GAMELOOP_LevelLoadAndInit`, `GAMELOOP_DisplayFrame`, and `GAMELOOP_Process`. Because Dreamcast and PlayStation execute the identical call sequences in the same order — and share the 161-entry `signal_opcode_table` and 24-byte `object_script_table` layouts — the core engine functions align 1-to-1-to-1:

| Symbol | Dreamcast (`1ST_READ.BIN`) | PlayStation (`SLUS_011.06`) | Windows (`WDWRacing.exe`) |
| --- | --- | --- | --- |
| `GAMELOOP_LevelLoadAndInit` | `0x8C082960` | `PSX 0x8001DB5C` | `Win32 0x00420040` |
| `GAMELOOP_AllocStaticMemory` | `0x8C082760` | `PSX 0x8001D940` | `Win32 0x0041FEC0` |
| `GAMELOOP_DisplayFrame` | `0x8C084040` | `PSX 0x8001EF30` | `Win32 0x00420FC0` |
| `GAMELOOP_Process` | `0x8C084500` | `PSX 0x8001F3D8` | `Win32 0x004213F0` |
| `GAMELOOP_ChangeMode` | `0x8C084820` | `PSX 0x8001F5C4` | `Win32 0x004215F0` |
| `GAMELOOP_RequestLevelChange_Enum` | `0x8C084C60` | `PSX 0x8001FA44` | `Win32 0x00421910` |
| `G2Anim_Install` | `0x8C06DDA0` | `PSX 0x80025DE0` | `Win32 0x00404EF0` |
| `KART_InitTracker` | `0x8C088FC0` | `PSX 0x8005296C` | `Win32 0x00428FB0` |
| `FX_Init` | `0x8C07E4E0` | `PSX 0x80030244` | `Win32 0x0041D4A0` |
| `GRAPHICS_InitCameras` | `0x8C0859A0` | `PSX 0x80052264` | `Win32 0x00426BD0` |
| `INSTANCE_InitInstanceList` | `0x8C086E00` | `PSX 0x80020E10` | `Win32 0x004279D0` |
| `INSTANCE_BirthObject` | `0x8C087E00` | `PSX 0x80021F50` | `Win32 0x004284E0` |
| `INSTANCE_IntroLevelBegin` | `0x8C088460` | `PSX 0x800225B4` | `Win32 0x004288D0` |
| `INSTANCE_BackupInstances` | `0x8C0888C0` | `PSX 0x800228CC` | `Win32 0x00428AB0` |
| `LOAD_LoadRelocBinary` | `0x8C08E8E0` | `PSX 0x80023DA0` | `Win32 0x0042D000` |
| `LOAD_LoadScriptCode` | `0x8C08E8C0` | `PSX 0x80023D3C` | `Win32 0x0042CFF0` |
| `OBTABLE_FindObject` | `0x8C090C40` | `PSX 0x8002CA38` | `Win32 0x00434F30` |
| `OBTABLE_LevelInit` | `0x8C090F80` | `PSX 0x8002CD5C` | `Win32 0x00435110` |
| `SCRIPT_LevelInit` | `0x8C098720` | `PSX 0x8002C144` | `Win32 0x004472D0` |
| `SCRIPT_SendLevelBeginMessage` | `0x8C098780` | `PSX 0x8002C1AC` | `Win32 0x00447310` |
| `LIGHT_SetLevelAmbientLight` | `0x8C08D880` | `PSX 0x80022C20` | `Win32 0x0042C240` |
| `LIGHT_InitSources` | `0x8C08DF60` | `PSX 0x80023294` | `Win32 0x0042C820` |
| `SIGNAL_InitSignals` | `0x8C098900` | `PSX 0x80012420` | `Win32 0x004473F0` |
| `SIGNAL_InitLastLogicValues` | `0x8C098980` | `PSX 0x800124B8` | `Win32 0x00447420` |
| `SIGNAL_HandleSignal` | `0x8C09C6A0` | `PSX 0x8001539C` | `Win32 0x004489B0` |
| `CAMERA_Get` | `0x8C06D260` | `PSX 0x8003FF84` | `Win32 0x00407900` |
| `CAMERA_CalculateViewVolumeNormals` | `0x8C06D2A0` | `PSX 0x8003FFA4` | `Win32 0x00407920` |
| `PIPE3D_SetUpFacadeMatrices2` | `0x8C0938C0` | `PSX 0x80028720` | `Win32 0x0043D7E0` |
| `GLUE_Process` | `0x8C0AFB60` | `PSX 0x8004DB04` | `Win32 0x004233C0` |
| `RUMBLE_Process` | `0x8C097580` | `PSX 0x80067254` | `Win32 0x00447BD0` |
| `GAMEPAD_Clear` | `0x8C085B40` | `PSX 0x8006A62C` | `Win32 0x00421CC0` |
| `signal_opcode_table` (161 entries) | `0x8C13D3B0` | `PSX 0x8007FD38` | `Win32 0x0046AB80` |
| `object_script_table` (core 8) | `0x8C1910A0` | `PSX 0x8007C7A4` | `Win32 0x004611D8` |

See the three CSVs in `symbols/` for all 133/132/100 matched Signal handlers, all 16 Object Scripts, Dreamcast Audio64/CRI/Shinobi/Debug Menu symbols, PlayStation `BIGFILE`/`libaad` symbols, and Windows DirectSound/DirectInput/DirectDraw/PKR symbols.
