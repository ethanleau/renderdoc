# Game capture recipes

Read only the matching recipe. These files record reusable per-game differences; shared launch, verification and troubleshooting mechanics stay in the parent references and scripts.

| Game / aliases | Route | Recipe | Evidence boundary |
| --- | --- | --- | --- |
| Avatar: Frontiers of Pandora / AFOP / 阿凡达 | Dedicated Steam → Ubisoft process-selection helper | [afop.md](afop.md) | D3D12 readiness and stability checks; this reorganization did not run a new capture/replay test |
| Call of Duty campaign / COD SP26 / `sp26-cod.exe` | Steam command wrapper with graphics restricted to the campaign | [cod-sp26.md](cod-sp26.md) | Native RDC and manual recapture verified 2026-10-18; new scene replay is a separate check |

## Maintain one recipe per game

After first successful preparation or a meaningful method change, create/update `references/games/<game>.md` and this table. Reuse the existing file across sessions. Record confirmed differences and useful failed-route conclusions, not every diagnostic attempt. Mark a proposed or unverified route explicitly instead of indexing it as working.

Each recipe should answer:

- **Identity and route:** platform/app ID, actual renderer and parent chain, normal launch entry, chosen shared workflow or dedicated helper.
- **Prerequisites:** required YeeCapture capabilities and game-specific settings, with the reason they are needed.
- **Repeat steps:** commands/profile values, any hub transition, expected success markers, and manual versus requested automatic capture.
- **State and cleanup:** local profile/state/output locations, how to recreate missing configuration, and any platform settings to restore.
- **Validation and limits:** date/build when known; distinguish attach, native RDC writing and replay; record scene coverage and unresolved failures without inventing missing evidence.

Use runtime discovery/profile values for machine paths and never save a historical PID/port as a reusable parameter. Keep screenshots, dumps, binaries and chronological investigation logs outside the skill. A recipe must be usable without reading an external historical report.

Add a game-specific script only when the shared scripts cannot express its demonstrated requirements. Put it under `scripts/<game>/` and link it from that recipe. When several recipes share a technique, promote that technique to a shared reference/helper and keep only the per-game parameters here.
