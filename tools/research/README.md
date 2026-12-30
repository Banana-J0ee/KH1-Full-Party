# Research tools

Small Python 3 tools (standard library only) for reading KH1 game data. Used to
find and verify every room-script fix in the mod. See
[docs/AI-WORKFLOW-GUIDE.md](../../docs/AI-WORKFLOW-GUIDE.md) for how they fit
into the workflow.

| File | What it does |
|---|---|
| `extract.py` + `names.txt` | Extracts files by name from your own game's `Image/en/kh1_first.hed/.pkg` ... `kh1_fifth` archives. |
| `ard.py` | Reads a room file: its sets and actor tables. `python3 ard.py al13.ard` lists every actor with its id, character and name. |
| `kgr.py` | Reads room scripts (KGR blocks) into threads, segments and instructions, with a disassembler. |
| `scan_native.py` | Lists every call to one script native across all rooms, with the surrounding instructions. |
| `make_test_inputs.py` | Builds `vectors.bin` and `threads.bin` for the offline tests in `tests/`. |

## Typical use

```sh
# 1. extract the rooms (.ard) and cutscene data (.evm) from your own install
python3 tools/research/extract.py "/path/to/KINGDOM HEARTS HD 1.5+2.5 ReMIX/Image/en" ~/kh1work/kh1data/out .ard,.evm

# 2. look around
python3 tools/research/ard.py ~/kh1work/kh1data/out/pc13.ard | less
python3 tools/research/kgr.py ~/kh1work/kh1data/out/pc13.ard | less
python3 tools/research/scan_native.py ~/kh1work/kh1data/out 281 --rooms al

# 3. offline pattern tests
python3 tools/research/make_test_inputs.py ~/kh1work/kh1data/out ~/kh1work
cd tests
gcc -O1 -w -I shim -include shim/windows.h -o /tmp/trinity_test trinity_test.c && /tmp/trinity_test ~/kh1work/vectors.bin
gcc -O1 -w -I shim -include shim/windows.h -o /tmp/heal_test heal_test.c && /tmp/heal_test ~/kh1work/threads.bin
```

Expected test output with the current code: `native 281 calls 1808,
recognised as the Trinity check 606`, and `threads 41381, attach blocks 268`
with helper-flag blocks for char 5 (26) and char 9 (21).

## Rules

- Extract only from a copy of the game you own. **Never commit extracted
  files or executables.** Keep them in a workspace outside the repo, such as
  `~/kh1work` (`work/` inside the repo is git-ignored too).
- `extract.py` and `names.txt` re-implement the KH1 PC archive format as
  documented and implemented by the OpenKH project
  (<https://github.com/OpenKH/OpenKh>): the header layout, asset encryption
  and compression, and the list of known file names. See `NOTICE`.
