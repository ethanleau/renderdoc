# Platform command wrapper

Use when a platform supports wrapping its per-game command and a bootstrapper/hub creates the renderer. Preserve the normal platform session and arguments while tracking the game chain from its start. This addresses timing and hub hook scope; it does not resolve graphics incompatibility or access restrictions.

## Construct and launch

1. Identify the renderer basename/full path and normal game command. Confirm the matching YeeCapture build supports `capture --capture-exe`. Reuse/create a [profile](profile-schema.md); wrapper launches are external, followed by `-VerifyProcessId` in either existing profile mode.
2. Save the exact original platform options in a per-game local checkpoint. Preserve existing arguments/wrapper semantics, avoid nesting the capture wrapper twice, and do not alter overlay settings unless the game's recipe requires it.
3. For Steam with otherwise empty options, substitute verified paths and target basename into:

   ```text
   "D:\renderdoc\x64\Release\yeecapturecmd.exe" capture --opt-hook-children --capture-exe=renderer.exe -w -c "C:\Users\user\Documents\YeeCapture\example-game" %command%
   ```

4. Apply through the supported platform interface, start normally and complete any hub/campaign transition. Expected chain: `platform → yeecapturecmd → game bootstrapper/hub → renderer`. The shared platform client is never the injection target.

Important command semantics:

- Keep Steam's `%command%`; do not add `--` before it because the current CLI treats that token as the executable. Other platforms need their own supported mechanism; do not assume this syntax works there.
- `--capture-exe` matches an exact case-insensitive basename, including `.exe`, not a path/list. Non-target descendants still load the DLL and process/loader hooks; only graphics scope is filtered. Verify the final PID by full path.
- Keep `-c` aligned with `profile.capture.template`. Put `--opt-*` switches on the actual wrapper command; verification does not apply `profile.capture.options` to the live process. `--capture-exe` is not a profile `capture.options` entry.
- `YEECAPTURE_CAPTURE_EXECUTABLE` propagates through inherited/custom child environments; no machine-wide variable is needed. Scope logs should distinguish `process-tracking-only` from `graphics-capture`.

## Verify the renderer

Select a live process by path and creation time. This example only verifies/connects; adjust the profile/repository paths:

```powershell
$repoRoot = 'D:\renderdoc'
$profilePath = Join-Path $env:LOCALAPPDATA 'YeeCapture\AttachProfiles\example-game.json'
$scripts = Join-Path $repoRoot '.agents\skills\attach-game\scripts'
. (Join-Path $scripts 'GameAttach.Common.ps1')
$profileInfo = Read-GameAttachProfile -ProfilePath $profilePath
if ([string]::IsNullOrWhiteSpace($profileInfo.Profile.target.expectedPath)) {
    throw 'Set target.expectedPath before selecting a captured process.'
}
$targets = @(Get-ProfileTargetProcesses -ProfileInfo $profileInfo)
if ($targets.Count -ne 1) { throw 'Select one renderer by path and launch history.' }
powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $scripts 'Attach-Game.ps1') -ProfilePath $profilePath -VerifyProcessId $targets[0].Id
if ($LASTEXITCODE -ne 0) { throw 'Attach readiness or stability validation failed.' }
$statePath = Join-Path (Get-AttachStateDirectory) ($profileInfo.Slug + '.json')
powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $scripts 'Capture-AttachedGame.ps1') -StatePath $statePath -PreflightOnly
if ($LASTEXITCODE -ne 0) { throw 'Target-control preflight failed.' }
```

Require `GAME_ATTACH_OK`, `GAME_CAPTURE_PREFLIGHT_OK` and a healthy game view before handing off manual F12. Do not run another injector against a renderer already loaded with the intended DLL. Use [troubleshooting](troubleshooting.md) if verification fails.

## Restore and record

Restore saved platform options once the game chain has started, unless the user wants them retained for repeat captures. This does not unload the DLL from the current renderer. Mark the checkpoint restored only after the platform confirms the original value.

Save the working command/profile and capture results in the game's recipe/local records. Reuse the procedure next time, then regenerate process-lifetime state. The [COD recipe](games/cod-sp26.md) is the verified Steam example.
