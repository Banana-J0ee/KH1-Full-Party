# Debug tools

Tools for testing and diagnosing KH1 Full Party in the running game. They are
separate from the mod and are never part of its release zips.

| Folder | What |
|---|---|
| [`kh1-debug/`](kh1-debug/README.md) | **KH1 Debug**, a testing DLL: O key drops the party to 1 HP / 0 MP, Sora one-hit kills, and an optional HP tracer that logs which game code heals or hurts each party slot. |

The mod itself also has a built-in debug mode: detailed logging plus live
commands such as `warp`, `setparty` and memory reads. See "Turning on
debugging" in [docs/AI-WORKFLOW-GUIDE.md](../../docs/AI-WORKFLOW-GUIDE.md).
