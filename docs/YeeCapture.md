# YeeCapture 本地改动与升级维护

本文记录 `ethanleau/renderdoc` 中 YeeCapture 自定义分支相对官方 RenderDoc 的功能差异、兼容性策略、诊断标记、验证结果和升级流程。各章节相互独立，可按任务需要读取。

## 当前功能差异

当前 `YeeCapture` 分支相对于干净的 `v1.x` 基线包含以下功能：

1. 增加 YeeCapture Windows 品牌化构建目标和集中构建配置。
2. 增加 YeeCapture OpenGL 支持。
3. 使用挂起进程和 `SetThreadContext` 完成注入，并通过 `ShellExecuteExW` hook 跟踪启动的子进程（例如 HTGame）。
4. 增加 FidelityFX/FSR3 兼容路径：
   - 扫描 delay-IAT，使延迟加载的图形 API 也能被发现；
   - 监视晚加载的 `amd_fidelityfx_dx12.dll`；
   - 仅在 `ffxCreateContext` 的 15 字节入口机器码完全匹配时安装 x64 inline hook；
   - 将 Frame Generation queue 临时解包，并将 FFX 返回的 swapchain 重新包装为 RenderDoc swapchain；
   - 为 FFX 返回的借用式 swapchain 保留兼容引用，避免调用方释放后继续使用造成崩溃。
5. hook NVIDIA Streamline 的 `sl.interposer.dll` D3D12/DXGI 导出，使通过 interposer 创建的 device 和 factory 仍进入 RenderDoc 包装路径。
6. 对普通 FidelityFX D3D12 backend context 保持 wrapped device，避免 native device 与 wrapped resources 混用导致 NVIDIA 用户态驱动崩溃。
7. 允许 Streamline 启动阶段所需的只读 NVAPI GPU/驱动发现查询，并记录每个 NVAPI ID 的首个路由结果；未开放全部 vendor extension。
8. 增加 `yeecapturecmd targetcapture`，并提供统一的 `attach-game` skill，以游戏参考路由到可配置的通用 helper 或 AFOP 专用脚本，不再依赖 `analysis` 下的临时工具。
9. 增加 `ID3D12Device15` 的接口包装和六类 `TryCreate*` 描述符创建路径，保留驱动 HRESULT，并复用已有描述符捕获/回放记录。
10. DXGI factory hook 保留原生参数异常来源，并在 SEH 退出时清理递归标记，避免调用方捕获异常后后续合法 factory 创建跳过包装。
11. Windows `LoadLibraryExA/W` hook 对空文件名或非空保留 `hFile` 参数先调用原生函数，保留参数校验顺序；避免宽字符路径预检查把原生参数错误变成访问异常。
12. Windows 进程创建 hook 不预写调用方的 `PROCESS_INFORMATION`，NULL 输出指针交给原生 API 校验；保留原生错误码，仅在创建成功后恢复子线程，SEH 退出时清理递归标记。
13. Windows `GetProcAddress` hook 在内部模块查询后恢复调用方原有错误码再调用原生 API，并保留其返回后的错误状态，避免无条件清零线程错误码。
14. Windows 普通 IAT hook 以槽中已解析的函数地址选择 hook，导入名称仅用于区分实际地址相同的别名；支持名称表缺失/错位以及运行时重绑，不再因前一个槽已安装 hook 就跳过后续槽。诊断标记为 `IAT binding mismatch`。
15. Windows `yeecapturecmd capture --capture-exe=<exe basename>` 可只在指定进程注册图形 hooks，其他进程仅注册 Win32 子进程跟踪 hooks；该选择通过捕获进程环境继承，默认关闭。
16. D3D12 回放在复制可能超出记录范围的 BLAS 前查询真实尺寸，拒绝越界恢复并输出 `D3D12_AS_REPLAY_SIZE policy=validate-before-copy-v1`。
17. D3D12 AS 捕获元数据遵循同队列顺序及跨队列 Wait/Signal 依赖，延后解析 COMPACT 源输入，持有回调所需资源，并在截帧边界检查剩余回调。诊断标记为 `D3D12_AS_ORDER policy=queue-dependencies-v1`。

## 当前提交记录

下表记录功能提交；纯文档修订未列入。`YeeCapture` 经过 rebase 后提交哈希会改变，应按提交主题重新核对并更新本表。

| 提交 | 主题 | 主要范围 |
| --- | --- | --- |
| `06f1b5840` | `feat: add YeeCapture Windows capture build` | Windows 品牌化目标、输出名、资源、打包和安装配置 |
| `27aba241f` | `feat: add YeeCapture OpenGL support` | OpenGL hook、driver/replay 和 Windows/Linux 平台适配 |
| `559f72383` | `Add suspended injection and ShellExecute child capture` | 早期注入和 launcher child 跟踪 |
| `c6c9f5aec` | `Support FidelityFX frame generation capture` | FFX context hook、queue/swapchain 包装和生命周期兼容 |
| `40eacff51` | `Support NVIDIA Streamline interposer hooks` | `sl.interposer.dll` 的 D3D12/DXGI 导出 hook |
| `e0ca749df` | `Fix FidelityFX DX12 backend device wrapping` | wrapped backend device 策略和 `FFX_DX12_POLICY` 日志 |
| `2545a1463` | `Add NVIDIA discovery compatibility and diagnostics` | 只读 NVAPI discovery 白名单、`NVAPI_QUERY` 和私有 D3D12 interface 日志 |
| `ac7b6290a` | `Add early game attach and target capture tools` | 正式 target-control capture 命令及两个 early-attach skills |
| 按主题定位 | `Fix D3D12 Device15 wrapping for CONTROL Resonant` | Device15 ABI、接口身份与 TryCreate 描述符包装；启动抓帧和回放验证 |
| 按主题定位 | `Preserve native Windows and DXGI hook behavior` | 原生参数与输出语义、错误码、SEH 后递归状态清理 |
| 按主题定位 | `Resolve Windows IAT hooks by bound function address` | 实际 IAT 地址选路、别名、缺失名称表与运行时重绑 |
| 按主题定位 | `Scope graphics capture to a selected executable` | capture-exe 参数、进程跟踪模式与 ANSI/Unicode 子环境继承 |
| 按主题定位 | `Validate rebuilt BLAS size before replay copy` | 独立重建缓存、current-size 读回及越界复制前失败 |
| 按主题定位 | `Unify game attachment workflows and recipes` | attach-game 统一入口、游戏配方、launcher 筛选和既有 PID 验证 |
| 按主题定位 | `Order D3D12 AS metadata by queue dependencies` | AS build/copy 顺序、CPU/GPU fence 依赖、回调生命周期及自动捕获回放回归 |

## 兼容性策略与诊断

### FidelityFX D3D12 device policy

普通 FFX backend descriptor 中的 D3D12 device 必须保持 wrapped，使 FidelityFX 收到的 device 与游戏传入的 wrapped resources 属于同一对象体系。只有 Frame Generation swapchain descriptor 的 queue 会在调用期间解包，返回的 swapchain 随后重新包装。

日志使用带版本的标记：

```text
FFX_DX12_POLICY policy=keep-wrapped-v1 ...
FFX_DX12_POLICY result=success|failure ...
```

如果该策略引起新的兼容问题，日志中的 `descriptors`、`backendAction`、`queueAction`、返回码和恢复后的指针可以确认是否经过这条路径。不要在没有同时核对 resource 包装状态的情况下恢复“始终把 backend device 解包”为 native device 的行为。

### NVIDIA discovery policy

Streamline 启动阶段使用的一组 GPU、驱动、显示器和时钟只读查询直接转发给 NVIDIA driver。这些函数不接收 D3D object，因此可以在不开放全部 NVAPI vendor extension 的情况下使用。其他 NVAPI 查询仍按原有 wrapped、vendor-enabled 或 blocked 策略处理。

每个 ID 的第一次查询会记录：

```text
NVAPI_QUERY id=0x........ name=... route=wrapped|whitelist|vendor-enabled|blocked|driver-missing
```

Streamline 观察到的私有 D3D12 device interface `10b90151-4435-4004-9fad-19361488899a` 仍按普通未知 interface 语义转发给真实 device，只额外记录一次 HRESULT。真实 driver 返回 `E_NOINTERFACE` 是允许结果，不能单独作为 attach 失败条件。

### D3D12 Device15 接口边界

`ID3D12Device15` 的 IID 为 `76cff76f-1e9b-4450-8cdc-34f1af788e5b`（见 [DirectX-Headers](https://github.com/microsoft/DirectX-Headers/blob/main/include/directx/d3d12.h)）。bundled SDK 更新前使用 `d3d12_device15.h` 补齐 ABI 声明。device 创建、QueryInterface、DXGI device 查询必须返回 wrapped Device15，不能透传 native device。

诊断标记为 `D3D12_DEVICE_INTERFACE policy=wrapped-v1 interface=ID3D12Device15 result=S_OK`。CBV、SRV、UAV、RTV、DSV、Sampler2 的 `TryCreate*` 调用先解包 resource/descriptor，再调用真实 Device15；失败直接返回 HRESULT，不更新捕获元数据，成功复用现有描述符记录和 replay chunks。Trim notification 直接转发，flag-free `CreateQueryHeap1` 复用已有 query heap 包装；CPU-resolve query heaps、CPU `ResolveQueryData` 和 sampler feedback 仍明确返回 `E_NOTIMPL`，未实现这些能力的捕获支持。

2026-09-24，CONTROL Resonant 的 DbgView 输出显示 NRI 选择 Device15，随后崩溃栈为 `NRI → WrappedID3D12CommandQueue::Signal → D3D12Core`，`Unwrap(pFence)` 后传入无效 fence 地址。验证发现仅拒绝 Device15 也不可行：该游戏附带的 NRI 虽然报告回退到 Device14，仍调用 vtable `+0x2b8`（Device15 的 `TryCreateConstantBufferView`），误入 `SetObjectAnnotation`，返回值 2 被当作成功 HRESULT，而 CBV 实际未创建。因此必须包装实际 Device15 接口，不能将“进程存活 + target-control 可连接”等同于正确捕获。

### D3D12 光追 AS 回放尺寸校验

回放先在独立缓存中重建 BLAS。当 prebuild 上界大于记录的 AS 范围时，先查询真实 current size，再决定是否 CLONE 到原有子分配位置。超出范围返回 `APIReplayFailed` 和具体 ResourceId/尺寸，不继续覆盖相邻 AS。诊断标记为 `D3D12_AS_REPLAY_SIZE policy=validate-before-copy-v1`。此校验用于阻止错误恢复，不能修复旧 RDC 中已经错配的几何输入；也不能用扩大目标空间或跳过 TLAS 构建声称恢复了原始画面。

捕获端将 build/COMPACT/CLONE 元数据延后到对应 GPU 提交完成后处理。各队列保持内部顺序，Wait 依赖 Signal 之前的元数据完成；独立队列可继续推进。CPU Signal 只满足已有等待，不把历史最大 fence 值当成新等待的完成条件。COMPACT 在依赖已发布后解析源输入；命令列表 Reset/释放不会丢失已提交回调，未提交回调取消时释放输入，设备销毁前清理剩余持有资源。

2026-12-05 双队列复现确认旧实验的全局 CPU 注册顺序不正确：先提交等待/复制的消费者，再提交 build/signal 的生产者，原生 AS 为 2,560 bytes，旧捕获重建为 70,016 bytes。现改为按队列依赖处理，截帧开始/结束在 GPU 同步后检查元数据是否完成；回调失败或依赖未完成会使捕获失败。日志中的 `D3D12_AS_ORDER policy=queue-dependencies-v1 result=...` 用于定位失败。测试入口见 [AS 时序回归](../util/test/yeecapture/as_ordering/README.md)。这项修复不恢复旧 RDC 的错误输入，也不单独证明 COD 关卡兼容性。

### Target-control capture 与 game attach

正式命令为：

```text
yeecapturecmd targetcapture --target=<ID> [--frame=<N>] [--timeout=<seconds>] [--connect-only]
```

- 默认立即触发一帧，并等待 `NewCapture` 消息；默认超时 120 秒。
- `--frame` 在指定 frame 排队截帧。
- `--connect-only` 只验证 target-control 连接，不截帧。
- 连接失败返回 2；断开或等待超时返回 3。

`.agents/skills/attach-game` 是统一入口：先查 `references/games/index.md`，仅加载对应游戏参考。AFOP 使用 `scripts/afop` 下的专用脚本选择 Ubisoft 启动的真实进程，保留其 FidelityFX/NVIDIA 兼容要求和独立 state；其他游戏可使用通用 profile helper 或平台命令包装路线。游戏差异不提升为通用设置。

泛化 profile 的 dedicated launcher 可用 `launcherExpectedPath`、`launcherAcceptParentNames` 和 `launcherParentMinimumAgeSeconds` 筛选；父进程年龄按 launcher 创建时计算，用于区分常驻平台客户端与短暂中转进程。`-VerifyProcessId <PID>` 可验证已经由正常启动流程加载 capture DLL 的目标，复用 DLL、端口、graphics-ready 和稳定性检查，保存相同 capture state，不重启或再次注入。错误 PID 必须被拒绝。

需要只捕获某个后代进程时，可在 Windows `capture` 命令配合 `--opt-hook-children --capture-exe=target.exe` 使用。名称按不区分大小写的完整 basename 匹配，不接受路径或列表；`YEECAPTURE_CAPTURE_EXECUTABLE` 仅设置到启动的捕获进程环境，并通过 ANSI/Unicode 子进程环境块继续传递。日志标记为 `YeeCapture capture scope v1`，区分 `process-tracking-only` 与 `graphics-capture`；非目标进程不注册图形或 Winsock hook，也不执行图形 hook 的 options/remove 回调，保留 loader 和进程创建跟踪。目标控制仍使用 YeeCapture 自身的 WSAStartup，正常配对的应用 WSAStartup/WSACleanup 不会撤销该引用。该选项不修改进程权限或游戏保护设置。

2026-10-18，skill 统一命名为 `attach-game`；early injection 是可选策略，名称不再限制为早期注入。共享流程、schema、排错说明与 `references/games` 案例分层维护，游戏首次成功或方法变化后更新对应参考及索引。原 AFOP 专用脚本只迁移目录，通用入口脚本改名为 `Attach-Game.ps1`；既有本地 profile、state 路径和标记保留。

COD 使用 [platform launch wrapper 路线](../.agents/skills/attach-game/references/platform-launch-wrapper.md)：保留平台原游戏命令，从游戏启动链入口跟踪子进程，仅对渲染 exe 启用图形 hooks，再用 `-VerifyProcessId` 和指定 state 的 preflight 验证。此路线不是新增 profile mode，也不向共享平台客户端注入。具体参数见 [COD 参考](../.agents/skills/attach-game/references/games/cod-sp26.md)；AFOP 差异见 [AFOP 参考](../.agents/skills/attach-game/references/games/afop.md)。skill 分别记录 attach、原生 RDC 写盘、回放验证结果，手动截帧请求只做连接检查并确认游戏未停在错误窗口。

## 已验证行为

2026-12-05 AS 时序回归：x64 Release DLL/CLI 构建通过，本机使用完整 LTCG 避开增量链接的调试信息损坏；旧错误捕获仍以尺寸不匹配返回 1。12 组真实 DXR 捕获/回放覆盖源地址复用、首次 build、COMPACT→CLONE、帧内 build、双队列正反提交、三队列传递、CPU/GPU fence 回退、提交后 Reset、GPU 完成后释放命令列表/源资源、取消未提交 build，以及截帧结束前不做 CPU 等待。测试逐项断言原生与回放的实际 AS 尺寸相等，并检查时序日志；在本机均为 2,560 bytes。没有重新启动 COD 或验证其新关卡 RDC。

2026-12-04 分批提交验证：排除三处未提交的捕获端 AS 时序修改后，独立 x64 Release DLL/CLI 构建通过；三种捕获范围下的原生 API 对照、四组 IAT 调用及包装检查通过，非法 capture-exe 路径返回 1。错误 AS 捕获因 70,016/2,560-byte 尺寸差异被拒绝，合法 AS 捕获单次回放返回 0。此次没有重新运行真实游戏附加或跨队列 AS 捕获。

COD SP26 历史已验证战役附加与原生 RDC 写盘；捕获后持续稳定性、新关卡回放仍未结案。AS 跨队列元数据修复已通过独立回归，仍需按具体游戏场景验收。日常操作见 [COD 配方](../.agents/skills/attach-game/references/games/cod-sp26.md)。

2026-12-04 skill 整理静态检查：七个 PowerShell 脚本解析通过；AFOP 两个专用脚本与迁移前内容一致。此次目录整理未重新运行游戏 attach/capture/replay。

2026-10-18 回放尺寸保护历史验证：含该保护的实验构建重放旧 COD frame17467 时，对 ResourceId::159435 的 445,056/286,080-byte 尺寸差异返回 APIReplayFailed；该次没有再次 device lost。此结果仅证明拒绝错误恢复，不表示修好了旧 RDC 或捕获端时序。

2026-10-17 捕获范围历史验证：x64 Release DLL/CLI 构建通过；六组子进程 scope 回归覆盖默认/目标/非目标模式、大小写及环境继承，非法 basename 被拒绝。非目标不拦截 Winsock，目标控制保留自身的配对 WSA 引用。

2026-10-17 IAT 历史验证：normal/swapped/no-lookup/rebound 四组独立真实调用与对象包装对照通过。诊断标记 `IAT binding mismatch` 记录声明名称、实际地址及选中的 hook；名称不能覆盖已绑定函数的身份。

2026-10-17 Windows/DXGI hooks 历史验证：x64 Release 构建通过；13 组进程创建失败/NULL 输出对照、LoadLibraryEx 参数对照、GetProcAddress 错误状态及 DXGI 异常后再次创建对照通过。仅这些 API 对照不代表 COD 后续 IAT 错绑或完整关卡兼容性已经解决。

HTGame 使用 `r.FidelityFX.FSR3.UseRHI:1` 和 `FSR3SwapchainProvider` 时，能够成功创建 FSR3 context、调用 `ResizeBuffers/Present`，并避免此前的 swapchain use-after-free 崩溃。

FFX hook 对未知 SDK 入口会自动停用，不应对不匹配的函数序言进行 patch。升级 FidelityFX SDK 后如果出现入口不匹配日志，应重新确认函数序言和 descriptor 布局，而不是直接去掉保护。

2026-08-24 对最近三个提交完成了以下提交前验证：

- x64 Release `renderdoccmd.vcxproj` 构建成功，生成 `x64/Release/yeecapturecmd.exe`；
- `targetcapture` 已注册到命令列表，无效目标连接返回 2，互斥参数被拒绝；
- 两个 skill 的 PowerShell 脚本均通过语法解析，skill metadata/frontmatter 检查通过；
- AFOP `-PreflightOnly` 通过；当时 AFOP 未运行，因此没有在该次提交前验证中触发真实帧捕获。

2026-09-24 CONTROL Resonant Device15 兼容验证：

- x64 Release `yeecapture.dll` 构建成功。增量 LTCG 曾报 `LNK1103`，清理 `x64/Release/obj/renderdoc/yeecapture.iobj` 和 `.ipdb` 后完整链接通过；未修改全局工具链配置。
- 使用游戏的 Agility SDK 619 做 native/wrapped 对照冒烟测试：Device15 的 IUnknown 身份一致，六类 TryCreate 描述符、flag-free query heap、queue/fence signal + event wait 均通过；非法 CBV 在两条路径都返回 `0x80070057`。包装后的 Device15 vtable slot 87 确认位于 `yeecapture.dll`。
- Steam app `3669870` early attach 返回 `GAME_ATTACH_OK`，60 秒稳定性检查通过。DbgView 显示 NRI 使用 wrapped Device15，未再出现原始 Signal 崩溃或 CBV 错误槽位调用。
- 成功抓取 `control-resonant_frame16875.rdc`（61,674,601 bytes），缩略图为游戏的光敏警告/Enter 继续页面；`yeecapturecmd replay --loops=1` 返回 0。已验证该启动画面的捕获和回放，未验证完整关卡、光追或帧生成。
- 诊断输出保存在 `%LOCALAPPDATA%/Temp/YeeCapture/ControlResonantDiag`。Windows 窗口截图工具曾返回桌面壁纸，实际 RDC 缩略图和捕获结果证实游戏正在出帧；不能据该窗口截图判定游戏挂起。

## 分支结构

建议保持以下结构：

```text
v1.x       只包含官方 RenderDoc 代码
YeeCapture 基于 v1.x 的本地 YeeCapture 改动
```

`origin` 指向 `https://github.com/ethanleau/renderdoc`，建议另外添加官方远程仓库：

```powershell
git remote add upstream https://github.com/baldurk/renderdoc.git
git fetch upstream
```

## 后续同步官方升级

先更新干净的基础分支：

```powershell
git fetch upstream
git switch v1.x
git merge --ff-only upstream/v1.x
git push origin v1.x
```

然后把本地改动重放到新的官方基础上：

```powershell
git switch YeeCapture
git rebase v1.x
```

解决冲突并完成编译、HTGame 启动和 FSR3 `ResizeBuffers/Present` 验证后，再更新远程 YeeCapture 分支：

```powershell
git push --force-with-lease origin YeeCapture
```

`YeeCapture` 使用 rebase 后需要强制更新远程，因此应使用 `--force-with-lease`，不要使用无保护的 `--force`。每次验证通过后建议创建一个带版本号的 tag，方便回退到已知可用版本。

## 提交和验证建议

- 保持“一个功能一个提交”，不要把官方同步和本地功能修改混在同一个提交中。
- 任何改变 YeeCapture 行为、兼容路径、日志标记或维护流程的提交，都应同步更新本文的功能总览、提交记录或验证记录。
- 修改 hook 或 ABI 相关代码后，至少重新编译 `yeecapture.dll`，并检查对应的版本化诊断日志。
- 修改 `renderdoccmd` 后，至少重新编译 x64 Release 命令行目标，并验证成功路径或明确的失败返回码。
- 如果 `amd_fidelityfx_dx12.dll` 更新，重点检查入口机器码、FFX descriptor type、queue/device 包装策略和 swapchain 生命周期。
- 不要提交构建输出、捕获文件、临时日志或只由换行符造成的无意义文件变化。
