# KH1 Full Party: Technical Guide

How the mod works, how the code is laid out, and everything learned so far
about *Kingdom Hearts Final Mix* (PC, HD 1.5+2.5 ReMIX) while building it.

Audience: contributors (human or AI) who want to fix bugs or add features.
Companion document: [AI Workflow Guide](AI-WORKFLOW-GUIDE.md) (how to set up
tools and repeat the research / build / test loop).

Conventions in this document:

- Addresses are **RVAs in the Steam global build** of
  `KINGDOM HEARTS FINAL MIX.exe` (image base 0x140000000, build stamp
  0x669e37ce) unless marked *Epic*. In a disassembly the VA is
  `0x140000000 + RVA`.
- "Slot" means the party **body** array (0 Sora, 1 friend, 2 friend, 3 the
  mod's extra member). "List position" means the **party list** in the save
  (0 Sora, 1 friend 1, 2 friend 2, 3 reserve).
- Facts marked **(verified)** were confirmed in the running game. Facts
  marked **(static)** come from reading code and data and are very likely
  right but were not watched live.

---

## 1. What the mod does

The game keeps a four-entry party list (Sora, two friends, a reserve member)
but only spawns three bodies. The mod spawns the reserve as a **fourth body in
party slot 3**, gives it its own AI, HUD gauge, model memory, weapon and voice
slots, and widens every game table that was sized for three party members.

It is a single DLL (`kh1party.dll`), loaded by OpenKH **Panacea** (the OpenKH
Mod Loader) from `openkh/mod/kh1/dll/`. All work happens in `DllMain`: detect
the build, check every patch site, apply patches and hooks. If anything does not
match, everything is rolled back and the game runs unmodified.

History: the first versions existed only as a DLL. The current C source was
rebuilt from that DLL by disassembly (`src/tables.c` still says "generated from
the original kh1party.dll") and has since been extended (1.0.1 to 1.0.3).

---

## 2. Repository

GitHub: `Banana-J0ee/KH1-Full-Party-Mod`

| Branch | Target | Version string |
|---|---|---|
| `main` | Steam global release | `1.0.3` |
| `epic` | Epic Games Store release | `1.0.3-epic` |

`epic` = `main` plus an address translation layer. Every change is made on
`main` first, then merged into `epic` and the Epic address table regenerated
(section 4.3).

```
src/
  kh1party.h   shared header: address macros, game constants, entity fields,
               hook types, every cross-file declaration
  dllmain.c    entry point; checks the process is KH1FM; kh1party_off.txt
  core.c       logging, near-image allocator, patch/hook engine, rollback
  version.c    build detection (code/data delta search)
  install.c    applies every patch group in order; rollback on any failure
  tables.c     hook sites (expected bytes) and rip-relative reference tables
  party.c      4th body: model memory, weapon/voice slots, room-entry spawn,
               slot assignment, spawn position, summons, party-menu swap
  ai.c         second friend-AI context ("context B"), party commands,
               heal-target selection over three friends
  hud.c        4th HP gauge, level-up prompt, item pop-up, pause-menu figures
  scene.c      keeps the 4th member out of cutscenes/scripted scenes
  trinity.c    room-script fixes: Trinity marks, scripted heals, helper gates
  debug.c      crash logger (VEH) and the debug command channel
  addrmap.c    (epic branch only) generated Steam->Epic RVA table
tests/
  harness.c        maps a game exe like Windows would and runs the full install
                   offline; reports every site that does not match
  trinity_test.c   offline test of Trinity-check recognition
  heal_test.c      offline test of attach-block / helper-flag recognition
  shim/windows.h   minimal Windows API shim so the harness builds with gcc on Linux
tools/epic_map/    (epic branch) generator for src/addrmap.c
tools/research/    game-data tools: archive extractor, room/script parsers,
                   native-call scanner, test-input builder (see its README)
tools/debug/       testing tools for the running game: the KH1-Debug DLL
                   (O key, Sora one-hit kills, HP tracer)
docs/              this guide, the AI Workflow Guide, OPEN-TASKS.md
.github/           issue and pull-request templates
build.sh, package.sh, mod.yml, README.md, CHANGELOG.md, CONTRIBUTING.md,
LICENSE (MIT), icon.png, preview.png
```

Not in git on purpose: game executables, extracted game files and research
scratch files.

The **KH1-Debug** testing DLL is in `tools/debug/kh1-debug/` (section 11.3).
It's a separate tool and never part of the mod's DLL or release zips.

---

## 3. Build, test, package

Compiler: **llvm-mingw 20250114, x86_64 UCRT** (`x86_64-w64-mingw32-clang`),
from <https://github.com/mstorsjo/llvm-mingw/releases>. Runs on Linux or
Windows. Other MinGW compilers may work but are untested; MSVC is not used.

```sh
CC=/path/to/llvm-mingw/bin/x86_64-w64-mingw32-clang ./build.sh   # -> build/kh1party.dll
./package.sh                                                     # -> dist/KH1-Full-Party.zip (Mod Manager archive)
```

Flags (`build.sh`): `-O2 -std=c11 -fno-strict-aliasing -shared
-Wl,--subsystem,windows,--exclude-all-symbols -s -static-libgcc`, all
`src/*.c` in one command.

Offline install check (Linux, plain gcc, no game needed, only a copy of the exe):

```sh
cd tests
gcc -O1 -w -I shim -include shim/windows.h -o /tmp/harness harness.c \
    $(ls ../src/*.c | grep -v -e dllmain.c -e debug.c)
/tmp/harness "/path/to/KINGDOM HEARTS FINAL MIX.exe"
# expected last line: RESULT install=1 errors=0 ...   (epic: ... unmapped=0)
```

Run the harness on **every change**, on Steam (`main`) and Epic (`epic`).
`errors=0` means every expected byte, every rip-relative target and every
native-table entry matched. It does not prove the change behaves correctly in
game.

Installing by hand (what the Mod Manager does): copy the DLL to
`openkh/mods/kh1/<ModFolder>/dll/kh1party.dll` **and**
`openkh/mod/kh1/dll/kh1party.dll`. The Mod Manager rebuilds `mod/` from
`mods/` on every build, so the copy in `mods/` is the one that lasts. The DLL
is locked while the game is running.

---

## 4. Addressing model

### 4.1 Steam: RVAs plus deltas

All addresses in the source are Steam-global RVAs. `A(rva)` (in
`kh1party.h`) turns one into a pointer:
`g_base + rva + (rva < CODE_END_RVA ? g_code_delta : g_data_delta)`.

`version.c` finds the deltas at start-up: if the anchor hook sites do not match
at delta 0, it searches ±64 KB for a code delta where they all match, then the
data delta. This covers builds whose code is identical but shifted (such as
the Japanese Steam release). If nothing lines up, the mod logs "unsupported
game build" and does nothing.

Helpers: `G8/G16/G32/G64/GF/GP(rva)` read game globals; `F8/F16/F32/FF/FP(ptr, off)`
read object fields; `FN(rva, ret, args...)` calls a game function.

### 4.2 The game's handle table

Many object references are 32-bit **handles**. `HGET(h)` calls the game's
lookup at 0x38adc0. Layout (static): table at 0x2ee3980 (Epic 0x2ee4730);
`ptr = table[(h & 0x7fffffff) >> 25] | (h & 0x1ffffff)`. Handle 0 means null.

### 4.3 Epic: the address table

The Epic executable is the same code linked in a different order: functions
and globals move by **different** amounts. On `epic`, `A()` calls
`game_addr()`, which looks the Steam RVA up in `src/addrmap.c` (a sorted list
of `{lo, hi, delta}` ranges). An address that is not in the table counts as
**unmapped**, and the install refuses to run.

`addrmap.c` is **generated**; never edit it by hand:

```sh
tools/epic_map/run.sh STEAM_EXE EPIC_EXE      # needs python3, objdump, gcc
```

How it works:

1. It disassembles both executables with objdump.
2. It collects every hex literal in `src/*.[ch]` that could be an address.
3. It matches functions between the two builds by instruction shape, maps
   code addresses instruction by instruction (checking neighbours), and maps
   data addresses through the game's own references to them.
4. It traces an install on the Epic build to catch computed addresses
   (table base + offset).

Consequence: **any new address literal must appear in the source** before you
regenerate; then run the Epic harness (`unmapped=0`). If a literal appears only
in a comment, it still gets mapped, which is harmless.

Verified Epic examples: party array 0x2d37c80 (Steam 0x2d37280); build stamp
0x669e4448. Function deltas near the script natives are typically -0x22c0 and
-0x2150; data deltas vary (+0xa00, +0xfd8, +0x162d0, ...). Always let the tool
decide.

---

## 5. The patch and hook engine (`core.c`)

Every byte written into game code goes through `write_code()`, which saves the
original bytes for `patches_rollback()`.

| API | Use |
|---|---|
| `patch_bytes(rva, expect, repl, n, name)` | Replace n bytes, only if they equal `expect` (NULL skips the check). |
| `patch_u8(rva, old, new, name)` | One byte, typically a loop count `3 -> 4`. |
| `patch_riprel(site, extra, old_target, new_target, name)` | Retarget a rip-relative operand (rel32 at `site`, `extra` more bytes in the instruction). Checks the operand currently points at `old_target`. Used to move game tables into mod memory. |
| `patch_nop_riprel(site, len, dispoff, old_target, name)` | NOP out one rip-relative instruction after checking its target. |
| `hook_fn(&H_x, handler)` | Function-entry hook. Returns a trampoline that runs the original. Wrappers use `ARGS4` / `CALL4(o)` to forward rcx, rdx, r8 and r9 untouched. |
| `hook_ctx(&H_x, handler)` | Mid-function hook. Saves flags, all general registers and xmm0-5 into a `Ctx`, calls `u64 handler(Ctx*)`. Return 0 to run the moved instructions and continue; return an address to jump there. `CTX_RSP(c)` is the original rsp. |

A `HookSite` (`tables.c`) records the name, RVA, length, the expected bytes,
and the offsets of rip-relative fields inside those bytes. Those fields are
not compared (they differ between builds) and are fixed up when the
instructions move into the trampoline.

`near_alloc()` returns memory within ±2 GB of the game image, so rel32 jumps
and retargeted rip-relative operands reach it. All hook stubs and relocated
tables live there.

**Script native hooks** (newer code in `trinity.c`) do not patch code. They
swap the function pointer in the script **native table** (section 8.3),
checking that the entry holds the expected original first:
`hook_native(index, fn_rva, wrapper, &orig, name)`.

---

## 6. Module by module

### 6.1 install.c: order of installation

`version_detect` → `alloc_tables` → `install_spmem` → `install_wslot` →
`install_voice` → `install_party` → `install_ai` → `install_hud` →
`install_trinity`. Any failure (or `g_patch_errors > 0`) rolls everything back.

`alloc_tables` allocates the mod's copies of the widened tables: model memory
(96 blocks), block records, weapon slots, voice slots, the allocator cursor,
AI friend sources, slot-3 state (0x190), the 4th HUD gauge (0xdf0), level-up
prompt state, menu matrices, item window, and a 128 KB buffer for weapon slot 3.

### 6.2 Model memory (party.c, install_spmem)

- **Pool and records:** the game's model pool (0x0d2ada0, 64 blocks of 256 KB,
  a 0x50-byte record per block at 0x2869dd0) is moved to mod memory with 96
  blocks. The extra member's model lives in blocks 80-95.
- **Gap blocks:** blocks 64-79 are kept empty on purpose. Big summons load
  into blocks 52-63 and overflow about two blocks past 63; in 1.0.1 that
  overflow overwrote the extra member and crashed when a summon ended.
- **Patched references:** every reference to the pool or its records is
  retargeted (`R_SPREC`, 100 sites), and the block-count limits are raised.

### 6.3 Weapon slots and voice banks (party.c)

- **Weapon slots:** 0x296b540, 0x30 bytes each, 3 → 4. The fourth uses its own
  buffer. Each slot has a sound-effect group of `-3 - n`, and slot 3 would
  collide with another group, so `h_w_seid` gives it a free one.
- **Voice banks:** 0x2d37160, 0x22 bytes each, 3 → 4.
- **Equipment menu:** it skipped the "swap weapon model" step for list
  position 3, because the reserve had no body. The mod now lets it run, so the
  extra member's weapon model changes as soon as the new weapon is confirmed.

### 6.4 The party arrays and spawning (party.c, install_party)

- **Party body array:** 0x2d37280, 8-byte pointers, 3 → 4. The game kept its
  entity allocator cursor in the qword right after it (0x2d37298); that cursor
  moves to mod memory.
- **Loops over the party:** the `party_end` sites end at 0x2d372a0 instead of
  0x2d37298, and the `friend_end` sites one slot later. The `four[]` patches
  raise the loop counts in "find slot by char", "find ent by char", the two
  stat write-back loops, "status effect all" and the command-menu targets.
- **Room load (`friendfilter`):** the game disables party actor records whose
  character is not in list position 1 or 2. The mod also keeps the reserve's
  record.
- **Slot assignment (`slotassign`):** the slot is the character's position in
  the party list, so the reserve goes into slot 3.
- **Spawn position (`spawnpos`):** the extra member gets an entrance position
  (between the friends).
- **Party menu swap (`partyswap`):** swaps the extra body when you change the
  reserve in the menu.
- **Summons:** hide the extra member like the other two friends and restore
  it afterwards (`summon_*`).
- **Friend checks (`isfriend`, `flag_bc730`):** treat slot 3 as a friend.

### 6.5 AI context B (ai.c)

The friend AI keeps all its state in module globals and drives "the friends"
from them. The mod keeps a second, private copy of those globals (context B).
Around every AI entry point (`ai_tick`, `ai_pre`, `ai_post`, `ai_init`,
`ai_destroy`, `ai_reset`, `ai_shutdown`, `ai_start`) it swaps A and B, runs
the game's code again for slot 3, and swaps back.

- **Friend sources:** while B is active, the AI believes it drives friend 1
  alone. Its friend sources are redirected through `g_aisrc`, and its
  formation spot is straight behind Sora.
- **Party commands:** the command button sets bit 0 of 0x2d539e0 for one
  frame. `ai_pre` decides whether context A or context B consumes it.
- **Heal targets:** every friend heal decision (Cure, potions, ethers, the
  item pick) chooses among all three friends, not two.

### 6.6 HUD (hud.c)

- **HP gauge:** a 4th gauge in mod memory, cloned from the game's friend
  gauge. Gauge records are 0xdf0 bytes; index 3 is the summon gauge.
- **Level-up prompts, item pop-up:** extended to four members.
- **Pause-menu figures:** four walking figures, scaled to 80%
  (`g_mf_pct`) and laid out from x = 2025 in steps of 78.
  - Their matrices are copied from 0x52abb0 into mod memory.
  - The x positions come from a table at 0x52b0e8 indexed by figure count.
  - Height: the projection setup at 0xd4af0 takes the screen y centre as its
    6th argument (stack +0x28). With four figures the mod lowers that centre
    by `g_mf_dy` (14 units, about 3% of a ~448-unit-tall screen), which draws
    the figures higher. All four values can be tuned live with the debug
    command `menufig`.

### 6.7 Scenes (scene.c)

Event scripts only know about Sora and two friends. `ev_orders_hook`
(0x28e6e0) watches the friends. When a scene **steers** them (event-control
bit 0 of entity +0x444) or **hides** them (bit 0 of entity +0x0 cleared),
the mod does the same to the extra member:

1. Sets its event-control bit.
2. Stops its AI (0x1cf300).
3. Hides it.

When the scene ends, it shows the extra member again, placed between the
friends (or behind Sora) through 0x1d2530 / 0x292660.

`trinity_scene_override()` lets the room-script fixes switch this rule off
temporarily, so a script can use the extra member. `scene_release_extra()`
undoes the hiding at once.

### 6.8 Room-script fixes (trinity.c)

All three fixes wrap **script natives** and recognise one exact instruction
pattern around the call. They change nothing anywhere else. See section 9 for
why this is needed.

1. **Trinity marks (natives 281 and 126).**
   - All 299 Trinity marks test
     `slot1 ∈ {Donald,Goofy} && slot2 ∈ {Donald,Goofy}` with the shape
     `push n; native 281; popv X; pushv X; push 1; eq; pushv X; push 2; eq; or; jz`,
     and the same segment contains `push 83; native 454` (reaction command 83 =
     Trinity).
   - When the reserve is Donald or Goofy and the other one is in slot 1 or 2,
     slot 1 reads as Donald and slot 2 as Goofy, but only inside that pattern.
     Offline: 606 of 1,808 native-281 call sites match; none of the other
     1,202 do.
   - The Trinity move is sub-program 50 (started by `native 126(50)`). It binds
     Sora, Donald and Goofy by character, so it finds the extra member.
   - While program 50 runs, the scene rule is off. **(verified in game)**
2. **Scripted heals (native 571).**
   - Room heal sequences fully heal each party character's script thread, and
     usually skip the one "sitting out", whom the script reads from list
     position 3 (`native 281(3)`).
   - When any heal of a sequence runs, the wrapper scans the calling segment
     for every `push n; native 571`. If one target thread's attach block
     (section 8.5) names the extra member's character, the extra member is
     fully healed (0x2a56f0).
   - Covers 11 sequences for Donald/Goofy, 5 for Beast, 3 for Jack and 1 for
     Peter Pan. **(verified: Unknown fight, Chapel pc13)**
3. **Helper gates (natives 281 and 455).**
   - Cave of Wonders rooms al12-al14 (Aladdin) and Hollow Bastion pc09-pc11
     (Beast) keep a "helper is here" flag from
     `push 1; 281; pop A; push 2; 281; pop B; A==X || B==X; push 1/0; pop F`.
   - Reaction command 100 at the spot plays the helper event only if F is set.
   - In those six rooms only (checked through the current world/room
     variables), slot 1 reads as the helper inside that block when the helper
     is the extra member.
   - When command 100 is used (`native 455` reports it), the scene rule stands
     down until the friends leave the event.
   - Recognised 26 times for Aladdin (al12-al16) and 21 for Beast. al15/al16
     only use the flag for scene casting and are excluded by the room check.
     **(verified in game: Treasure Room with Aladdin as the extra member)**

### 6.9 Debug support (debug.c)

- **Crash logger:** a vectored exception handler writes the first few access
  violations or illegal instructions to `kh1party_log.txt`, with registers and
  the game return addresses found on the stack.
- **Debug channel:** if `kh1party_debug.txt` exists next to the game exe
  (lasting) or next to the DLL (cleared by every Mod Manager build) at start-up, extra logging is enabled (every `if (g_debug) logf_(...)`), and a
  thread runs commands written to `kh1party_cmd.txt`:

```
r <addr> [len]         hex dump            w <addr> <hex bytes>   write
call <rva> [a b c d]   call a game function on the main thread
sleep <ms>             ?party   party / slot / AI state
setparty f1 f2 rsv     set the party list  warp <world> <room>
hudpos dx dy shift     menufig x0 step pct [dy]
<addr> = game RVA, xADDR = absolute, leading '*' dereferences (e.g. **2868ba0+48e)
```

---

## 7. Game reference

### 7.1 Characters

| id | char | id | char |
|---|---|---|---|
| 0 | Sora | 6 | Ariel |
| 1 | Donald | 7 | Jack |
| 2 | Goofy | 8 | Peter Pan |
| 3 | Tarzan | 9 | Beast |
| 5 | Aladdin | | |

(id 4 is not a party character used here.)

### 7.2 Worlds and rooms

| id | code | id | code |
|---|---|---|---|
| 0 | dh (Dive to the Heart) | 9 | lm (Atlantica) |
| 1 | di (Destiny Islands) | 10 | nm (Halloween Town) |
| 2 | dc (Disney Castle) | 11 | he (Olympus Coliseum) |
| 3 | tw (Traverse Town) | 12 | pi (Monstro) |
| 4 | aw (Wonderland) | 13 | pp (Neverland) |
| 5 | tz (Deep Jungle) | 15 | pc (Hollow Bastion) |
| 6 | po (100 Acre Wood) | 16 | ew (End of the World) |
| 8 | al (Agrabah) | | |

IDs 7, 14 and 17 are unused (`xx` in the table). The world-code pointer table
is at 0x4dcca0. World names are inferred from the rooms' contents; the codes
and numbers come from the table.

- **Current location:** the world is `[0x233fe84]`, the room is
  `[0x233fe8c]`.
- **Room numbering:** room files are named `<code><NN>.ard` with NN =
  **room + 1** (rooms are 0-based in memory, files start at 01). So al13 is
  world 8, room 12. **(static, consistent with the helper gates)**
- **Warp target:** 0x233feb8 / 0x233febc (used by the debug `warp` command).

### 7.3 Save data and party list

- `[0x2868ba0]` = pointer to the save data.
- Party list: save+0x48e..0x491 = Sora, friend 1, friend 2, reserve
  (0xff = empty). **(verified)**
- Per-character records of 0x74 bytes in the save hold the persistent HP and
  MP. Stats are reloaded from them by 0x2a5130, which reads HP at record+1, max
  at +2, MP at +3 and max at +4.
- 0x285030(char) returns the party-list position of a character across all
  **four** positions, or -1.

### 7.4 Entities

- **Entity pool:** 0x2d372a0 to 0x2d534a0, 0x4b0 bytes each. An entity is
  active when `(e+0x374 & 3) == 1`.
- **Party body array:** 0x2d37280 (slots 0-3 with the mod).
- **Per-slot party state:** 0x2d534a0 + slot*0x190 (three in the game; slot 3
  uses mod memory).

Entity fields:

| offset | meaning |
|---|---|
| +0x000 | flags (bit 0 = visible, 0x30 = flag-stack bits) |
| +0x004 | runtime id, u32: `(type << 16) | idx`, from the room actor record |
| +0x006 | type (3 = party member) |
| +0x010 | position (x, y, z, w floats) |
| +0x06c | handle → stats |
| +0x130 | handle → actor descriptor (character id u16 at desc+0x4c) |
| +0x144 | handle → AI state |
| +0x148 | handle; bit 0x10 of [that+0x184] = "cannot die right now" |
| +0x374 | state (low 2 bits == 1: active) |
| +0x444 | event flags (bit 0 = under event control) |

Stats block: HP +0x3c, max HP +0x40, MP +0x44, max MP +0x48 **(verified)**;
voice channel +0xbd; +0xc8 points to the save record. 0x2d5cb10 is a shared
placeholder stats block that is never written.

Party entity IDs come from the room's actor table and differ per room and
set. In the Chapel (pc13) they are Sora 0x30000, Donald 0x30001, Goofy
0x30002 and Beast 0x30003. In al13 set 0, Aladdin is 0x30000 and Sora 0x30001.
The extra member gets the id of its own record, the same as a regular friend
would **(verified in the Chapel)**. Stand-in models for scenes use type 2
(0x2000n). Use `ard.py` to list a room's ids.

### 7.5 HP, healing and damage

| RVA | function |
|---|---|
| 0x2a4920 | add to an entity's HP (entity, signed delta); clamps to max |
| 0x2a56f0 | full HP heal of an entity (null-safe) |
| 0x2a5130 | load stats from the save record |
| 0x2a4e50, 0x2a5830 | stat reload / write-back over the party (patched 3→4) |
| 0x2ad0b0 | save-point heal tick over the party (patched to 4) |
| 0x39ab50 area | proximity heal loop over slots 0-2 (Tinker Bell style); **not** widened |
| 0x2bfa80 | **damage of one hit** (attack, target entity, hit flags) → damage (Epic 0x2bd8d0) |

The damage calculation at 0x2bfa80 **(static)**:

1. Power: the attacker's strength (from the stats handle at attack+0x5c) plus
   the attack's own power (attack+0x2c).
2. Subtract the target's defense.
3. Look the result up in the damage curve table at 0x2de5dc0.
4. Scale by attack+0xac and clamp to the attack's min and max.
5. Clamp to the target's own min and max (+0xc0 / +0xc2).
6. Apply the element resistance (stats +0x78 + 4×element).
7. Halve or double in some states.
8. If the target is flagged "cannot die right now", cap at HP-1.
9. Never return less than 1.

The attacker entity's handle is at attack+0x34. A character id of 0 there
means Sora, and the function itself uses that test for a Sora-only effect. The
difficulty block pointer at `[0x2d22d30]` holds the knock-back and heal
multipliers.

### 7.6 Pause menu figures

| RVA | what |
|---|---|
| 0x52abb0 | four 4×4 float matrices: camera offset y = 190, z = 400 |
| 0x52b0e8 | per-count x tables: screen x centres around 2048 in PS2 GS units, ~640 wide, ~448 tall |
| 0xd4af0 | projection set-up: (out, 512, 0.8, 0.84, x centre, y centre = 1920, 65792, 16777000, 1.0, 5000) |

The party menu figure count is at 0x2e1f570.

---

## 8. Room scripts

Most party logic lives in **room scripts**, not in the exe. Understanding them
is essential.

### 8.1 Room files (`.ard`)

There is one file per room, `<world><NN>.ard`, extracted from the game's
`kh1_*.hed/.pkg` archives with `tools/research/extract.py`. 235 rooms. Cutscene data
is in `*.evm` files (camera and animation data; no party logic was found
there).

ARD layout **(static)**:

- `u32 count (32)` followed by 33 u32 offsets.
- Entries 6-31 are **sets**: alternative versions of the room for story
  progress. Each set is `u32 nsec` followed by section offsets.
  - Section 0: the actor table, `u32 n` then n × 0x78-byte records.

    | offset | field |
    |---|---|
    | +0 | u16 idx |
    | +2 | u16 type |
    | +4 | model |
    | +0x4c | character id |
    | +0x54 | party flag (1 = party member actor) |
    | +0x60 / +0x64 | program indices |
    | +0x68 | char name[16] |

  - Section 3: scripts: a program table, then KGR blocks, plus inline message
    text.
- **Search for `KGR` blocks directly.** Some program tables reference KGR
  blocks outside the range a naive reader expects; the Chapel heal (pc13) was
  missed that way at first.

At room load, 0x287c60 copies the set's actor table to `[0x296b630]` (count
`[0x296b628]`). It disables party actor records whose character is not in list
position 1 or 2 (the mod keeps the reserve). Then 0x28891a spawns each record
with id `(type << 16) | idx`.

### 8.2 KGR scripts and the VM

A KGR block is `"KGR"` + header; the byte at +0xc is the number of threads.
Each thread is `nseg` (1 byte, then 3 bytes) followed by instruction words.
Each **segment** ends with opcode 5.

| segment | role |
|---|---|
| 0 | runs once at room load |
| 1 | main loop |
| 2-10 | trigger handlers |
| 11 and up | subroutines that other threads request (opcode 22 `req`, 23 `wait`) |

Instruction = u32: low 24 bits = signed operand, high byte = opcode.

| op | name | op | name |
|---|---|---|---|
| 0 | nop | 13 | popb (byte var) |
| 1 | arith (sub-op in operand: 6 eq, 11 ne, 12 and, 13 or, 5 ...) | 14 | pushw |
| 2 | jmp (relative) | 15 | popw |
| 3 | jz (relative) | 16 | pushd |
| 5 | end of segment | 17 | popd |
| 9 | push immediate | 21 | push2 (immediate, other form) |
| 10 | pushv (thread local) | 22 | req (request thread n's segment) |
| 11 | popv | 23 | wait |
| 12 | pushb (script memory byte) | 24 | **native call** (operand = native number) |
| | | 30 / 31 | pushbit / popbit (story bits) |

Byte, word and dword variables index a shared **script memory**. Rooms use
fixed offsets for scratch flags, for example 0xa28/0xa2c/0xa30 in the Cave of
Wonders.

VM internals **(static, used by the fixes)**:

- **Interpreter and tables:** the interpreter loop is at 0x1a5080. The opcode
  table is at 0x4e5db0 (40 entries).
- **Thread record:** 0x360 bytes.

  | offset | field |
  |---|---|
  | +0 | bound id |
  | +8 | **bound entity** |
  | +0x80 | code pointer (index 0 = first instruction) |
  | +0x90 | segment table |
  | +0x190 | current instruction index (set before a native runs) |
  | +0x194 | stack top index |
  | +0x198 | stack (s32[]) |
  | +0x33c | flags (bit 5 = which thread bank native 571 uses) |

- **Thread banks:** room program at 0x2382ad0 (count `[0x237f4e4]`); running
  sub-program at 0x23902d0 (count `[0x237f4e8]`). Bank 1: 0x239dad0 and
  0x23ab3e0.
- **Sub-programs:** `[0x2382524]` = number of the running sub-program (0 =
  none); it is set by 0x1a38a0 and cleared when the sub-program ends.
- **Thread lookup:** 0x1c2ee0(bank flag, n) returns thread n's record in the
  running program.

### 8.3 Natives

The native table is at **0x4fa870**: 1,528 × 8-byte function pointers. A
native reads its arguments from the thread stack, can push results, and
returns 2 to continue.

Known natives (Steam function RVA in brackets):

| # | meaning |
|---|---|
| 10 [0x1c8d00] | **attach** the thread to an entity by id. Flips the type byte: type 0 ↔ type 1. A script id `n` (type 0) becomes "character n"; `0x1000n` becomes "party body slot n". Lookup 0x291d30 (see below). |
| 126 [0x1a9d90] | start sub-program N (Trinity move = 50) |
| 281 [0x1acce0] | character id at party-**list** position n (0-3) |
| 285 | (unknown; many calls with small constants) |
| 293 / 294 / 295 | entity/char of list position n |
| 323 [0x1ada30] | add HP to the thread's entity |
| 353 | shows a message (text id pushed before) **(static)** |
| 366 [0x1ae680] | counts party members over 4 positions |
| 454 [0x1af530] | set reaction command (cmd, on/off); 83 = Trinity, 100 = helper/examine spot |
| 455 [0x1af640] | push the reaction command just used (reads `[0x2382a38]`) |
| 517 | used in the Trinity mark logic |
| 570 [0x1b12a0] | give item |
| 571 [0x1b12d0] | **full heal** of thread n's bound entity |

Entity lookup by id, 0x291d30 **(static)**:

| type | meaning |
|---|---|
| 0 | party body slot idx (0-2 in the game; the mod widens the end check at 0x291e34) |
| 1 | character id: scans the party body array, then the pool |
| 0xb | special case |
| others | exact id match over the entity pool |

### 8.4 Script ID cheat sheet

| id in script | resolves to |
|---|---|
| `n` (0-9) | character n (via native 10's flip). Finds the extra member too. |
| `0x1000n` | party body slot n |
| `0x3000n` | the party actor record with idx n (assignment differs per room; see the room's actor table) |
| `0x2000n` | non-party actors, e.g. stand-in models for scenes |

### 8.5 Recurring script patterns

These are the patterns the fixes look for, so recognise them first.

```
; "attach this party thread only if its character is a regular friend"
push 1; native 281; pop A; push 2; native 281; pop B
push X; push A; eq; push X; push B; eq; or          ; or A before X
jz +3; push 0x3000n; native 10
; 268 threads game-wide (Donald 90, Goofy 90, Beast 61, Jack 17, Aladdin 7, Peter Pan 3)

; "helper is here" flag (Cave of Wonders, Hollow Bastion)
push 1; native 281; pop A; push 2; native 281; pop B
push A; push X; eq; push B; push X; eq; or; jz
push 1; pop F; jmp; push 0; pop F

; "who sits out" = reserve
push 3; native 281; popb [0x509]
...  push X; pushb [0x509]; ne; jz; push n; native 571   ; heal unless X sits out

; cache the friend slots once at room load
push 1; native 281; popd M1;  push 2; native 281; popd M2
```

---

## 9. The party-check landscape

Room scripts never look at the 4th member. They only ask "who is in list
position 1 / 2". That is the root of most remaining 4th-member bugs.

Game-wide survey **(static)**: 1,222 distinct native-281 call sites, plus about
2,900 later uses of slot values cached in script memory.

| category | where it leads | status |
|---|---|---|
| Cutscene attachments | which character each script thread controls in scenes | left alone on purpose |
| Scene casting / dialogue | who acts or speaks (e.g. Jack's lines in Halloween Town) | left alone on purpose |
| Trinity marks | reaction command 83 | fixed (1.0.3) |
| Scripted heals | native 571 | fixed (1.0.3) |
| Helper gates | reaction command 100 (al12-14 Aladdin, pc09-11 Beast) | fixed (1.0.3) |
| Unclear | tw10 Donald flag; al02/al19 Aladdin checks that show/hide or wait (possibly the Abu/"Apu" report) | open |

None of the cached slot values feed a reaction command, so the list of real
gameplay gates is short. Halloween Town has no party gate: its two other
commands (117 in nm01, 115 in nm07) depend on Sora's state and progress flags,
not on the party.

**Rule for new fixes:** find the exact instruction shape of the one check you
need. Wrap the native and change its answer **only** inside that shape (and,
if the shape also exists where it should not change, only in the right
world/room). Prove it offline: count matches game-wide and list the rooms.
Never change native 281 globally; that would put the 4th member into hundreds
of cutscenes.

---

## 10. Known limitations and open issues

- Cutscenes only know two friends; the extra member is hidden while scenes
  steer or hide the friends. After reordering the party in the menu without
  leaving the room, the wrong character can be taken out of a scene.
- Changing the reserve while the extra member is not spawned leaves the party
  at three until the next room change.
- The save-point heal sparkle shows on two friends only (the heal covers all).
- The extra member spawns between the two friends.
- Tinker Bell style proximity heal (around 0x39ab50) loops over slots 0-2 only.
- Open research: the tw10 Donald flag; Agrabah al02/al19 Aladdin checks. See
  [OPEN-TASKS.md](OPEN-TASKS.md).

---

## 11. Debugging techniques that worked

### 11.1 Logs

`kh1party_log.txt` (next to the DLL) records the install result and crashes.
With `kh1party_debug.txt` present you also get every debug line; the Trinity,
heal and helper code all log under `g_debug`.

### 11.2 Hardware write-watch (finding "who changed this value")

To find which code heals Sora but not slot 3, a tracer. It's now built into
KH1-Debug (`tools/debug/kh1-debug/`): create `kh1debug_trace.txt` next to the
game exe and restart. How it works:

1. Set CPU debug registers DR0-DR3 on the four party HP fields. Use
   `SetThreadContext` on every game thread (suspend, set, resume; re-arm every
   few seconds for new threads).
2. A vectored exception handler catches `EXCEPTION_SINGLE_STEP`. It logs the
   new value, `RIP - g_base` and the game return addresses on the stack, then
   clears DR6 and continues.

One test run showed `0x2a57a6 ← 0x1b1301 ← 0x1a2c1f`, which is the full heal,
called from native 571, called from the script interpreter. It found the real
cause in one test. Use the same technique for any "why doesn't X change"
question.

### 11.3 The KH1-Debug testing DLL

`tools/debug/kh1-debug/` holds the source, build and package scripts, and a
README. It's installed as its own mod next to KH1 Full Party.

- **O key:** every party member (all four slots) goes to 1 HP and 0 MP.
- **Sora one-hit kills:** a wrapper on the damage function 0x2bfa80 makes
  Sora's hits do at least the target's current HP, while keeping the game's
  "cannot die now" cap. Friends' hits are unchanged. Turn it off with
  `kh1debug_noonehit.txt`.
- **HP tracer:** section 11.2, on with `kh1debug_trace.txt`.

Use it to reach after-fight logic quickly. Keep its code out of the mod's
`src/`: it's a test tool, not a feature.

### 11.4 Offline pattern tests

Before shipping any script-pattern fix, run the matcher over **every thread
of every room** and compare the count against an independent, looser scan.
`tests/heal_test.c` and `tests/trinity_test.c` are examples; their input files
(`vectors.bin`, `threads.bin`) are built from the extracted room files with
`tools/research/make_test_inputs.py`.

---

## 12. Contribution rules

1. Change `main` first, then merge into `epic`, regenerate `addrmap.c`, and
   run both harnesses (`errors=0`, Epic `unmapped=0`).
2. Every patch checks the bytes it expects. Never write blind.
3. Script fixes are pattern-scoped and offline-counted (section 9).
4. Keep cutscenes unchanged unless that is the explicit goal.
5. State what was verified in game and what was not, in the commit message and
   in the changelog.
6. Bump `KH1PARTY_VERSION`, `mod.yml`, `CHANGELOG.md` and the README limits
   together when releasing.
7. Never commit game files, executables or extracted data. Test-only code
   belongs in `tools/debug/`, not in the mod's `src/`.
