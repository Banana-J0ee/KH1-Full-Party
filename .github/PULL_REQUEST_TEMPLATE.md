## What and why

<!-- the cause, the evidence (addresses, counts, logs), the change -->

## Checklist

- [ ] Change made on `main`; `./build.sh` builds without warnings
- [ ] Steam harness: `RESULT install=1 errors=0`
- [ ] Script-pattern fixes: game-wide match count and room list below (`tools/research`, `tests/*_test.c`)
- [ ] Ported to `epic`: `tools/epic_map/run.sh` re-run, Epic harness `errors=0 unmapped=0` (or ask the maintainer to port)
- [ ] Tested in game: say exactly what (world/room, party slots, result), or mark **untested**
- [ ] `CHANGELOG.md` (and README limitations if they changed)
- [ ] `docs/TECHNICAL-GUIDE.md` updated with anything new learned
- [ ] No game files, executables or extracted data added; test-only code kept in `tools/debug/`

## Match counts / test output

```
```
