# Diagnose the failed stage

Use the game's current process/log and first failing API or error, rather than a historical PID or the last incidental log line.

| Evidence | Next investigation |
| --- | --- |
| Wrong/short-lived process | Observe the actual launch chain, path and parent; distinguish update/bootstrap instances from the renderer. |
| No capture DLL in the selected renderer | Check launch command, child ancestry and relaunches. Access denial is a separate constraint, not evidence that faster polling will help. |
| DLL loaded, graphics not ready | Complete any normal hub/campaign transition, then inspect API creation. A preloaded child can legitimately wait. |
| Graphics ready, target-control unavailable | Inspect ports `38920`–`38927` and owning PIDs. Child helpers can exhaust them; do not stop unrelated processes. |
| Hook receives implausible arguments or fails before native validation | Compare native/wrapped calls and the dump call site. Check resolved IAT address versus declared name/signature, output prewrites, error-state changes and exception cleanup. COD demonstrated these failure modes; they are not universal diagnoses. |
| Ready game later errors/crashes | Preserve the game report and first failing API/HRESULT. Investigate interface wrapping, resource lifetime or graphics compatibility; one unchanged retry is enough to establish reproducibility. |
| RDC saves but replay fails | Verify capture/replay build compatibility and captured data separately. After a capture-side fix, restart with the new DLL and record a new RDC. |

For suspected invalid graphics calls, a bounded run with `--opt-api-validation --opt-api-validation-unmute` may help if the matching debug layer is available. Collect D3D12 output as well as `RDOC` messages and restore ordinary options afterwards. Do not mask errors or claim that rejecting unsafe replay repaired an old capture.

Before changing compatibility code, save the relevant source diff and matching DLL/PDB with the failure log/report in a local diagnostic directory. Keep chronological experiments there. Update the game recipe only with a reusable procedure, prerequisite, limitation or validated result.

If injection is blocked by game protection, report that boundary. Do not automatically elevate, enable Global Hook or change security/anti-cheat settings. A new trial should test a concrete supported route or diagnosed compatibility fix.
