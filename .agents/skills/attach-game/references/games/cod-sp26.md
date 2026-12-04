# COD SP26 repeat attach

Use the [platform launch wrapper](../platform-launch-wrapper.md) with the parameters below. This recipe contains the COD-specific differences; no external historical report is required.

## Parameters and prerequisites

| Item | Value |
| --- | --- |
| Steam app | `1938090` |
| Normal launch / stop | `steam.exe steam://rungameid/1938090` / `steam.exe steam://stop/1938090` |
| Game chain | `bootstrapper.exe → cod.exe → sp26/sp26-cod.exe` |
| Renderer name / parent | `sp26-cod` / `cod` |
| Graphics scope | `--capture-exe=sp26-cod.exe` |
| Profile | `%LOCALAPPDATA%\YeeCapture\AttachProfiles\cod-sp26-launcher-child.json` |
| Attach state | `%LOCALAPPDATA%\Temp\YeeCapture\AttachGameEarly\cod-sp26-launcher-child.json` |
| Capture template | Existing profile's `capture.template`; on this machine, Documents\YeeCapture\cod-sp26-native |
| Verification | Attach timeout 300 seconds, stability 60 seconds, graphics-ready log required |

Reuse the existing profile's `repoRoot`, Steam path and `target.expectedPath`. The observed game location was `C:\Program Files (x86)\Steam\steamapps\common\Call of Duty HQ\sp26\sp26-cod.exe`; rediscover it if the installation moved. Do not reuse an old PID or target-control port.

Use the current `YeeCapture` branch's matching `x64/Release/yeecapturecmd.exe` and `yeecapture.dll`. The working build includes scoped child hooks, ordinary IAT selection by resolved address, and native parameter/error/SEH handling in the Windows/DXGI hooks. The committed replay-size guard rejects unsafe BLAS restoration. The October DXR recapture used an experimental AS metadata-order change that remains uncommitted because cross-queue ordering is unresolved; do not assume a fresh branch build reproduces that experiment or that scene replay is validated. Merely finding `--capture-exe` in an older executable's help does not prove that its DLL includes these fixes. Keep a working installed build unless a diagnosed failure requires rebuilding; do not switch to stock RenderDoc for this recipe.

If the local profile is missing, recreate it using `scripts/New-GameAttachProfile.ps1` and the values above: slug `cod-sp26-launcher-child`, mode `launcher-child`, launcher name `bootstrapper`, its full path under the game root, accepted target parent `cod`, rejected target parent `steam`, and the normal Steam launch/stop commands. Set the capture template explicitly if restoring the old filename prefix. The generated profile's required graphics-ready pattern and 60-second stability default are appropriate. No historical dump or PID is needed to recreate it.

## Repeat the working route

1. If a healthy captured campaign is already running, verify it and keep it. Otherwise save the exact current Steam launch options before applying the wrapper. Preserve existing game arguments; the previously observed empty options and enabled Overlay are history, not settings to force.
2. Construct the launch-options prefix from the profile, avoiding a hard-coded username. For otherwise empty Steam options:

   ```powershell
   $profilePath = Join-Path $env:LOCALAPPDATA 'YeeCapture\AttachProfiles\cod-sp26-launcher-child.json'
   $profile = Get-Content -LiteralPath $profilePath -Raw | ConvertFrom-Json
   $command = Join-Path $profile.repoRoot 'x64\Release\yeecapturecmd.exe'
   $launchOptions = '"{0}" capture --opt-hook-children --capture-exe=sp26-cod.exe -w -c "{1}" %command%' -f $command, $profile.capture.template
   $launchOptions
   ```

   Apply the resulting single line in Steam app `1938090`'s launch options. Keep `%command%`; do not insert `--` before it. This wraps the game's command, not the shared Steam process.
3. Start COD normally through Steam. HQ may create the campaign with `+preload` before it renders. Select “开始游戏” → “剧情战役”; this activates D3D12 in the campaign. Use app automation where functional; merely highlighting the button does not complete the transition.
4. Use the wrapper workflow's verification block with this profile: select the live campaign by full path, run `Attach-Game.ps1 -VerifyProcessId <current PID>`, then `Capture-AttachedGame.ps1 -StatePath <this game's state> -PreflightOnly`. Do not omit `-VerifyProcessId`: the plain command would restart/inject instead of verifying the loaded DLL.
5. Require `GAME_ATTACH_OK`, `GAME_CAPTURE_PREFLIGHT_OK`, and a healthy campaign view without a crash dialog. Leave it running for manual `F12` capture unless the user asks for an automatic frame. Report the output directory from the actual profile.
6. Restore the original Steam launch options after the game chain has started, unless the user wants to retain them for repeat captures. This does not unload YeeCapture from the current campaign; keep the original-options checkpoint until restoration is confirmed.

## Validation limits

Native campaign RDC writing and a fresh attach/preflight were verified on 2026-10-18; the user also confirmed manual recapture. Capture/replay compatibility is a separate result and must be checked for a new build or scene when requested. If a captured process remains alive behind a DirectX crash dialog, do not report it as ready for manual capture.

On a repeat failure, preserve the game's report and capture log and use [troubleshooting](../troubleshooting.md). Do not routinely repeat prior administrator/direct-attach attempts or make COD's compatibility changes mandatory for other games.
