# Open tasks

Good places to start. Each task says what is already known; details and
addresses are in the [Technical Guide](TECHNICAL-GUIDE.md). Mark findings
"verified in game" or "static" when you report them.

## Research (find out what it does first)

- **Traverse Town tw10: Donald flag.**
  - The room keeps a "Donald is in friend slot 1 or 2" flag, like the helper
    gates. It feeds other script commands, not a reaction command.
  - Open question: is it a gameplay gate or just scene casting?
  - Start with `tools/research/scan_native.py <rooms> 281 --rooms tw10`.
- **Agrabah town al02 / al19: Aladdin checks.**
  - Some Aladdin-in-slot-1/2 checks show or hide a model, or wait.
  - Possibly the reported "Abu/Apu can't be used" problem.
  - Needs: where it happens in game, and what the player tried.
- **The other unclear slot checks.**
  - Section 9 of the Technical Guide lists the categories.
  - Anything that turns out to gate gameplay (a door, a command, a puzzle) is
    a fix candidate. Scene casting stays as it is.

## Fixes (cause known)

- **Tinker Bell style proximity heal.**
  - The loop around 0x39ab50 heals party slots 0-2 only.
  - Widen it to slot 3, or heal slot 3 alongside it. It was never widened.
- **Save-point heal sparkle** shows on two friends only. The heal itself
  already covers all four.
- **Scene take-out after reordering the party.**
  - `scene.c` finds "the extra member" by party-list position.
  - After reordering the party in the menu without leaving the room, the
    wrong character can be taken out of a scene.
  - Finding it by body slot would fix it.
- **Changing the reserve while the extra member isn't spawned** leaves the
  party at three until the next room change.
- **Spawn position:** the extra member always starts between the two friends.

## Wanted

- **Japanese Steam build:** confirmation that the mod works on it. The
  address search in `version.c` is meant to cover it, but it has never been
  tested.
- **Test reports:** reports from rooms the maintainers haven't tested. Use the
  bug report template.
