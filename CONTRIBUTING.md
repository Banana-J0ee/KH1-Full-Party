# Contributing to KH1 Full Party

Thanks for helping! The mod is plain C, and most of the work is research
into how the game decides who is in the party.

## Start here

1. **Read [docs/TECHNICAL-GUIDE.md](docs/TECHNICAL-GUIDE.md).** It covers how
   the code works and everything learned about the game so far.
2. **Set up with [docs/AI-WORKFLOW-GUIDE.md](docs/AI-WORKFLOW-GUIDE.md).** It
   lists the tools and the exact compiler, and gives step-by-step commands
   (Linux or Windows with WSL). It also explains how to hand the work to an
   AI assistant so it follows the same process.
3. **Pick something from [docs/OPEN-TASKS.md](docs/OPEN-TASKS.md)**, or an
   open issue.

## The short version of the rules

- **Branches:** make changes on `main` (Steam) first, then port to `epic`
  (Epic Games Store) by merging and regenerating `src/addrmap.c`. If you
  can't do the Epic port, say so in the pull request.
- **Patches:** every patch checks the bytes it replaces, and a failed install
  must leave the game unmodified.
- **Room-script fixes:** match one exact instruction pattern, and are counted
  over every room before they ship. Never change a script native's answer
  globally.
- **Cutscenes:** stay as they are unless that's the point of the change.
- **Testing:** say what you tested in game and what you didn't. Run the
  offline harness for both builds.
- **Game files:** never commit game files, executables or extracted data.
- **Test-only code** (like the KH1-Debug DLL) lives in `tools/debug/`, not in
  the mod's `src/`.

The pull request template has the full checklist. Bug reports: use the bug
report template and attach `kh1party_log.txt`.

## Licence

By contributing you agree that your contribution is released under the
[MIT licence](LICENSE) of this repository.
