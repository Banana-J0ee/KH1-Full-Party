# KH1 Full Party: AI Workflow Guide

How the mod was researched, built and tested with an AI assistant, and how
you can set up your own AI (any model, any tool) to work the same way, so
contributors' work fits together.

Read together with the [Technical Guide](TECHNICAL-GUIDE.md) (the code and
everything known about the game). That document is the shared memory of the project: give it
to your AI at the start of every session, and update it when you learn
something new.

---

## 1. The workflow in one picture

```
 ┌───────────── research ─────────────┐   ┌──── build ────┐   ┌──── test ─────┐
 │ disassembly (objdump) + grep        │   │ edit src/*.c   │   │ human plays   │
 │ room scripts (ard/kgr parsers)      │ → │ build.sh       │ → │ the game      │
 │ small Python scans, game-wide counts│   │ offline harness│   │ AI reads logs │
 └─────────────────────────────────────┘   └───────────────┘   └───────────────┘
          ↑                                                            │
          └────────── diagnostics (debug log, tracer) if it failed ────┘
 then: port to epic → harness on Epic → commit → package
```

Division of labour that worked:

- **The AI:** reads disassembly and game data, forms a hypothesis, proves it
  offline (byte checks, game-wide pattern counts), writes the code, builds,
  runs the harness, installs the DLL, and reads the logs.
- **The human:** plays the game for the actual test, reports what happened,
  and decides on trade-offs (for example "don't touch cutscenes").

The AI never claims a fix works in game until the human has seen it work.
Two of the 1.0.3 fixes needed two or three rounds. The logs or a tracer
showed why each try failed; nobody guessed.

---

## 2. What was used

Nothing exotic: no IDA, no Ghidra, no debugger attached to the game. All of
this runs on Linux (or WSL on Windows).

| Tool | Version / source | Used for |
|---|---|---|
| **llvm-mingw** | release **20250114**, `x86_64` **UCRT**, Ubuntu 20.04 build: <https://github.com/mstorsjo/llvm-mingw/releases> | the compiler: `x86_64-w64-mingw32-clang` builds `kh1party.dll` |
| **gcc** | any recent (system package) | the offline test harness and pattern tests (Linux-native) |
| **GNU binutils objdump** | any recent | `objdump -d -M intel --no-show-raw-insn exe > exe.asm`: the full disassembly, searched with grep and Python |
| **python3** | 3.8+ | the room-file and script parsers, game-wide scans, the Epic address generator |
| **git**, **gh** (optional) | any | branches `main` / `epic`, commits, pushes |
| OpenKH Mod Manager + Panacea | current release | loads the DLL in the game (on the Windows PC) |
| A text editor / the AI's file tools | | everything else |

Copies of the game executable are needed for research and the harness: the
Steam `KINGDOM HEARTS FINAL MIX.exe` and, for the Epic port, the Epic one.
Each contributor uses **their own copy**. Never commit or share game files.

The original sessions ran in a Linux sandbox with a bridge to the owner's
Windows PC. The bridge was used to read logs, copy the built DLL into the
OpenKH folders, and read game files. If your AI runs directly on the Windows
PC (WSL, Git Bash, or a Windows agent), you don't need a bridge.

---

## 3. One-time setup

Run these, or ask your AI to run them. Paths are examples.

```sh
# 1. the repo
git clone https://github.com/Banana-J0ee/KH1-Full-Party.git
cd KH1-Full-Party
git fetch origin epic:epic

# 2. the compiler (Linux x86_64; on Windows use the matching -ucrt-x86_64.zip)
mkdir -p ~/tc && cd ~/tc
curl -LO https://github.com/mstorsjo/llvm-mingw/releases/download/20250114/llvm-mingw-20250114-ucrt-ubuntu-20.04-x86_64.tar.xz
tar xf llvm-mingw-20250114-ucrt-ubuntu-20.04-x86_64.tar.xz
export CC=~/tc/llvm-mingw-20250114-ucrt-ubuntu-20.04-x86_64/bin/x86_64-w64-mingw32-clang
cd -

# 3. system tools
sudo apt install gcc binutils python3 git        # or your distro's equivalent

# 4. a research workspace OUTSIDE the repo
mkdir -p ~/kh1work/exe ~/kh1work/notes ~/kh1work/kh1data
cp "/path/to/Steam/KINGDOM HEARTS FINAL MIX.exe" ~/kh1work/exe/steam.exe
cp "/path/to/Epic/KINGDOM HEARTS FINAL MIX.exe"  ~/kh1work/exe/epic.exe   # if you have it
objdump -d -M intel --no-show-raw-insn ~/kh1work/exe/steam.exe > ~/kh1work/exe/steam.asm
objdump -d -M intel --no-show-raw-insn ~/kh1work/exe/epic.exe  > ~/kh1work/exe/epic.asm

# 5. check everything works
./build.sh                                              # -> build/kh1party.dll
cd tests && gcc -O1 -w -I shim -include shim/windows.h -o /tmp/harness harness.c \
   $(ls ../src/*.c | grep -v -e dllmain.c -e debug.c) && /tmp/harness ~/kh1work/exe/steam.exe
# expect: RESULT install=1 errors=0 ...
```

### 3.1 Game data (room scripts)

Most party logic is in the room scripts (`*.ard`). Extract them from your own
game install with the repo's extractor. It follows OpenKH's format for the
KH1 PC archives.

```sh
python3 tools/research/extract.py "/path/to/KINGDOM HEARTS HD 1.5+2.5 ReMIX/Image/en" \
        ~/kh1work/kh1data/out .ard,.evm
```

The archives are `Image/en/kh1_first.hed/.pkg` ... `kh1_fifth` (Steam and
Epic alike). You get 235 `<world><NN>.ard` room files plus `*.evm` cutscene
data. OpenKH's own tools can extract them too.

### 3.2 Research tools

Everything is in [`tools/research/`](../tools/research/README.md), standard
library Python only:

| Tool | Use |
|---|---|
| `ard.py` | Room sets and actor tables. |
| `kgr.py` | Script threads plus a disassembler. |
| `scan_native.py` | Every call to one native, with context. |
| `make_test_inputs.py` | Builds `vectors.bin` / `threads.bin` for the offline pattern tests. |

```sh
python3 tools/research/make_test_inputs.py ~/kh1work/kh1data/out ~/kh1work
cd tests
gcc -O1 -w -I shim -include shim/windows.h -o /tmp/trinity_test trinity_test.c && /tmp/trinity_test ~/kh1work/vectors.bin
gcc -O1 -w -I shim -include shim/windows.h -o /tmp/heal_test heal_test.c && /tmp/heal_test ~/kh1work/threads.bin
# expected: "... recognised as the Trinity check 606" and "threads 41381, attach blocks 268"
```

### 3.3 On Windows (WSL)

Most players are on Windows. The tools all run inside **WSL** (Windows
Subsystem for Linux), and the game stays on Windows.

1. **Install WSL:** in PowerShell, run `wsl --install`, reboot, and open
   "Ubuntu" from the Start menu.
2. **Run the setup:** in Ubuntu, run everything in section 3 as written. The
   llvm-mingw *Ubuntu* build is the right one inside WSL.
3. **Find your files:** Windows drives appear under `/mnt/c/...`. For example,
   copy the exe from
   `/mnt/c/Program Files (x86)/Steam/steamapps/common/KINGDOM HEARTS -HD 1.5+2.5 ReMIX-/KINGDOM HEARTS FINAL MIX.exe`.
   Use your real path; quote paths with spaces.
4. **Install a build:** copy `build/kh1party.dll` to the OpenKH folders on
   Windows, e.g. `/mnt/c/.../openkh/mods/kh1/<ModFolder>/dll/` and
   `/mnt/c/.../openkh/mod/kh1/dll/`.
5. **Optional:** clone the repo inside the WSL home folder (`~`), not under
   `/mnt/c`, so builds are fast. Git and line endings then behave too.

Without WSL, the DLL can also be built with the Windows llvm-mingw zip
(`llvm-mingw-20250114-ucrt-x86_64.zip`) from Git Bash. The offline harness
needs a Linux gcc, though, so WSL is the easier path.

---

## 4. Telling your AI what it can do

Different setups have different tools. Tell your AI which situation it's in
(paste the matching block into your first message), so it doesn't stall or
pretend.

**A. Agent with a shell and file access** (Claude Code, OpenAI Codex CLI,
Gemini CLI, Aider, Cursor/Windsurf agents, Cline, ...):

> You can run shell commands and edit files. Repo at `<path>`, research
> workspace at `~/kh1work` (exe, asm, kh1data/out, notes). Compiler: `$CC`
> (llvm-mingw 20250114 UCRT). Do the full loop yourself: research, edit,
> build, run the harness. Then tell me exactly what to test in game.

**B. Agent with a shell but not on the gaming PC** (cloud sandbox, remote
box):

> Same as A, but the game runs on my Windows PC. When you need a log or need
> to install the DLL, tell me exactly which file to copy where (or use the
> bridge tool if you have one). Check file hashes (`md5sum`) after every copy.

**C. Chat-only model** (no tools):

> You can't run anything. Give me one command or script at a time, small
> enough to paste, and I'll paste back the output. Ask for the minimum output
> (grep, head, counts), never a whole file.

**For everyone, also paste:** the Technical Guide, the task, and the rules in
section 7.

### 4.1 A starter brief (copy, fill in, paste)

```text
Project: KH1 Full Party mod for KINGDOM HEARTS FINAL MIX (PC). It's a C DLL
loaded by OpenKH Panacea that spawns the reserve party member as a 4th fighter.
Repo: <path or URL>  Branches: main (Steam), epic (Epic Games Store port).
Read first: the attached Technical Guide (code, addresses, script VM, findings).

My setup: <A / B / C from the AI Workflow Guide, section 4>.
Tools: python3, gcc, objdump, git, llvm-mingw 20250114 UCRT at $CC.
Workspace: ~/kh1work/exe/{steam,epic}.{exe,asm}, ~/kh1work/kh1data/out/*.ard
Research tools: tools/research/ (ard.py, kgr.py, scan_native.py, make_test_inputs.py)

Task: <describe the bug or feature, with where it happens in game, who was in
which slot, what you expected, what happened>.

Rules:
- Research first, with evidence (addresses, instruction listings, game-wide
  counts). Say what is verified vs. inferred.
- No changes until I approve the plan. <or: build it>
- Don't change cutscene behaviour unless I ask.
- Every patch checks its expected bytes. Script fixes match one exact
  instruction pattern; count matches over all rooms before shipping.
- Build with build.sh, run the harness (errors=0). For Epic: merge main into
  epic, run tools/epic_map/run.sh, run the Epic harness (unmapped=0).
- Tell me exactly what to test in game. Don't call it fixed until I confirm.
- Commit messages explain the cause, the evidence and what was verified.
```

---

## 5. The loop in detail

### 5.1 Research a behaviour

1. **Pin down the observation.** Which world and room, who is in slots 1/2/3,
   what was expected, and what happened. Room codes are `<world><room+1>`
   (Technical Guide section 7.2).
2. **Decide where the logic lives.** Party presence checks are almost always
   in the room scripts (native 281). Mechanics (damage, HP, AI, HUD) are in
   the exe.
3. **Exe research.** Grep the disassembly for the address or constant, then
   read the function.

   ```sh
   grep -n "0x142868ba0" steam.asm | head                    # who reads the save pointer
   l=$(grep -n "^ *1402bfa80:" steam.asm | cut -d: -f1); sed -n "$l,$((l+80))p" steam.asm
   ```

   - **Callers:** grep `call   0x1402bfa80`.
   - **Function start:** walk back to the `int3` padding.
   - **Indirect calls:** many calls go through tables. If a function has no
     direct caller, search the exe bytes for its address as data.
   - **Native numbers:** read the native table at 0x4fa870 to map native
     number ↔ function.
4. **Script research.** Parse every KGR block of every room and look for the
   pattern.

   ```python
   import glob, os, sys
   sys.path.insert(0, 'tools/research')
   from ard import load
   from kgr import parse_kgr, dis
   for f in sorted(glob.glob(os.path.expanduser('~/kh1work/kh1data/out/*.ard'))):
       b, offs = load(f); p = b.find(b'KGR')
       while p >= 0:
           try: threads, _ = parse_kgr(b, p)
           except Exception: threads = []
           for t, th in enumerate(threads):
               ins = th['ins']                       # list of (operand, opcode)
               for k, (x, op) in enumerate(ins):
                   if op == 24 and x == 281:         # native 281
                       ...                           # look at ins[k-6:k+20]
           p = b.find(b'KGR', p + 3)
   ```

   - **Scan whole files:** search every `KGR` in the decompressed file. Don't
     rely only on the program tables; that misses blocks.
   - **De-duplicate:** many sets contain identical copies of a script.
     Dedupe by the segment's code before counting.
   - **Read it:** disassemble the interesting thread with `dis(th)` and read
     it like assembly. Segments 0, 1, 2-10 and 11+ have different roles
     (Technical Guide 8.2).
5. **Classify, don't assume.** For each match, ask what consumes the result:
   an attach (native 10), a flag, a reaction command (454), a heal (571), a
   message (353)... The fix depends on the consumer.
6. **Write down what you learned** (in your notes, and in the Technical Guide
   when it's solid).

### 5.2 Design the fix

- **Prefer the narrowest hook:**
  1. Wrap a script native in the native table and change its answer only in
     one recognised instruction pattern.
  2. If needed, add a room check (world/room variables).
  3. Exe-level hooks (`hook_fn` / `hook_ctx`) only for engine behaviour.
- **Think about side effects in cutscenes.** If a fix would let scripts
  control the 4th member, decide with the human whether that's acceptable.
- **Prove it offline before building:**
  - Count pattern matches game-wide with a second, looser independent scan.
    The numbers must agree, and the rooms must be the ones you expect.
  - Add the matcher to a `tests/*_test.c` that runs over a dump of all
    threads.

### 5.3 Build and verify offline

```sh
./build.sh                       # warnings matter; fix them
cd tests && gcc ... harness.c ... && /tmp/harness ~/kh1work/exe/steam.exe   # errors=0
gcc ... trinity_test.c / heal_test.c ...                                    # pattern tests
```

### 5.4 Install and test in game

- **Back up your saves before testing.** Copy the KH1 save folder somewhere
  safe. It's `Documents\KINGDOM HEARTS HD 1.5+2.5 ReMIX\` or
  `Documents\My Games\KINGDOM HEARTS HD 1.5+2.5 ReMIX\`, depending on the
  store. Script fixes change
  what the game does, and a bad build can leave a save in an odd state.
- **Install:** copy `build/kh1party.dll` to **both**
  `openkh/mods/kh1/<ModFolder>/dll/` and `openkh/mod/kh1/dll/`.
  - If a copy fails, the game is running and has the DLL locked: close it
    first.
  - The Mod Manager rebuilds `mod/` from `mods/`, so `mods/` must always have
    the current build.
  - The folder name under `mods/kh1/` doesn't matter. An install folder still
    called `KH1-Full-Party-1.0.2` can hold a newer DLL. Check the version in
    the first line of `kh1party_log.txt`.
- **Verify the copy:** compare `md5sum` of the source and both copies. Some
  file-transfer tools silently change files: one upload tool injected
  metadata into anything that looked like a PNG. If hashes differ, do that
  step on the PC itself.
- **Write a precise test request:** exact party (who is in slot 1, 2 and 3),
  room, action and expected result. Use the KH1-Debug testing DLL in `tools/debug/` (O key = whole
  party to 1 HP / 0 MP; Sora one-hit kills) to reach after-fight logic
  quickly.
- **Read the logs yourself:** `openkh/mod/kh1/dll/kh1party_log.txt`. For
  detailed logs, turn on debug mode (section 5.6).

### 5.5 When it doesn't work: instrument, don't guess

- **Temporary logging:** add a debug build with a log line that records every
  value the fix looks at. Build it with `-DSOME_DIAG`, never commit it on.
  One run shows the false assumption.
- **Write-watch:** when you need to know *who* changes a value, put CPU debug
  registers on it (Technical Guide 11.2).
- After each failed round, explain to the human what the log showed and what
  was wrong. That trust matters.

### 5.6 Turning on debugging

The mod has a built-in debug mode, switched on by a file.

1. **Create an empty file named `kh1party_debug.txt`.** Put it in the
   **game folder**, next to `KINGDOM HEARTS FINAL MIX.exe`. The mod also
   accepts `openkh/mod/kh1/dll/`, but the Mod Manager clears that folder on
   every build, so a file there quietly disappears.
2. **Restart the game.** The file is only checked at start-up.
3. **Read the log:** `openkh/mod/kh1/dll/kh1party_log.txt`. It's rewritten at
   every start, so copy it before relaunching. With debug on, it records
   every `if (g_debug) logf_(...)` line in the source, for example:
   - `trinity: slot 1 reads as Donald (4th member)`
   - `scripted heal: thread 4 is the 4th member's (char 1), healed`
   - `helper gate: spot used with the helper (char 5) as 4th member`
   - `scene: extra member (char 1) hidden (...)`
4. **Live commands (optional).** While the game runs in debug mode, write
   commands into `kh1party_cmd.txt` in the **same folder as
   `kh1party_debug.txt`**. The mod
   picks the file up, renames it to `.run`, runs it and deletes it. Results
   go to the log. Examples:

   ```text
   ?party                  party list, slots, AI state
   r **2868ba0+48e 4       read the 4-byte party list from the save
   setparty 1 2 5          friends Donald, Goofy; reserve Aladdin
   warp 8 12               go to world 8 room 12 (al13, the Treasure Room)
   menufig 2025 78 80 14   tune the pause-menu figures live
   ```

   The full command list is at the top of `src/debug.c`. A plain address is
   an RVA in the **running** exe and is not translated. The examples above
   are Steam RVAs; on Epic, use the Epic RVA (from `epic.asm` or
   `src/addrmap.c`) or an absolute `xADDR`.
5. **Turn it off:** delete `kh1party_debug.txt` and restart. Leave it off for
   normal play and releases.

Other switches: `kh1party_off.txt` (same places) makes the mod do nothing,
which is handy to compare against the unmodded game.

**A temporary diagnostic build** is for when the normal debug lines don't
cover what you need. Add a log line under `#ifdef SOMETHING_DIAG`, build with
`-DSOMETHING_DIAG`, install it for one test, then rebuild normally. Never
commit it switched on.

**The KH1-Debug testing DLL** is in
[`tools/debug/kh1-debug/`](../tools/debug/kh1-debug/README.md).

- **What it does:** O key = whole party to 1 HP / 0 MP; Sora one-hit kills;
  and an optional **HP tracer** that logs which game code heals or hurts each
  party slot.
- **Build and install:** `./package.sh` there gives `dist/KH1-Debug.zip`.
  Install it with the Mod Manager next to KH1 Full Party, then Build.
- **Tracer:** create `kh1debug_trace.txt` next to the game exe and restart.
  Its README explains how to read the output.

### 5.7 Port to Epic

```sh
git checkout epic && git merge main          # resolve: keep -epic version strings, Epic mod.yml
tools/epic_map/run.sh ~/kh1work/exe/steam.exe ~/kh1work/exe/epic.exe
git diff src/addrmap.c                        # new ranges for the addresses you added
cd tests && gcc ... && /tmp/harness ~/kh1work/exe/epic.exe   # errors=0 unmapped=0
```

Spot-check new Epic addresses against `epic.asm`. The same instructions
should reference the translated address. For data, compare how a known Epic
function uses it.

### 5.8 Commit and release

- **Author** commits as yourself. Messages say: the cause, the evidence
  (addresses, counts, logs), what changed, and what was verified in game.
- **Commit email:** every commit's email is public. Use your GitHub private
  address (*Settings > Emails*, `ID+username@users.noreply.github.com`):
  `git config user.email "<that address>"`. Tell your AI to use it too.
- **Release** (maintainer):
  1. Bump `KH1PARTY_VERSION` (`src/kh1party.h`; on `epic` it ends in
     `-epic`), the version in `mod.yml`, and `CHANGELOG.md`, on both
     branches.
  2. Build the archives: `./package.sh` on `main` gives
     `dist/KH1-Full-Party.zip`; on `epic` it gives
     `dist/KH1-Full-Party-Epic.zip`.
  3. Publish both zips on the mod's Nexus Mods page, renamed
     `KH1-Full-Party-X.Y.Z-Steam.zip` and `KH1-Full-Party-X.Y.Z-Epic.zip`,
     with that version's changelog entry as the description. Releases are
     published there, not as GitHub releases. The Epic zip is built from the
     `epic` branch at the same version.
- **Work through pull requests.** Don't push to `main`/`epic` directly
  unless you're the maintainer.

---

## 6. Collaboration conventions

- **Branches:** `fix/<short-name>` or `feat/<short-name>` from `main`. The PR
  description says whether you already ported to `epic`, or asks the
  maintainer to.
- **Shared knowledge:** new verified facts go into the Technical Guide in the
  same PR (addresses, struct fields, script patterns, natives). Mark each one
  "verified" or "static".
- **Research scripts:** small reusable ones are welcome under
  `tools/research/` (standard library Python, with a usage line at the top). Game data and executables never go in
  the repo.
- **Test-only tools** go in `tools/debug/`, never in the mod's `src/` or its
  release zips.
- **Bug reports:** include game build (Steam/Epic), mod version,
  `kh1party_log.txt`, world/room, party slots, and what happened.

**PR checklist:**

- [ ] Change made on `main`; `build.sh` builds without warnings
- [ ] Steam harness: `errors=0`
- [ ] Pattern fixes: game-wide match count and room list in the PR
- [ ] Ported to `epic`; `addrmap.c` regenerated; Epic harness `errors=0 unmapped=0`
- [ ] Tested in game (say exactly what), or clearly marked untested
- [ ] CHANGELOG and, if needed, README limitations updated
- [ ] Technical Guide updated with anything new you learned

---

## 7. Rules for the AI (paste these)

1. Evidence before claims. Quote addresses, instructions and counts. Label
   facts "verified in game" or "static".
2. If the human says research only, make no changes.
3. Never weaken a safety check. Every patch verifies the bytes it replaces;
   a failed install rolls everything back.
4. Pattern-scope script fixes. Never change a native's answer globally.
5. Don't change cutscene behaviour unless asked.
6. Build, harness, then hand over a precise test. Don't call anything fixed
   before the human confirms in game.
7. When a test fails, instrument and read the logs. Don't stack guesses.
8. Keep the two branches in step: main first, then epic with a regenerated
   address map.
9. Don't commit game files, extracted data or executables. Keep test-only
   code in `tools/debug/`, out of the mod itself.
10. Keep answers to the human short and plain: what changed, what to test,
    what's still open.

---

## Appendix A/B: the parsers

`ard.py` (room files) and `kgr.py` (scripts) live in
[`tools/research/`](../tools/research/). Run `python3 tools/research/ard.py
ROOM.ard` for a room's sets and actors, and `python3 tools/research/kgr.py
ROOM.ard SET PROG` for one program's threads, disassembled. For a whole-room
scan, use `scan_native.py` or the loop in section 5.1. The scripts expect the
**decompressed** room files that `extract.py` produces.

## Appendix C: useful one-liners

```sh
# Native number -> function RVA (Steam)
python3 - <<'EOF'
import struct
d=open('steam.exe','rb').read(); pe=struct.unpack_from('<I',d,0x3c)[0]
n=struct.unpack_from('<H',d,pe+6)[0]; opt=struct.unpack_from('<H',d,pe+20)[0]
secs=[struct.unpack_from('<IIII',d,pe+24+opt+40*i+8) for i in range(n)]
off=lambda r:[ra+r-va for vs,va,rs,ra in secs if va<=r<va+vs][0]
for num in (10,126,281,455,571): print(num, hex(struct.unpack_from('<Q',d,off(0x4fa870)+num*8)[0]-0x140000000))
EOF

# All callers of a function
grep -n "call   0x1402a56f0" steam.asm

# Who reads/writes a global
grep -n "# 0x142d37280" steam.asm | head
```
