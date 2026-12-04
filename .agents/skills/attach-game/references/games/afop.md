# Avatar: Frontiers of Pandora

## Route and prerequisites

- Steam app `2840770`, renderer `afop.exe`. Steam first creates a bootstrap lasting roughly half a second; the real game is subsequently launched by `UbisoftGameLauncher`.
- Use the [dedicated attach helper](../../scripts/afop/Attach-AFOP.ps1). It selects the real process immediately by parent before D3D12/Streamline initialization, with a lifetime fallback. Do not replace it with a generic process watcher or apply COD's Steam wrapper by analogy.
- Use this repository's matching x64 Release YeeCapture DLL/CLI. AFOP needs the FidelityFX policy that keeps ordinary backend contexts on the wrapped D3D12 device; mixing a native device with wrapped resources caused a NVIDIA driver crash.
- Steam Overlay must be disabled **for AFOP** because it conflicts with its capture hooks. The helper checks the setting and fails if unmet; do not make this a default for other games.

## Repeat attachment

Use an already healthy captured instance when it can be verified; otherwise tell the user that this helper restarts AFOP before running it. Its default maximum is two clean launch attempts.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "D:\renderdoc\.agents\skills\attach-game\scripts\afop\Attach-AFOP.ps1"
```

Adjust `-RepoRoot` if the repository moved. `-PreflightOnly` checks prerequisites only; it does not attach or verify an existing target-control connection.

Require `AFOP_ATTACH_OK`, the logged `New D3D12 device created` and `Adding D3D12 frame capturer` markers, 60-second stability, and a healthy game view. NVIDIA private-interface queries returning `E_NOINTERFACE` are diagnostic, not attach failures. State is saved in `%LOCALAPPDATA%\Temp\YeeCapture\AFOPAttachState.json`; capture template defaults to Documents\YeeCapture\afop.

For a live-connection check, use `yeecapturecmd targetcapture --target=<current ID> --connect-only` only after checking that the state belongs to the current AFOP process/log. This dedicated state format does not contain the generic helper's process-start-time/path identity fields, so an old JSON file alone is insufficient. The generic profile/state helpers do not apply to this recipe.

Leave the game running for manual `F12`. Only when the user requests an automatic frame, run the [capture helper](../../scripts/afop/Capture-AFOP.ps1):

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "D:\renderdoc\.agents\skills\attach-game\scripts\afop\Capture-AFOP.ps1"
```

Captures can be several gigabytes. The helper reports the saved RDC path through YeeCapture's native target-control command.

## Validation and failure notes

This is the existing AFOP operational route; the 2026-10-18 skill consolidation moved its scripts without changing their behavior or running another game capture. Do not infer full scene/replay validation from the readiness checks.

- Logs should eventually include `FFX_DX12_POLICY policy=keep-wrapped-v1` and `FFX_DX12_POLICY result=success`. AFOP may initialize that context after the attach timeout, so these are diagnostic rather than immediate success requirements. If still absent at the menu, check/rebuild the matching x64 Release DLL before retrying.
- If both clean attempts fail, preserve the last error and log and investigate compatibility. Suspended child injection previously reproduced the old crash; Global Hook or repeatedly loading earlier does not fix an incompatible device policy.
- The attach helper checks rather than modifies Overlay. Preserve the working AFOP setting; no generic Steam-wrapper option needs restoration for this route.
