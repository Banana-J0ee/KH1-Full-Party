# KH1 Debug

A testing helper for working on **KH1 Full Party**. It is a separate DLL: not
part of the mod, not in the mod's release zips, and not meant for normal
play. It works on the Steam and Epic Games Store builds of KINGDOM HEARTS
FINAL MIX PC; on any other build it logs a line and does nothing.

## What it does

| Feature | On by default | What it's for |
|---|---|---|
| **O key** | yes | Every party member (Sora, both friends, the Full Party 4th member) drops to 1 HP and 0 MP. Fires only while the game window is focused. Use it to see whether something heals the party, e.g. after a boss fight. |
| **Sora one-shot** | yes | Every hit Sora lands does at least the target's current HP, so fights end fast. Targets the game marks "cannot die right now" (scripted story fights) are still capped at HP - 1, the game's own rule, so scripted fights still play out. Donald's, Goofy's and the guests' hits are unchanged. |
| **HP tracer** | no | Watches the HP of all four party slots with CPU debug registers. Each time a party member's HP goes **up** (or changes at all, in "all" mode), it logs the game code that wrote it. This is how the after-fight heal bug in the Hollow Bastion Chapel was found. |

Everything is logged to `kh1debug_log.txt` next to the DLL
(`openkh/mod/kh1/dll/`). The log is rewritten each time the game starts.

## Switch files

Create these as plain text files. Put them **next to the game exe**
(`KINGDOM HEARTS FINAL MIX.exe`), which is the place that lasts: the Mod
Manager clears `openkh/mod/kh1/dll/` on every build. Next to the DLL works
too. They're read when the game starts.

| File | Effect |
|---|---|
| `kh1debug_trace.txt` | Turns the HP tracer on. Empty: logs HP rises. First line `all`: logs every HP change (busy during fights). |
| `kh1debug_noonehit.txt` | Turns Sora one-shot off. |

## Reading tracer output

```
watch slot 3: id 30001 char 1 HP 54/54
HEAL slot 0 HP 69 -> 81  at 2a57a6  stack: 1b1301 1a2c1f
```

- **`watch` lines:** which entity is being watched in each slot, with its
  runtime id, character id (1 Donald, 2 Goofy, ...) and HP.
- **`HEAL` / `HIT` lines:**
  - `at`: the game address (RVA) just after the instruction that wrote the
    value.
  - `stack:`: game return addresses found on the stack, so the first ones are
    the callers.
  - Look them up in the disassembly. In the example: 0x2a57a6 is inside the
    full-heal function 0x2a56f0, 0x1b1301 inside script native 571, and
    0x1a2c1f is the script interpreter. So a room script did the heal.
- **Builds:** addresses are for the build that's running. Steam and Epic
  differ; see the Technical Guide.
- **Limit:** at most 500 trace lines per game start, so long sessions don't
  flood the log.

Typical use: turn the tracer on, enter the room, press O, trigger the event
(win the fight, step on the save point...), then read which slots got a
`HEAL` line and which didn't.

## Build and install

Same compiler as the main mod (llvm-mingw 20250114, x86_64 UCRT):

```sh
CC=/path/to/llvm-mingw/bin/x86_64-w64-mingw32-clang ./build.sh     # -> build/kh1debug.dll
./package.sh                                                       # -> dist/KH1-Debug.zip
```

Install `dist/KH1-Debug.zip` with the OpenKH Mod Manager (*Install a new mod >
Select and install Mod Archive*), tick it next to KH1 Full Party, and run
*Build Only*. By hand: put the DLL in `openkh/mods/kh1/KH1-Debug/dll/` with this
`mod.yml` next to it, and also in `openkh/mod/kh1/dll/`.

To remove it, untick it in the Mod Manager and run *Build Only* again.

## How it works

`src/kh1debug.c`, about 380 lines:

- **Build check:** it recognises the build by the exe's time stamp and checks
  two code references before touching anything.
- **O key:** a worker thread polls the key every 15 ms. The party pointers
  and handles are read with the same arithmetic as the game.
- **One-shot:** a 15-byte jump hook on the game's damage function (Steam
  0x2bfa80, Epic 0x2bd8d0) runs the original. If the attacker's character id
  is 0 (Sora), it raises the result to the target's HP and re-applies the
  game's "cannot die" cap.
- **Tracer:** debug registers DR0-DR3 on the four party HP fields in every
  game thread, plus a vectored exception handler for the single-step traps.
  The worker re-arms threads every few seconds and whenever a party slot
  changes.
