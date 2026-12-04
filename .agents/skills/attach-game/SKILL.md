---
name: attach-game
description: Prepare Windows games for native RDC capture with this repository's custom YeeCapture. Launch or reuse the real rendering process, choose early injection or a platform command wrapper, and verify readiness. Includes reusable COD SP26 and Avatar Frontiers of Pandora recipes. Use for game attach/hook and manual frame-capture preparation, not capture analysis or protection bypass.
---

# Attach YeeCapture to a game

Use the current matching YeeCapture DLL/CLI. Preserve the user's capture intent: attach-only or manual capture ends with a healthy game ready for F12; trigger a frame only when requested.

## Reuse a known game method

Read the [game index](references/games/index.md), then only the matching recipe. It owns game-specific prerequisites, scripts and verification markers. AFOP uses its dedicated helpers; COD uses the platform wrapper. Reuse a healthy captured process when its identity and connection can be verified.

## Choose a route for a new game

Identify the renderer's full path, normal platform command, parent chain and any hub transition. Create a local profile with `scripts/New-GameAttachProfile.ps1`; read the [schema](references/profile-schema.md) when configuring it.

| Situation | Route |
| --- | --- |
| Renderer is selectable before graphics initialization | `direct`: `scripts/Attach-Game.ps1 -ProfilePath <profile>` |
| A dedicated game launcher can be hooked before creating the renderer | Same helper with profile mode `launcher-child` |
| A short-lived launcher defeats later attach, or graphics hooks disrupt the hub, and the platform supports wrapping its game command | [Platform command wrapper](references/platform-launch-wrapper.md), then `Attach-Game.ps1 -VerifyProcessId <PID>` |

Early injection is one strategy, not the whole workflow. A preloaded child may not initialize graphics until a menu transition. The wrapper route uses existing profile modes; it is not a new JSON mode.

If observation requires a restart, `Observe-GameLaunch.ps1 -ProfilePath <profile> -StopAfterObserve` records matching processes and parents without injecting. It also stops/relaunches the target; do not use it as a passive observer of a game the user wants to keep running. Never hook a shared platform client such as Steam or Ubisoft Connect as the dedicated launcher. Do not automatically elevate, enable Global Hook or change protection/security settings.

## Verify and hand off

Follow the recipe's success marker; generic profiles require `GAME_ATTACH_OK` (expected DLL, listener, graphics-ready log and stability interval). For a renderer already loaded by a capture launch, use `-VerifyProcessId` to avoid restarting or injecting again. Also check for a healthy game view: a crash handler can keep an unusable process alive.

For generic profiles, verify the connection without capturing:

```powershell
$statePath = Join-Path $env:LOCALAPPDATA 'Temp\YeeCapture\AttachGameEarly\example-game.json'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "D:\renderdoc\.agents\skills\attach-game\scripts\Capture-AttachedGame.ps1" -StatePath $statePath -PreflightOnly
```

Substitute the real repository path and game slug. Use that game's state, not global `Latest.json`; AFOP has its own helper/state format. The attach script's `-PreflightOnly` checks prerequisites, whereas the capture script's switch checks the live target-control protocol.

Report **ready**, **native RDC saved**, and **replay verified** separately, with evidence appropriate to each. On failure read [troubleshooting](references/troubleshooting.md) rather than repeating unchanged launch timing experiments.

## Retain the reusable result

After a first success or changed method, update one recipe and its row in the [game index](references/games/index.md), following its recording fields. Keep only game-specific differences, build prerequisites and validation limits there. Local profiles hold machine paths; attach state belongs to one process lifetime; long logs/dumps and historical investigations stay outside the skill.
