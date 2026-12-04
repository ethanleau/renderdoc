# COD SP26 原生 RDC attach 方案

日常操作以 skill 内的 [COD 简明步骤](../.agents/skills/attach-game/references/games/cod-sp26.md) 和 [平台命令包装路线](../.agents/skills/attach-game/references/platform-launch-wrapper.md) 为准。本文仅作历史诊断归档，保留兼容性证据和实验验证范围；skill 的正常 attach 流程不依赖本文。

记录日期：2026-10-17，回放诊断更新于 2026-10-18。分支：`YeeCapture`。已完成真实战役进程的 D3D12 attach 和原生 RDC 写盘。关卡帧回放已复现光追初始数据恢复失败；含捕获时序实验改动的构建通过单队列独立回归并重新 attach，用户确认可再次手动截帧，新关卡 RDC 的回放仍待验证。此前的运行中报错不能仅凭重新截帧成功宣称已彻底解决。

2026-12-04 提交边界：Windows/DXGI 兼容修复、目标进程筛选和 BLAS 回放尺寸保护已拆为独立提交。下文的 AS 时序“修复版”指 2026-10-18 的本地实验构建，捕获端三处改动仍未提交；已知 CPU 注册顺序不等于跨队列 Wait/Signal 决定的 GPU 顺序，必须补充反向提交双队列回归并修正后再提交。不能用历史单队列结果证明这一缺口已解决。

## 已确认结果

- 正常链路：`steam.exe → yeecapturecmd.exe → bootstrapper.exe → cod.exe → sp26/sp26-cod.exe`。HQ 会提前以 `+preload` 创建战役，切换到剧情战役后才初始化图形。
- 首次成功战役 PID 61040，target-control 38927；D3D12 ready、60 秒存活及协议 preflight 均通过。
- `C:\Users\yetsun\Documents\YeeCapture\cod-sp26-native_frame5395.rdc`，294,576,109 bytes，2026-10-17 23:22:08 写盘。捕获日志包含 `Finished capture`、`Written to disk` 和 target-control 收到文件的记录。
- 用户随后报告崩溃，23:24 查询时战役已退出。现有日志没有退出栈；不要把写盘成功等同于后续运行稳定，也不要把早期 IAT 崩溃直接套用于本次退出。
- 2026-10-18 00:06–00:09 使用 AS 时序修复版按相同 Steam 参数重新启动，战役 PID 5576 / target-control 38927 返回 `GAME_ATTACH_OK`，D3D12 ready、60 秒稳定性及 `GAME_CAPTURE_PREFLIGHT_OK` 均通过。游戏留在战役菜单，由用户手动 F12；本轮未自动截帧。证据在 `CodSp26Diag/manual-attach-as-fixed-20261018`，新关卡帧回放仍待验证。
- 用户随后确认可以重新截帧；本地已观察到 `cod-sp26-native_frame8314.rdc`，4,838,375,085 bytes，写盘时间 2026-10-18 00:11:16。此记录确认新捕获文件已产生，不代表已验证其回放或长时间运行稳定性。

## frame17467 回放 GPU hung 诊断与处理

目标为 `C:\Users\yetsun\Documents\YeeCapture\cod-sp26-native_frame17467.rdc`，5,018,491,861 bytes，2026-10-17 23:40:51 写盘。原文件保持不变。内嵌缩略图可读，帧数据解压大小 10,247,070,912 bytes，含 Agility SDK 619.2；本次使用 YeeCapture 1.46、RTX 4080 SUPER、驱动 617.14 回放。

- 原版在 `OpenCapture` 的 `ApplyInitialContents` 阶段复现 `DXGI_ERROR_DEVICE_HUNG`。DRED 的未完成列表包含光追 AS 重建，最后进度位于 TLAS 构建附近，无 page-fault 地址；日志的 event 100000 是加载期位置，不能当成实际 draw EID。
- RT auditing 发现 16 个 BLAS 重建后的 current size 超过记录范围。首个为 `ResourceId::159435`，记录 286,080 bytes，重建 445,056 bytes；随后恢复 `ResourceId::1100371` TLAS 时挂起。原逻辑直接 CLONE 回子分配地址，存在覆盖相邻 AS 的风险。
- 独立 `as_compaction_probe.cpp` 复现捕获端错误：先在同一源地址构建 1024 个三角形，再记录 1 个三角形的新 build 和 COMPACT；原生目标 current size 为 2,560 bytes，旧版生成的 RDC 回放却为 70,016 bytes。COMPACT 在录制时取到了旧源对象的 build inputs；提交回调的 immediate/pending 分离和 swap/pop 又破坏 build/copy 的依赖顺序。
- 修复将 build/copy 元数据统一按 fence 完成后的注册顺序处理，COMPACT 延后解析源，结束截帧前处理剩余回调。回放增加 BLAS 真实尺寸检查，超出记录范围时在 CLONE 前返回具体错误，标记 `D3D12_AS_REPLAY_SIZE policy=validate-before-copy-v1`。
- 2026-10-18 x64 Release DLL 构建通过。地址复用、COMPACT→CLONE→再次复用、首次 build→COMPACT、帧内 build 四组新捕获回放均得到 2,560 bytes；原 CONTROL Resonant 启动画面 RDC 回放通过，286 个 action。
- 使用修复版重放原始 frame17467，约 12 秒后明确返回 `APIReplayFailed`：`ResourceId::159435` 的 445,056/286,080 bytes 不匹配；未再出现该次 GPU device-lost 错误。这是安全拒绝恢复错误数据，不是恢复了原始画面。旧文件不能据此声明已无损修复，COD 新捕获仍待实机验证。

本轮证据和独立探针在 `D:\renderdoc\analysis\cod-sp26-replay`。修复前 DLL/PDB 位于 `evidence/before-fix`，既有 `20261017-native-rdc-baseline` 未覆盖。修复后 DLL SHA-256：`81DED2076DD78F65BE19BE9A9249C9ED488B313052B257967379F4D7A567BEBE`。

下一步验证新捕获文件时使用 `D:\renderdoc\x64\Release\qyeecapture.exe`。如果再次修改捕获端代码，需完全退出旧游戏进程，按下节 Steam 包装启动方案重新加载新的 `yeecapture.dll`，在同一场景手动 F12 获取另一份新 RDC。诊断时 Windows `.rdc` 默认关联的是 `C:\Program Files\RenderDoc\qrenderdoc.exe`，未修改该关联。不要只用新回放器反复打开旧文件，也不要把关闭光追后抓到的不同画面当成原帧修复结果。

## 重复启动步骤

已迁入 skill 内的 [COD 简明步骤](../.agents/skills/attach-game/references/games/cod-sp26.md)，包括参数、构建前提、profile 缺失时的重建方法、Steam 包装命令、菜单切换、验证与恢复。日常 attach 不再加载本历史文档。

## 必须保留的修复

- `win32_hook.cpp`：普通 IAT 按实际已绑定地址选择 hook。HQ 名称表声明 `GetProcAddress` 的槽位实际是 `GetProcessId`；SP 名称表声明 `CreateDXGIFactory2` 的槽位实际是两参数 `CreateDXGIFactory`。按名称直接替换会造成签名错配。处理无名称表、已挂 hook 和运行时重新绑定；保留原生 `GetProcAddress` 错误状态。
- `sys_win32_hooks.cpp`：不在原生参数校验前清零 `PROCESS_INFORMATION`，不伪造 NULL 输出；只在成功创建后恢复子线程，保留原生错误码，并在 SEH 退出时清理递归状态。旧预写曾将 HQ 线程跳板的 24 字节清零。
- `LoadLibraryExA/W`：空文件名或非空保留 `hFile` 先委托原生校验。DXGI factory：不预写输出，在异常路径恢复递归状态。
- `--capture-exe` 与子进程环境传递：非目标只保留进程/loader 跟踪，跳过图形及 Winsock hooks，战役启用完整捕获。

已通过 x64 Release 构建、13 组进程 API 参数对照、6 组子进程 scope 回归，以及 IAT normal/swapped/no-lookup/rebound 四组对照。无需重新尝试管理员权限或修改系统保护设置。

## 下一轮迭代入口

- 固定基线：`%LOCALAPPDATA%\YeeCapture\Diagnostics\CodSp26\20261017-native-rdc-baseline`。保存 DLL/CLI/PDB、SHA-256、Git 基点和未提交补丁、profile、成功状态、回归结果及本轮 DebugView 日志。不要覆盖这份基线。
- 原始完整诊断：`%LOCALAPPDATA%\Temp\YeeCapture\CodSp26Diag`。成功启动/切换/写盘在 `native-resolved-iat`；正常与旧崩溃完整转储在 `full-dump-session\Dumps`。
- 本机 profile 固定进程路径、父进程 `cod`、300 秒 attach 超时、60 秒稳定性和 graphics-ready 模式。最新 state 只对应当次进程；进程退出后必须重新验证生成 state。
- 后续应优先收集这次捕获后退出的异常模块、异常栈及游戏报告，判断是捕获后恢复、资源生命周期还是独立游戏退出。当前没有证据下结论。用户已要求后续手动截帧，自动化仅运行 `-PreflightOnly`。

## 2026-10-17 启动兼容性诊断时间线

以下从主维护文档迁入，保留当时的失败路径、证据位置和归因演进；早期未成功结论不代表最终结果。

- Steam app `1938090` 的实际启动链为 `steam.exe → bootstrapper.exe → cod.exe → sp26/sp26-cod.exe`；COD HQ 在“开始游戏”菜单阶段就以 `+preload` 参数创建战役进程。进入“剧情战役”后沿用同一战役 PID 并加载 D3D12。保留正常启动链，direct profile 按完整路径及父进程 `cod` 选择目标。
- Windows PowerShell 运行 attach helper 正确选中战役进程，但 `yeecapturecmd inject` 返回退出码 4。`--wait-for-exit` 保留的磁盘日志及 DebugView 5.02 Win32 输出均显示：远程内存分配和 `CreateToolhelp32Snapshot` 返回 `ERROR_ACCESS_DENIED (5)`；失败发生在加载捕获 DLL 之前。
- 通过 YeeCapture 自带 debugger-delay 在注入前暂停等待，只读检查其实际句柄表，然后在延迟结束前终止诊断辅助进程：申请权限为 `0x0010043A`，实际只有 `0x00101000`（`SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION`），缺失 `0x43A`（创建线程、VM operation/read/write、完整查询）。预加载阶段和战役已加载 D3D12 后的结果一致，已确认句柄权限被裁剪。
- 同一只读探针在内置 PowerShell 7 中也得到裁剪后的权限，在 Windows PowerShell 5.1 中则得到 `0x0010143A`。两种宿主和游戏均为 medium integrity、未提权；游戏报告 `PROTECTION_LEVEL_NONE`，DynamicCode/Signature mitigation flags 都为 0。这是按调用进程区分的访问限制，不能把 PowerShell 7 的空模块列表归为通用枚举 bug，也不能把 `OpenProcess` 返回非空当成权限完整。
- `atvi-randgrid_sr` 驱动正在运行，路径为 COD HQ 的 `Randgrid.sys`，签名验证通过且签名者为 Activision Publishing Inc。这是保护来源的关联证据；未取得内核回调归属或调用栈，不能仅据此断言具体过滤组件。未修改游戏保护或持久安全设置，未通过其他宿主执行注入。
- 用户要求验证管理员路径后，首次 UAC 请求被取消；18:21 和 18:24 经用户手动批准 UAC 后完成管理员实测。读取 YeeCapture 自身令牌，确认 `Elevated=1`、integrity RID `0x3000`，其目标句柄仍只有 `0x00101000`。补充探针确认默认启动组和显式启用调试权限组的 YeeCapture 令牌实际都为 `SeDebugPrivilegeEnabled=true`；这两组不是 enabled/disabled 对照，但足以确认已提权且调试权限已启用时仍缺失注入权限。只在诊断进程令牌中临时切换该权限，结束时恢复；未触发这些等待阶段诊断进程的 DLL 注入。
- 以管理员运行 DebugView 5.02，启用 kernel + Win32 输出并限时采集 40 秒，未获得能归因到保护回调的新增日志。检查 Steam build `25909941` 的 HQ/SP 顶层文本配置及公开官方资料，未找到已确认可用的开发/捕获入口；不代表穷尽了所有内部或厂商专用入口。管理员报告见 `admin-access-summary.json`，其中保存实际子进程令牌和句柄权限；内核采集结果见 `dbgview-admin-kernel*.log`。
- 未捕获时的战役切换日志显示 Steam API 初始化及 XeSS context 创建；战役窗口正常启动，`yeecapture.dll` 未加载，无 target-control listener。直接 attach 阻塞在进程访问阶段；后续正常 Steam 启动链实验已进入 HQ 的 hook 兼容性验证，尚未验证战役的 D3D12 包装。
- 后续源码复核：现有 `LaunchAndInjectIntoProcess` 和 child-process hook 都进入 `InjectIntoSuspendedProcess`，最终仍由 `InjectIntoProcessInternal` 按 PID 重新 `OpenProcess`；并未把 `CreateProcess` 返回的 `hProcess` 用作注入句柄。仅切换启动/附加按钮不能视为独立权限方案；没有据此修改代码规避游戏访问过滤，也没有验证 COD 的所有加载路径。
- Steam 安装脚本的更新阶段也运行 `bootstrapper.exe cod.exe +ogu_mode`，不能把第一个同名进程当作真实启动器。路径及常驻 Steam 父进程筛选能区分更新器；但后置注入仍可能晚于游戏子进程创建。使用 Steam 临时启动选项 `"D:\renderdoc\x64\Release\yeecapturecmd.exe" capture --opt-hook-children -w -c <capture-template> %command%` 后，正常启动链可将 YeeCapture 提前加载到 HQ。不要在 `%command%` 前加 `--`，当前 CLI 会将它当作待启动程序。
- 全图形 hook 模式的 HQ 首次崩溃位于 `CreateDXGIFactory2` 包装器预写无效输出指针。原生/包装独立测试证实原生也会对该指针引发异常，但旧包装器改变异常来源并残留 TLS 递归标记。删除预写、以 `__finally` 清理标记后，原生异常来源及后续合法 factory 包装恢复；HQ 仍在原生 DXGI 路径退出。临时关闭 Steam Overlay 后仍复现，不能据此认定 Overlay 是原因。
- 新增 `--capture-exe=sp26-cod.exe` 后，启动器和 HQ 日志明确为 `process-tracking-only`。独立父子进程测试通过：继承环境、自定义 Unicode/ANSI 环境、大小写匹配、非目标进程、默认全图形模式和非法 basename 拒绝。2026-10-17 21:27 的真实启动避开了前述 HQ 图形包装路径，但 HQ 在战役出现前再次崩溃；该测试仍未取得原生 RDC。
- 该次 dump 的 `yeecapture.dll+0x1DBC99` 解析为 `Hooked_LoadLibraryExW` 的 `wcschr` 调用，参数为文件名指针 `0x40`、`hFile=0x54`、flags=0。独立探针复现：原生 W 函数返回 NULL/错误 87，旧 hook 却在 VCRUNTIME 中产生访问异常。修复对 NULL 名称及非 NULL `hFile` 的原生委托；[Windows 文档](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw) 将 `hFile` 定义为必须为 NULL 的保留参数。该修复不吞掉原生异常、不伪造加载结果。
- `LoadLibraryExA/W` 修复后 x64 Release 构建通过，NULL 名称、非 NULL `hFile`、正常/缺失模块、API set、资源加载等独立对照及 capture-scope 回归测试通过。21:46 的 HQ 已越过旧 `wcschr` 崩溃，随后 WER 记录 `cod.exe+0xC87927E` 的 `0xC0000005`；异常栈没有可回溯的 YeeCapture frame，不能仅凭该偏移归因到游戏保护。转储及 CDB 输出在 `CodSp26Diag/loadlibrary-fixed-crash`，DebugView 输出在 `dbgview-loadlibrary-fixed-stdout.log`（该次 CLI 的 `--log` 文件为空，应检查 stdout）。
- 恢复空 Steam 启动选项的对照可完成内容更新和 HQ 自重启，并进入 `sp26-cod.exe`、加载 D3D12（`native-baseline-graphics.json`）。随后重新启用目标筛选捕获，21:57 再次在相同 `cod.exe+0xC87927E` 崩溃，仍未创建战役进程；证据保存在 `native-after-update`。两次最后 hook 日志均为 WINHTTP 的延迟 Winsock IAT 修改，这只构成待验证线索，不能单凭时间相邻断言因果。
- 进一步将非目标进程的 scope 限定为 loader/进程创建跟踪，去掉 Winsock hooks；x64 Release 构建及五组 scope 回归通过，确认非目标使用原生 Winsock、目标及默认模式仍使用包装 Winsock，配对 startup/cleanup 成功。22:01 实际测试不再修改 WINHTTP 的 Winsock IAT，HQ 仍以相同偏移及异常代码退出，说明该拦截不是此崩溃的必要条件；证据在 `native-without-winsock`。未获得战役的 capture-ready 状态或任何 COD 原生 RDC。最终恢复 Steam 空启动选项、Overlay 保持原来的开启状态，诊断辅助进程已退出。
- 后续已定位上述 `cod.exe+0xC87927E` 崩溃根因：Windows 的 `ntdll!Kernel32ThreadInitThunkFunction` 指向游戏跳板 `cod+0xC879270`。正常实例及磁盘文件在 `+0xC87927E` 保留栈/寄存器恢复和跳回 `kernel32!BaseThreadInitThunk` 的指令；崩溃实例从这里开始恰有 24 字节变成零。完整 WER 转储约 1.16 GB，用户通过任务管理器提供的正常对照转储约 7.90 GB；前者的临时 per-app WER 配置已恢复，两份证据保存在 `CodSp26Diag/full-dump-session/Dumps`。
- YeeCapture 的旧 `Hooked_CreateProcess` 在原生参数校验前执行 `*lpProcessInformation = dummy`，写入 24 字节零。独立测试复现空程序名、非法 flags、空 startup info 等原生错误 87 路径保持输出不变，而旧 hook 清零输出并覆盖错误码。修复后 13 组失败/NULL 输出对照一致，六组 scope 回归通过，包括调用方捕获原生 SEH 后仍能捕获下一子进程。x64 Release 构建通过。
- 22:39 实测给出直接对应证据：`CreateProcessW rejected with error 87 and executable output buffer 00007FF79302927E; native output preserved`，即游戏确实把跳板尾部作为该失败调用的输出地址；修复版 HQ 已越过旧崩溃点。此问题属于包装器提前写输出引入的代码破坏，不能再将这一崩溃归为未定位的保护拦截。日志见 `native-createprocess-fixed`；战役附加/捕获结果需另行验证。
- 同次修复验证中 HQ 正常到达菜单，`sp26-cod.exe` PID 25896 已提前加载 YeeCapture、注册图形 hooks，并监听 target-control 38926。切换时出现不同后续故障：HQ 的原生 `GetProcAddress` 路径收到无效函数名地址并在 `ntdll!strlen` 异常；SP 的 `CreateDXGIFactory2` 收到无效输出地址并在 DXGI 内部异常。两份 dump 与参数解析分别在 `native-createprocess-fixed/hq-switch-crash`、`sp26-activation-crash`，不属于旧跳板清零故障，未达到 `GAME_ATTACH_OK`。
- 后续独立对照发现 `GetProcAddress` hook 会把成功/原生异常路径的调用方错误码清零；修复后这两类路径、缺失导出和 DXGI 异常对照均与原生一致，六组 scope 回归通过。仅此对照不能证明两个后续游戏故障已解决，需以真实切换验证为准。
- 22:50–22:56 实际复测：HQ 与 SP 再次成功提前加载 YeeCapture，旧 `+0xC87927E` 清零崩溃未复现；切换时 HQ 仍在 `ntdll!strlen`（经原生 `GetProcAddressForCaller`）异常，SP 仍在 `dxgi+0x712E`（经 `CreateDXGIFactory2`）异常，`GetProcAddress` 错误码修复没有解决这两个后续故障。证据保存在 `native-getproc-error-fixed/hq-switch-crash` 与 `sp26-activation-crash`。该类无效函数名/输出地址在独立原生 API 对照中也会抛出访问异常，不能直接把异常吞掉或伪造成功；后续需定位正常游戏对异常的恢复路径。尚无 COD 原生 RDC，未达到 capture-ready。
- 上述后续异常进一步定位为函数错绑，而非游戏主动用这些无效参数调用相应 API：正常 HQ 的 IAT `cod+0xD22D970` 实际指向 `kernel32!GetProcessId`，但对应名称表内容是 `GetProcAddress`；旧 hook 按名称将其错误改成 `Hooked_GetProcAddress`，一参数调用被当成两参数调用。SP 调用点按两参数 DXGI factory 签名传参，却进入三参数 `CreateDXGIFactory2` hook。健康/捕获完整转储、`iat-binding-comparison.json` 和调用点反汇编确认这些差异。
- 已将普通 IAT 选择改为实际绑定地址校验，名称只辅助区分真实别名；按实际 IAT 的终止项遍历，名称表可缺失，后续 LoadLibrary 扫描不会因已有 hook 提前结束。独立 `iat_binding_probe` 交换自身名称表后在旧版复现错误 GetProcessId 绑定及两种 factory 访问异常；修复后 normal/swapped/no-lookup/rebound 四组真实调用与对象包装均通过，六组 scope 回归通过。
- 23:16–23:22 实机验证通过：Steam 包装启动正常进入 HQ 和战役，日志确认 HQ 错名槽位保留原生 `GetProcessId`，SP 的错名 factory 槽位选择实际绑定的两参数 `CreateDXGIFactory`。战役 PID 61040 注册 D3D12 frame capturer，60 秒稳定性验证返回 `GAME_ATTACH_OK`，target-control 38927 的 preflight 通过。原生捕获 `cod-sp26-native_frame5395.rdc` 于 23:22:08 写盘，大小 294,576,109 bytes；来自战役进程本身，未使用 PIX/Nsight 导出重放。证据在 `CodSp26Diag/native-resolved-iat/switch-dbgview.log`。尚未验证 RDC 回放或完整关卡。
- 用户随后报告战役崩溃，23:24 的进程查询确认 PID 61040 已退出；现有日志证明 RDC 完整写盘，但没有给出这次退出的异常模块或栈，不能宣称捕获后的持续稳定性已解决。下一轮按同方案重启并仅验证 attach，由用户手动截帧。
- 本机已安装 PIX `2603.25`、PIX preview `2606.18-preview` 和 Nsight Graphics `2026.2.0`。只读核对 CLI 确认 PIX 支持正常 launch/capture 和 `export-to-cpp`，Nsight 支持正常 launch/capture。候选路线为官方工具捕获后导出独立重放，再由 YeeCapture 捕获重放；尚未对 COD 执行、未证实保护兼容性或二次捕获保真度，不能视为成功 attach 或无损格式转换。PIX 原始文件为 `.wpix`，二次 `.rdc` 应明确标为重放所得。
- 当前成功路线使用 `%LOCALAPPDATA%/YeeCapture/AttachProfiles/cod-sp26-launcher-child.json` 配合 Steam 包装启动及 `-VerifyProcessId`；早期 direct profile `cod-sp26-campaign.json` 保留作失败对照。`%LOCALAPPDATA%/Temp/YeeCapture/CodSp26Diag` 保存全部诊断；成功构建、符号、源码差异和日志另存于 `%LOCALAPPDATA%/YeeCapture/Diagnostics/CodSp26/20261017-native-rdc-baseline`，方便后续迭代。
