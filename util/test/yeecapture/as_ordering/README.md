# D3D12 AS metadata ordering regression

Requires Windows x64, a DXR-capable GPU/driver, Visual Studio with a current Windows SDK, CMake,
Python 3, and matching YeeCapture DLL/CLI/UI binaries. This is a standalone integration test; it
does not launch a game. Outputs go under the ignored `util/test/artifacts` directory by default.

From the repository root:

```powershell
cmake -S util/test/yeecapture/as_ordering -B util/test/artifacts/as-ordering/build -A x64
cmake --build util/test/artifacts/as-ordering/build --config Release
python util/test/yeecapture/as_ordering/run.py --probe util/test/artifacts/as-ordering/build/Release/as_ordering.exe
```

Use `--bin-dir` for another matching YeeCapture build, `--output` for a new results directory, and
`--cases reverse release` to select cases. Existing output directories are rejected to preserve
earlier evidence. Every subprocess has a timeout; each GPU completion wait in the probe is bounded.

| Case | Coverage |
| --- | --- |
| `reuse`, `fresh` | Reused or first-time source address followed by COMPACT |
| `chain` | COMPACT → CLONE followed by another source build |
| `active` | Build during an active capture |
| `reverse`, `forward` | Consumer submitted before/after the producer; CPU gate prevents early GPU completion |
| `transitive` | Producer → relay → consumer dependency across three queues |
| `rewind` | Rewind CPU and queue-signalled fences before waiting on a new value |
| `reset` | Reset the submitted consumer list with a new allocator before GPU completion |
| `release` | Release command lists and the source buffer after GPU completion but before metadata is drained |
| `abandon` | Reset a recorded AS build that was never submitted |
| `end-frame` | End capture without a preceding CPU completion wait |

Each case captures native GPU work, reads its actual AS size, reopens the RDC through the matching
YeeCapture replay library, reruns the final size query, and **asserts equality**. No driver-specific
size is hardcoded. Missing/ambiguous readback resources, failed capture/replay, an AS scheduling
error, or a missing `queue-dependencies-v1` marker fail the test. Reports retain the DLL SHA-256,
native/replay results, RDC, and logs.

The reverse-submission case reproduced the old CPU-registration-order defect: native 2,560 bytes
versus a 70,016-byte reconstruction on the test GPU, rejected by the existing replay-size guard.
That size pair is historical evidence, not the test's expected constant. These tests validate AS
metadata and lifecycle behavior; they do not certify COD scene replay or repair existing captures.
