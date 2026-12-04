# Game attach profile

Profiles are JSON files. Create the initial file with `New-GameAttachProfile.ps1`; edit only the fields needed after observing a real launch.

```json
{
  "profileVersion": 1,
  "slug": "example-game",
  "displayName": "Example Game",
  "mode": "direct",
  "repoRoot": "D:\\renderdoc",
  "target": {
    "processName": "example",
    "expectedPath": "C:\\Games\\Example\\example.exe"
  },
  "launch": {
    "filePath": "C:\\Program Files (x86)\\Steam\\steam.exe",
    "arguments": "-applaunch 123456",
    "workingDirectory": ""
  },
  "stop": {
    "filePath": "C:\\Program Files (x86)\\Steam\\steam.exe",
    "arguments": "steam://stop/123456",
    "graceSeconds": 15,
    "forceAfterGrace": false
  },
  "selection": {
    "launcherProcessName": "",
    "launcherExpectedPath": "",
    "launcherAcceptParentNames": [],
    "launcherParentMinimumAgeSeconds": 0,
    "acceptParentNames": [],
    "rejectParentNames": ["steam"],
    "stableMilliseconds": 1000
  },
  "capture": {
    "template": "C:\\Users\\user\\Documents\\YeeCapture\\example-game",
    "options": [],
    "attachTimeoutSeconds": 45,
    "postAttachStabilitySeconds": 60,
    "requireReadyLog": true,
    "readyLogPatterns": [
      "Adding (D3D11|D3D12|Vulkan|OpenGL) frame capturer"
    ]
  }
}
```

## Selection

- Process names omit `.exe`.
- `expectedPath` should be set when multiple installed copies exist. Empty means any path with the matching process name.
- Stop/restart operations require `expectedPath` whenever an existing same-named process is present. Only processes whose executable path matches it are affected; same-named processes at other paths are left alone.
- `acceptParentNames`: when non-empty, direct mode selects a candidate immediately only if its parent is listed. This is the preferred deterministic rule.
- `rejectParentNames`: candidates with these parents are ignored even if they survive the fallback interval.
- `stableMilliseconds`: fallback used only when `acceptParentNames` is empty.
- `launcherProcessName`: required only for `launcher-child`; it must name a dedicated per-game launcher.
- `launcherExpectedPath` and `launcherAcceptParentNames`: optional filters applied to both existing and newly observed dedicated launchers, independently of target selection. Use them when an intermediate launcher relaunches through the platform client.
- `launcherParentMinimumAgeSeconds`: optional minimum parent age **when the dedicated launcher was created**. Default 0 disables this filter. This can distinguish a persistent platform client from a newly spawned relay with the same executable name; the platform client must already be running long enough. It never authorizes injecting into the platform client.

## Capture verification

- `options` accepts YeeCapture CLI capture options beginning with `--opt-`.
- `requireReadyLog` defaults to true in both injection modes. Set it false only when child injection demonstrably shares a launcher log or when validating injection into a non-graphics test process.
- `readyLogPatterns` are regular expressions; any one match satisfies graphics readiness.
- Stability is checked after module/readiness verification and after confirming that target control is listening on RenderDoc's reserved `38920`-`38927` range.

Successful attach state uses schema version 2 and records the process start time, executable path, loaded capture DLL path, and target-control ID. Capture refuses an older or stale state and requires a new attach instead of trusting a reused PID.

## Externally wrapped platform launch

The [platform launch wrapper route](platform-launch-wrapper.md) uses this same schema; `mode` still accepts only `direct` or `launcher-child`. After the wrapper has loaded YeeCapture into the renderer, pass `-VerifyProcessId` to verify it without executing the profile's stop/launch/inject flow. Verification checks target name/path, capture DLL, listener, readiness and stability; it does not apply launcher-selection filters or modify capture options in that process.

Keep `target.expectedPath` explicit and `capture.template` aligned with the wrapper's `-c` argument. Supply capture options on the actual wrapper command, including `--opt-hook-children` and `--capture-exe=renderer.exe`; `capture.options` accepts only `--opt-*` and is not an automatic settings source for external launch. Store the wrapper command and original platform options/restoration status in the per-game runbook/checkpoint, not in invented schema fields. Use the per-game state file for preflight rather than relying on `Latest.json`.

## Failure boundary

This profile describes how to reach the correct process. It must not contain instructions for bypassing DRM or anti-cheat. Keep game-specific prerequisites in that game's recipe and compatibility code in the appropriate source patch, not in this generic schema. Dedicated helpers such as AFOP retain their own state format.
