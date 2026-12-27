# AI Guide

给 agent 用的调用手册，覆盖日常调用。

契约在 Docs。参数、spec 形状、退出码、JSON 字段一律以对应组的 `Docs/<Group>.md` 为准，commandlet header 只留一句用途加一行用法，末行指回它的 Docs。本手册是这些 Docs 的入口。

## 决策表

| 我要知道 / 我要做什么 | RunName | 组 |
| --- | --- | --- |
| 看 Blueprint 里的连线逻辑、节点、函数 | `BlueprintEdGraphExport` | Export |
| 看 Widget 的布局、控件树、动画 | `WidgetLayoutExport` | Export |
| 看 AnimSequence / Montage 的 notify，Montage 另有 section、slot | `AnimAssetExport` | Export |
| 看 DataTable 的行结构与数值 | `DataTableExport` | Export |
| 看 DataAsset 上的属性配置 | `DataAssetExport` | Export |
| 看关卡里摆了什么、碰撞与静态网格配置 | `LevelExport` | Export |
| 看 AnimBP 的状态机与转换条件 | `AnimBlueprintExport` | Export |
| 看 BT 的树结构、节点参数、Blackboard key | `BehaviorTreeExport` | Export |
| 看材质与材质函数的节点图和设定，MI / MFI 的 parent 与参数覆写，MPC 的参数 | `MaterialExport` | Export |
| 看 Niagara 的栈: emitter、各 stage 的 module、static switch、input 取值方式、renderer | `NiagaraSystemExport` | Export |
| 看贴图的压缩、sRGB、LOD group、源尺寸 | `TextureExport` | Export |
| 看 mesh 每级 LOD 的面数、Nanite、碰撞、材质槽、socket | `MeshExport` | Export |
| 看声音的 sound class、attenuation、concurrency，或 SoundCue 的节点图 | `SoundExport` | Export |
| 看 PCG graph 的节点、连线、参数、子图 | `PCGGraphExport` | Export |
| 想知道 PCG 有哪些节点可用，某节点有哪些 pin 与属性 | `PCGCatalogExport`，必给 `-filter=` | Export |
| 用代码搭 Widget 布局，或按 spec 重建控件树 | `WidgetLayoutImport` | Import |
| 设 widget 上 `EditDefaultsOnly` 的属性，那些不在控件树里 | `WidgetLayoutImport` 的 `ClassDefaults` | Import |
| 批量填 DataAsset 的属性 | `DataAssetImport` | Import |
| 从零建一批资产，并让它们互相接线 | `CreateAsset` | Import |
| 从零建一张 PCG graph | 先 `CreateAsset` 建空 `/Script/PCG.PCGGraph`，再 `EditPCGGraph` 填 | Import + Edit |
| 从零建一张材质函数 | 先 `CreateAsset` 建空 `/Script/Engine.MaterialFunction`，再 `EditMaterialAsset` 填 | Import + Edit |
| 给既有 BP 加组件、加变量、建节点接线、设默认值 | `EditBlueprint` | Edit |
| 一次改完同一个 BP 的多个方面，要么全成要么不落盘 | `EditBlueprint` | Edit |
| 生成完的图要排版，不想手写坐标 | `EditBlueprint` 的 `Layout` `Arrange` | Edit |
| 连线歪了要拉平，等同编辑器里按 Q | `EditBlueprint` 的 `Layout` `Straighten` | Edit |
| 从零建一台状态机，连 state 与 transition | `EditBlueprint` 的 `StateMachines` | Edit |
| 往 AnimGraph 或某个 state 里加 sequence player / slot 并接 pose | `EditBlueprint` 的 `Graph`，`Type` 写类路径 | Edit |
| 改 anim graph 节点的设定（sequence player 的 PlayRate / StartPosition、state 的 function binding） | `EditBlueprint` 的 `NodeProperties` | Edit |
| 图里要建 cast、Make / Break Struct、Switch、SpawnActor、Timeline、委托绑定（Bind Event to / Create Event）、组件委托事件（组件右键 Add Event），或 override 一个父类事件 | `EditBlueprint` 的 `Graph`，节点类型表见 [Edit.md](Edit.md) | Edit |
| 改 timeline 的长度，或 float 轨道的关键帧 | `EditBlueprint` 的 `Timelines` | Edit |
| 建一条 `TimeRemaining < x` 形态的 transition rule | `EditBlueprint` 的 `Graph`，`Type` 写 `AnimGetter` | Edit |
| 把 anim node 的某个属性绑到变量或属性路径上，等同 Details 面板的 Bind 下拉框 | `EditBlueprint` 的 `Graph` 的 `Bind` | Edit |
| 让 anim node 的某个属性露出 pin，或把绑上之后自动露出来的 pin 收回去 | `EditBlueprint` 的 `Graph` 的 `ExposePins` | Edit |
| 建一个函数，或按导出的 `Signature` 改它的参数、局部变量、access 与 flag | `EditBlueprint` 的 `Functions` | Edit |
| 删掉一个函数图，连同它的调用点 | `EditBlueprint` 的 `Functions` + `Graph` 的 `Delete` | Edit |
| 加事件分发器，或改它的签名 | `EditBlueprint` 的 `Dispatchers` | Edit |
| 让 BP 实现或撤掉一个接口 | `EditBlueprint` 的 `Interfaces` | Edit |
| 改既有变量的类型、分类、复制这些 flag | `EditBlueprint` 的 `Variables` 的 `Modify` | Edit |
| 改既有状态机: 改 state 或 transition 的字段、改名、删、加 conduit 或 alias | `EditBlueprint` 的 `StateMachines` | Edit |
| 状态机与 pose 图要排版 | `EditBlueprint` 的 `Layout`，认 anim schema | Edit |
| 改 UMG 控件的名字，C++ 侧 `BindWidget` 改名后要让 WBP 跟上 | `EditBlueprint` 的 `Widgets` | Edit |
| 改 UMG 控件或它 slot 的属性，不想整树替换 | `EditBlueprint` 的 `Widgets` | Edit |
| 往控件树里加、删、挪一个控件，不想整树替换 | `EditBlueprint` 的 `Widgets` 的 `Add` / `Delete` / `Reparent` | Edit |
| 拆掉一个只包着单个子控件的容器 | `EditBlueprint` 的 `Widgets`，`Reparent` 子控件再 `Delete` 容器。容器是根时对子控件 `Reparent` 带 `AsRoot` | Edit |
| 改 widget animation 的关键帧数值或时间 | `EditBlueprint` 的 `WidgetAnimations` 的 `SetKeys` | Edit |
| 从零给 widget 建一条动画，或删掉一条 | `EditBlueprint` 的 `WidgetAnimations` 的 `Add` / `Delete` | Edit |
| 给动画加一条属性轨道，比如让某个控件的 RenderOpacity 能动 | `EditBlueprint` 的 `WidgetAnimations` 的 `AddTrack` | Edit |
| 换掉一个控件，让动画轨道跟到新控件上（同位替换） | `EditBlueprint` 的 `WidgetAnimations` 的 `ReplaceBinding` | Edit |
| 删掉动画里指向已删控件的残留绑定 | `EditBlueprint` 的 `WidgetAnimations` 的 `DeleteBinding` | Edit |
| 给 AnimSequence / AnimMontage 加 notify，或改既有 notify 的时间、轨道、参数 | `EditAnimAsset` 的 `Notifies` | Edit |
| 重排 notify 轨道，改轨道名 | `EditAnimAsset` 的 `Tracks` | Edit |
| 把 `AnimAssetExport` 导出的 notify 参数改完喂回资产 | `EditAnimAsset` | Edit |
| 改 AnimSequence 的曲线关键帧或 sync marker | `EditAnimAsset` 的 `Curves` / `SyncMarkers` | Edit |
| 改 Montage 的段落链，或 slot 里的分段与 play rate | `EditAnimAsset` 的 `Sections` / `Slots` | Edit |
| 改贴图的 LOD group、压缩格式、sRGB、mip、尺寸上限 | `EditTextureAsset` | Edit |
| 改 mesh 的 LOD 数与 reduction、Nanite 开关、碰撞、材质槽指派 | `EditMeshAsset` | Edit |
| 改材质与材质函数的设定、节点图、排版，MI / MFI 的 parent 与参数覆写，MPC 的参数 | `EditMaterialAsset` | Edit |
| 改 DataTable 既有行的属性值 | `EditDataTable` | Edit |
| 增、改、改键名、删 StringTable 的词条或 metadata | `EditStringTable` | Edit |
| 改关卡里某个 actor 的属性，包括它 instanced 子对象上 Python 写不进去的 `EditInstanceOnly` | `EditLevel` | Edit |
| 给 PCG graph 加删节点、接断连线、改节点属性、改图参数、排版 | `EditPCGGraph` | Edit |
| 改 Niagara module input 的值、link、dynamic input、曲线 | `EditNiagaraSystem` 的 `Inputs` | Edit |
| 加删挪 Niagara module，或开关 module | `EditNiagaraSystem` 的 `Modules` | Edit |
| 改 Niagara module 的 static switch | `EditNiagaraSystem` 的 `StaticSwitches` | Edit |
| 改 Niagara renderer、emitter、系统属性与 user 参数 | `EditNiagaraSystem` 的 `Renderers` / `Emitters` / `System` | Edit |
| 要改 Niagara 但不确定 spec 怎么写 | 先 `NiagaraSystemExport`，改它旁边的 `.spec.json` 再喂给 `EditNiagaraSystem` | Export + Edit |
| 给 BT 加删挪 composite 与 task、挂 decorator 与 service、改节点属性或 key selector | `EditBehaviorTree` | Edit |
| 给 Blackboard 加删改 key、改 key 类型属性、换 parent | `EditBlackboard` | Edit |
| 从 Pawn 接到 BT 节点: `AIControllerClass` → controller 上的 BT 或 DataAsset 引用 → BT → Blackboard key → 节点的 key selector | `EditBlueprint` 的 `Defaults` → `DataAssetImport` → `EditBlackboard` → `EditBehaviorTree`，新资产先 `CreateAsset` | Import + Edit |
| 要改 BT 但不确定 spec 怎么写 | 先 `BehaviorTreeExport`，改它旁边的 `.spec.json` 再喂给 `EditBehaviorTree` | Export + Edit |
| C++ 改名后 BP 事件不再触发 | `RedirectBlueprintEvent` | Migrate |
| delegate 参数改名后绑定处留下悬空连线 | `RedirectBlueprintPin` | Migrate |
| 图逻辑搬进 C++ 后，BP 图里作废的那几个节点要删掉 | `DeleteBlueprintNode` | Migrate |
| 批量改 Blueprint 的父类 | `ReparentBlueprint` | Migrate |
| 资产或整个目录改名、搬路径，引用要跟着走 | `RenameAsset` | Migrate |
| 修 redirector: 让引用方指向新路径并删掉 redirector | `FixupRedirector` | Migrate |
| 在动手前先复制一份资产做对照 | `DuplicateAsset` | Migrate |
| 想撤一条 CoreRedirect，先找出还引用旧名的包并 resave | `ResaveRedirectedAsset` | Migrate |
| 已知是哪几个资产，让 CoreRedirect 解析过的引用落盘 | `ResaveAsset` | Migrate |
| 资产改名后，把别的 level 的 import 改指到新资产 | `SanitizeLevelReference` | Migrate |
| 改材质参数名，MI 覆写与 BP 里 `SetScalarParameterValue` 一类调用要跟着走 | `RenameMaterialParameter` | Migrate |
| 改 Niagara user 参数名，module 链接、组件覆写与 BP 里 `SetVariableFloat` 一类调用要跟着走 | `RenameNiagaraUserParameter` | Migrate |
| 想改 `CreateDefaultSubobject` 的名字，不想让派生 BP 和关卡里摆放的 actor 留下孤儿组件 | 先 `RenameDefaultSubobject`，再改 C++，最后对它列出的包跑 `ResaveAsset` | Migrate |
| 想知道有没有 level 引用了已经不存在的资产 | `AuditLevelReference` | Audit |
| 提交前 gate 一次破损引用检查 | `AuditLevelReference` | Audit |
| 想知道哪个 level 是 persistent，哪些是 sublevel | `AuditLevelTopology` | Audit |
| 想知道哪些贴图的压缩 / sRGB / group / 尺寸设错了 | `AuditTexture` | Audit |
| 想知道哪些材质缺 usage flag、跟 Nanite 不兼容，或者哪个材质会拖慢 PIE 进入 | `AuditMaterial` | Audit |
| 想拦某个材质函数输出被接进 Masked 材质的 OpacityMask | `AuditMaterial` 的 G1，名单写在项目 `Config/DefaultUAssetWorkbench.ini` | Audit |
| 想知道哪些 mesh 缺 LOD、Nanite 开关与材质或面数不符、复杂碰撞当简单碰撞用、材质槽为空 | `AuditMesh` | Audit |
| 想知道哪些 Niagara 的 GPU bounds、scalability、warmup、emitter 数、renderer 与 sim target 有问题 | `AuditNiagara`，`Spec` 直接喂 `EditNiagaraSystem` | Audit + Edit |
| 想知道哪些声音没设 concurrency、3D 用途缺 attenuation、sound class 为空 | `AuditSound` | Audit |
| 想知道 PCG graph 有没有没接的必需 pin、孤立节点、空子图、没人读的参数，或关卡上的 PCGComponent 配置有没有问题 | `AuditPCG` | Audit |
| 想测每个 sublevel 的加载卸载耗时 | `profile_level_streaming.ps1` | 脚本 |
| 想看每个 level 的组件数是否超预算 | 先 `LevelExport`，再 `audit_level_budget.py` | Export + 脚本 |

拿不准 Blueprint 里的问题出在 C++ 还是图上时，先 `BlueprintEdGraphExport` 看图，再决定。

破损引用先 audit 后 sanitize: `AuditLevelReference` 拿到明细，再用 `SanitizeLevelReference` 逐对重指向。

写入类的 run（Migrate / Import / Edit）在编辑器开着时跑，脚本会走 in-editor 队列。编辑器关着时脚本 fallback 到独立进程，写出的包 asset registry 建不出依赖边，细节见 [Migrate.md](Migrate.md)。

## 调用模板

Export。

```bash
bash Plugins/UAssetWorkbench/scripts/run_commandlet.sh \
    "<UE_PATH>" \
    "<PROJECT_DIR>/MyProject.uproject" \
    BlueprintEdGraphExport \
    "/Game/Blueprints/BP_Foo,/Game/Blueprints/BP_Baz"
```

`PCGCatalogExport` 不吃 `AssetList`，位置参数留空串，`-filter=` 走 `EXTRA_ARGS`。

Import。三个 commandlet 都用 `-spec=` 指向 spec 绝对路径，走 `EXTRA_ARGS`，`AssetList` 传空串。

```bash
bash Plugins/UAssetWorkbench/scripts/run_commandlet.sh \
    "<UE_PATH>" \
    "<PROJECT_DIR>/MyProject.uproject" \
    WidgetLayoutImport \
    "/Game/UI/WBP_Bar" \
    10 600 \
    '-spec="C:/temp/WBP_Bar.spec.json"'
```

`DataAssetImport` 同形，换 RunName 与资产路径即可。

`CreateAsset` 额外要求 `-unattended`。已存在的资产会被跳过并报 warning，不会覆盖，结尾统计里 created 与 already existed 分开计数。

```bash
bash Plugins/UAssetWorkbench/scripts/run_commandlet.sh \
    "<UE_PATH>" \
    "<PROJECT_DIR>/MyProject.uproject" \
    CreateAsset \
    "" \
    10 600 \
    '-spec="C:/temp/create.spec.json" -unattended'
```

Edit。所有 commandlet 都用 `-spec=` 指向 spec 绝对路径，走 `EXTRA_ARGS`，`AssetList` 传空串，dry run 就是不给 `-apply`。

Migrate。除 `ReparentBlueprint`、`ResaveAsset`、`SanitizeLevelReference` 外默认 dry run，确认输出无误后补 `-apply`。

```bash
bash Plugins/UAssetWorkbench/scripts/run_commandlet.sh \
    "<UE_PATH>" \
    "<PROJECT_DIR>/MyProject.uproject" \
    RedirectBlueprintEvent \
    "/Game/Blueprints/BP_Foo" \
    10 600 \
    '-OwnerClass="/Script/MyModule.MyActor" -OldEvent="OldName" -NewEvent="NewName"'
```

`DeleteBlueprintNode`。资产路径只放 `AssetList`，node id 从 `BlueprintEdGraphExport` 加 `-graphs` 的导出产物里的 `NodeId` 原样抄，纯十六进制加逗号，不需要引号。

```bash
bash Plugins/UAssetWorkbench/scripts/run_commandlet.sh \
    "<UE_PATH>" \
    "<PROJECT_DIR>/MyProject.uproject" \
    DeleteBlueprintNode \
    "/Game/Blueprints/BP_Foo" \
    10 600 \
    '-nodes=A1B2C3D4E5F64A7B8C9D0E1F2A3B4C5D,0F1E2D3C4B5A69788796A5B4C3D2E1F0'
```

Audit。`AuditLevelReference` 与 `AuditLevelTopology` 不吃 `AssetList`，位置参数留空串。`AuditTexture`、`AuditMaterial`、`AuditMesh`、`AuditNiagara` 与 `AuditSound` 的入口资产写 `AssetList`，不给就按 `-scandir` 扫。

## 编辑器会话

编辑器一律经 `scripts/run_editor_session.py` 起停，多个 agent、同一项目的多份 checkout 共用一台机器也不互相踩。

注册表: `%LOCALAPPDATA%\UAssetWorkbench\editor_sessions.json`，全机共享

| 命令 | 作用 |
| --- | --- |
| `launch --owner <name> [--secondary <name>=<权限>]... [--uproject <path>] [--visible] [--nosound] [-- <editor args>]` | 起编辑器，分配最小空闲编号，打印 `EDITOR #N pid=... primary=... secondary=[...] project=... sound=on\|off`。默认带 `-RenderOffScreen -unattended -nosplash`，不建窗口、不抢焦点，`--visible` 才开窗口。离屏编辑器同时带 `bSCCAutoAddNewFiles=False`，防止存到 `/Temp/` 的关卡把整个 `Saved/` 加进版本控制。`EditorAssetLibrary` 存的新资产仍会自动 add，`new_level` 建的关卡不会，提交前核对一遍状态。离屏编辑器照样从音箱出声，`--nosound` 显式加 `-nosound`，不默认静音，要验证音频时不加。同项目没有别的活编辑器时才清 task queue 的 `.alive` heartbeat |
| `close --owner <name> <N>` | 用 `taskkill /F /T /PID` 关掉 #N，删掉它留下的 `.alive`。#N 属于别的 owner 时拒绝，退出码 3 |
| `release --owner <name> [--uproject <path>]` | 关掉本 owner 在该项目上的全部编辑器，删掉它们留下的 `.alive`。别的 owner 的编辑器或没登记的进程还占着项目时退出码 3，此时 build 会撞上被锁的二进制 |
| `request --as <name> <N> <权限>` | 申请借用 #N，多项用逗号分隔。全部已有退 0，等批准退 1 并打印要发给 Primary 的消息 |
| `grant --owner <name> <N> <secondary> [<权限>]` | Primary 加权限，不写就按对方申请的给，写了就只给写的 |
| `revoke --owner <name> <N> <secondary> [<权限>]` | Primary 收回指定权限，不写就全部收回 |
| `request-close --as <name> <N>` | 请 Primary 关掉 #N，比如要编译。登记排队顺序，打印要发给 Primary 的消息，退 1。#N 已经不在时退 0 |
| `check [--uproject <path>] <权限\|RunName>` | 当前会话有没有这项权限，不能退 3。两个调用脚本自动跑它 |
| `list` | 列出活编辑器的编号、pid、Primary、Secondary 与权限、项目、声音开关。没登记的进程列成 `UNREGISTERED editor\|game\|commandlet`，前两种当作用户自己开的 |
| `running [--uproject <path>]` | 本项目有活编辑器时列出并退 0，登记与否都算，没有退 1。`run_commandlet.sh` 靠它认出正在启动的编辑器 |

`--owner` 必填，用其他 agent 发消息时找得到的 session 名。谁起的编辑器谁关，记住自己的编号。

### 借用别人的编辑器

起编辑器的是 Primary Owner，借用的是 Secondary Owner。借用由两个 agent 直接谈，不经用户转发。

| 权限 | 能做 |
| --- | --- |
| `export-uasset` | `*Export` |
| `audit-uasset` | `Audit*` |
| `edit-uasset` | Import / Edit 组 |
| `migrate-uasset` | Migrate 组。会改到没点名的引用方，`RenameAsset` 还会保存编辑器里所有未保存的包，Primary 批准前先存好或还原自己的改动 |
| `run-read-only-script` | `execute_python_in_editor.py --read-only`，脚本没有副作用 |
| `run-script` | `execute_python_in_editor.py`，任意 python |
| 没有对应权限，只归 Primary | 关编辑器、编译与换 DLL、切地图、PIE、长时间占住编辑器的 run |

各项权限平铺，互不包含，要哪几项就逐项列出。

流程:

1. Secondary 被拒时，照提示跑 `request`，把打印出来的消息补上资产与预计时长，直接发给 Primary
2. Primary 收到就处理: 不冲突就 `grant` 并回一句，冲突就回原因。对方要改的资产自己也在改，或马上要编译，才算冲突
3. Secondary 等回复时先做不需要编辑器的部分
4. 需要对方关编辑器时跑 `request-close`，同样把打印的消息直接发给 Primary。能借用解决的不要求关
5. Primary 关编辑器后，按 `NOTE` 点名通知 Secondary 和排在第一的等待者。有人排队时不要马上重开，等待者用完按顺序交给下一个

少等一轮: 起编辑器时预先批准，`--secondary "*=export-uasset,audit-uasset"` 对所有 agent 生效，`--secondary "<name>=edit-uasset"` 只给点名的 agent。点名的 agent 首次使用前跑一次 `request`，当场通过。

身份按 `CLAUDE_CODE_SESSION_ID` 认，Primary 不用额外操作。起编辑器前不要清 `CLAUDE_*` 变量，`launch` 会替编辑器进程清掉。Primary 换了会话时，用原名跑一次 `request` 取回。Owner 是 Windows 用户名的编辑器算用户自己开的，没点名 Secondary 时不限制 agent。

自动化测试进程（命令行带 `-TestExit=` 或 `Automation RunTests` 的 UnrealEditor-Cmd）不建 task queue 子系统，不写 `.alive`。测试刚结束就调 wrapper 会直接走独立 commandlet。

`execute_python_in_editor.py` 只连本项目的编辑器，按 remote execution pong 的 `project_root` 过滤。本项目开着不止一个编辑器时直接失败并列出候选，用 `--editor <N>` 点名，按 pid 校验。

```bash
python Plugins/UAssetWorkbench/scripts/execute_python_in_editor.py [--editor <N>] [--read-only] <script.py>
python Plugins/UAssetWorkbench/scripts/execute_python_in_editor.py [--editor <N>] [--read-only] --cmd "<statement>"
```

`run_commandlet.sh` 用的 in-editor 队列在各项目自己的 `Saved/` 下，天然跟着项目走。同项目的两个编辑器共用一个队列。

## 跑完了去哪看

编辑器开着时走 queue 路径，每个 run 在 Message Log 的 `UAsset Workbench` 面板下开一页，页名就是 run 名。run 自己的每一行日志（`LogUAssetWorkbench*` 全部六个 category）都镜像到那一页，按 Info / Warning / Error 分级，可以用面板顶部的 filter 只看 warning 和 error。

页是历史，跑完不会消失，之后回头翻得到。摘要行在页尾，带 warning 与 error 计数。只要计数非零就弹 toast，干净的 run 不打扰。

保存触发的资产校验在摘要之前对本 run 存过的包同步跑完，每条记成 `Save validation: <asset>: <message>`，计入本页的 warning 与 error 计数。

queue 路径跑完后 wrapper 在 `task <uuid> done exit=N` 下面打印 `[run_commandlet] ran in EDITOR #N pid=... primary=...`，点名接手任务的编辑器。没在 `run_editor_session.py` 登记的编辑器打印 `ran in unregistered editor pid=<pid>`。

编辑器关着时走 commandlet 路径，没有 UI，记录在 `Saved/Logs/` 下的日志文件里。

摘要行**只在 run 确实由 `AssetList` 驱动时**才带资产名。spec 驱动的 run（`Create*` / `*Import` / `Edit*`）摘要不带名字，因为它们碰了哪些资产写在 spec 里，位置参数说了不算。

例外: `Edit*` 与 `RenameAsset` 失败时摘要写 `<RunName> failed for <失败的资产名>. <第一条 error>`，done 文件的 `Error` 字段同一句，wrapper 打印成 `[run_commandlet] error: ...`。

```bash
bash Plugins/UAssetWorkbench/scripts/run_commandlet.sh \
    "<UE_PATH>" \
    "<PROJECT_DIR>/MyProject.uproject" \
    AuditLevelReference \
    "" \
    10 600 \
    '-scandir="/Game" -report="C:/temp/level_ref.json"'
```

## 结果怎么读

Export。

输出: `Intermediate/UAssetExport/<AssetPath>_r<revision>_<YYYYMMDD-HHMMSS>.json`，同一资产的多次导出互不覆盖，读最新那份
Edit spec: `NiagaraSystemExport` 另打一行 `[run_commandlet] spec: <path>`，指向同戳的 `.spec.json`
先 grep 定位关心的节点标题、函数名、控件名，再按行号区间读。

```bash
grep -n "MyFunctionName" Intermediate/UAssetExport/Game/Blueprints/BP_Foo_r*.json
```

Import 与 Migrate。

判定依据: wrapper 退出码
细节: 编辑器开着看 Message Log 的 `UAsset Workbench` listing，编辑器关着看 `Saved/Logs/` 与 `Saved/UAssetWorkbenchTaskQueue/last_commandlet.log`
例外: `WidgetLayoutImport` 的退出码会被引擎改写，以日志里的 `Imported layout into ...` 为准

Audit。

判定依据: 退出码 0 干净，3 有问题
明细: 报告 JSON，路径由 `-report` 决定，默认在 `Intermediate/<RunName>/` 下

## 坑

| 坑 | 处理 |
| --- | --- |
| 编辑器开着时直接起 commandlet | 一律走 wrapper。commandlet 检测到活的 heartbeat 会退出码 2 自保 |
| 刚关编辑器 15 秒内调 wrapper | heartbeat 还算新鲜，任务先进队列，等到 heartbeat 过期 wrapper 撤回任务并退 1。关编辑器后等 15 秒再调。经 `run_editor_session.py` 的 `close` / `release` 关的不受影响，它们当场删掉 `.alive` |
| 编辑器刚起、heartbeat 还没上线就调 wrapper | `run_editor_session.py` 找到本项目的活编辑器时，wrapper 打印 `an editor of this project is starting, waiting for its task queue heartbeat` 并等最多 300 秒，heartbeat 一上线就走队列。编辑器先退出则改走独立 commandlet，等满仍无 heartbeat 退 2 |
| 编辑器刚起，排进队列的任务迟迟不开跑 | heartbeat 随编辑器启动就上线，任务要等 asset registry 首轮扫描结束、再过一帧才被取走执行。照常等结果，不用撤回重排 |
| 编辑器刚起就调 `execute_python_in_editor.py` | Python remote execution 比任务队列 heartbeat 晚几秒上线，实测 `-NullRHI` 下约 24 秒，此前报 `FAIL: no editor of <dir> answered the ping`。稍等再重试 |
| Python 里用 `LevelEditorSubsystem.new_level("/Temp/...")` 建临时关卡 | 会存盘，`/Temp/` 就是项目的 `Saved/`，同名关卡第二次建报 `already an asset at the destination`。不落盘的空关卡用 `unreal.EditorLoadingAndSavingUtils.new_blank_map(False)` |
| 按映像名杀编辑器，`taskkill /IM UnrealEditor.exe` 或 `Stop-Process -Name UnrealEditor` | 会连带杀掉本机其他 agent 的编辑器。只关自己起的，走 `run_editor_session.py` 的 `close` / `release` |
| 在 `EXTRA_ARGS` 里写 `-assets=` | 入口资产只走位置参数 `AssetList`。wrapper 由它生成 `-assets`，queue 路径由任务 json 的 `Assets` 数组构造，两边在 `AssetList` 为空时都不发这个 flag |
| 导出的 JSON 可能上万行 | 先 grep 定位再按行号区间读，不要整份读进上下文 |
| `RedirectBlueprintEvent`、`RedirectBlueprintPin`、`DeleteBlueprintNode` 默认不写盘 | 先读 dry run 输出，确认命中的资产与节点，再加 `-apply` |
| `DeleteBlueprintNode` 的 node id 靠手写或从图上认 | id 只能从 `BlueprintEdGraphExport` 加 `-graphs` 的导出里原样抄。没命中的 id 会在结尾统一报出来，别当成删干净了 |
| 以为删了节点，只被它引用的变量也跟着没了 | 删节点只切连线，不重新接线也不动变量。失去引用的 Blueprint 变量另外处理，schema 拒删的 function entry / result 会被跳过并报警 |
| `Edit*` 不给 `-apply` 时编辑器还开着 | `EditBlueprint`、`EditAnimAsset`、`EditDataTable`、`EditStringTable` 的 dry run 靠进程退出丢弃内存里的改动，走 queue 通道没有这层保护，直接退 2。关掉编辑器跑 commandlet，或者确认无误直接 `-apply` |
| 两次导出做 diff 时 `K2Node_MathExpression` 一片红 | 它每次加载重建内部图并换 `NodeGuid`，`SubGraphs` 子树的差是既有非确定性不是回归。比对时排除这棵子树 |
| `WidgetLayoutImport` 是整树替换 | spec 必须描述完整的树，不是增量补丁 |
| 用 `WidgetLayoutImport` 改控件名 | 整树替换靠同名保 GUID，改名会让 widget animation 的绑定悬空且不报错。控件改名走 `EditBlueprint` 的 `Widgets` 的 `Rename` |
| 拿 `ExporterVersion` 早于 2.6.10 的 `WidgetLayoutExport` 产物做 round-trip | 旧导出不带 `UWidget` 自身的属性，导回后 shear 等 `RenderTransform` 归零，`Visibility` / `RenderOpacity` 落成控件类的构造默认值。先重新导出 |
| `WidgetLayoutImport` 退出码 1 但资产其实写进去了 | 引擎会改写 commandlet 的退出码。判断成败以日志里的 `Imported layout into ...` 为准，别只看退出码 |
| 以为 `Delete` 一个面板只删它自己 | 面板还挂着子控件时默认拒绝并报出子控件名。确实要连子树一起删才加 `Recursive` |
| 树上已有根时用 `AsRoot` 换根 | `Add` 一律报错。`Reparent` 只在旧根是只包着该控件的面板时放行，旧根随之删除。拆根容器先 `Delete` 或 `Reparent` 移走其他子控件，再对留下的那个 `Reparent` 带 `AsRoot` |
| 以为 `Widgets` 的 `Delete` 会清掉动画绑定 | 不清。动画绑定留成 missing，指向原生 `BindWidget` 属性的 Get 节点也留着。先 `ReplaceBinding` 或 `DeleteBinding`，Get 节点走 `Graph` |
| 不知道 `AddTrack` 的 `PropertyPath` 填什么 | 先 `WidgetLayoutExport`，`Tracks[].PropertyPath` 原样抄。没有现成轨道时填属性名，嵌套属性用点号 |
| `SetKeys` 的 `Channel` 填了轨道名 | 单通道轨道的通道名是 `None`，不是轨道名。多通道的形如 `Translation.X`，一律以导出里的 `Channels[].Name` 为准 |
| 给同一个控件的同一个属性建两条轨道 | 会被拒绝。后建的轨道在运行时赢不过先建的，只会让导出多出一条看不出差别的轨道 |
| `CreateAsset` 漏了 `-unattended` | 引擎的 `FMessageDialog` 不检查 commandlet 模式，某些创建路径会弹窗把进程挂住。这个参数必填 |
| `CreateAsset` 建 Texture2D 拿到空结果 | 静默失败，先查 `FactoryProperties` 有没有给 `Width` / `Height`，且必须是 2 的幂 |
| instanced 子对象写了 `{Class, Properties}`，又在同级另写 `"Prop.Child"` 键 | JSON 键序不保证，同级路径可能先写进旧实例，随后被新建的实例替换掉。子对象的值一律放进它的 `Properties` |
| 想增删 DataTable 的行 | 走 Python 更合适。`unreal.DataTableFunctionLibrary` 有完整的脚本接口，`export_data_table_to_json_string` / `fill_data_table_from_json_string` 是一对 round-trip。改既有行的属性值不在此列，走 `EditDataTable` |
| `unreal.StringTableLibrary` 读出 0 个键 | 表还没载入。先 `unreal.load_asset(路径)` 再读，table id 写 `/Game/Dir/ST_X.ST_X` |
| 导出产物不入版本控制 | `Intermediate/UAssetExport` 是临时目录，需要留证据就自行拷走 |
| 把 Audit 的退出码 3 当成失败 | 3 不是失败，运行本身成功，只是报告里有要处理的东西。跑不起来才是 1 |
| `AuditLevelReference` 报出一大堆破损 | 先确认项目的插件全部启用。未挂载 content root 下的依赖会被判成 missing，那是假破损 |
| `SanitizeLevelReference` 在旧资产删掉之后才跑 | 来不及了，换指针需要新旧两边都还在磁盘上。必须在删除旧资产之前跑 |
| `FixupRedirector` 或 `RenameAsset` 删了 redirector，工作副本里却还列着 | 只从磁盘删除。提交前在版本控制里补记删除，清单就是日志里的 `deleted` 行 |
| `RenameAsset` 同一批里改 SkeletalMesh 与它自己的 PhysicsAsset、Skeleton，存盘报 `failed to save`，旧包仍持有网格对象存不成 redirector，工作副本停在改名中途 | SK、PhysicsAsset、Skeleton 每个单独一批改，先 SK。整目录搬家时把这三类从目录 pair 里拿出来逐个跑 |
| `RenameAsset` 退 0，旧路径却留下一份完整资产而不是 redirector | 新位置那份已被引用方使用。确认没有包引用旧路径后，直接删掉旧文件 |
| `RenameAsset` 带 `-keepredirectors` 结尾报 `run FixupRedirector before deleting it` | 没 load 到的引用方（没打开的 map 等）还写着旧路径，经 redirector 找到资产，退 0。删 redirector 之前先对它跑 `FixupRedirector` |
| `ResaveRedirectedAsset` 报 `no package under <dir> names it` 就撤 redirect | 它只扫资产包。撤之前再查代码、ini 与存档有没有用到旧名 |
| 分不清 log 属于哪一组 | `LogUAssetWorkbenchExporter` / `LogUAssetWorkbenchImporter` / `LogUAssetWorkbenchMigrator` / `LogUAssetWorkbenchAuditor` 各对应一组，调度与公共部分在 `LogUAssetWorkbenchCore` |
| 编辑器开着就跑 stream metric | 跑之前编辑器必须关闭，脚本会直接报错退出 |
| 担心探针改 streaming class 污染 level | 只在内存里换成 `LevelStreamingDynamic`，不落盘 |
| `AuditMaterial` 加了 `-stats` 跑到天亮 | 二档逐材质编译代表性 shader，一个材质几十秒到几分钟。扫描模式已经压到前 20 个，仍然慢。只要某几个材质的数字就把它们写进 `-assets=`，点名的不受上限管；只要规则不要数字就别加 `-stats` |
| `AuditMaterial` 报出成片的 U3 | U3 是「flag 开着但扫描范围里没找到消费者」，缩小的扫描范围本身就会造出一批。先把范围放到 `/Game` 再看，U3 不进 `Spec`，也不会被 `EditMaterialAsset` 自动关掉 |
| 编辑器关着跑 `EditMaterialAsset` 改图，指望它拦下编译错误 | 改图后的编译检查只在编辑器开着时生效。独立 commandlet 跑在 `-nullrhi`，只打一条 skipped warning。要拦编译错误就开着编辑器走 queue |
| `EditMaterialAsset` 的 `Node` 写了上一轮 spec 的 `Id` | `Id` 只在本轮有效。跨轮用导出的 `Name` 或 `Label` |
| `audit_level_budget.py` 结论对不上现状 | 它只读 `LevelExport` 的产物，产物过期就得到过期结论。脚本会打印导出日期，先看那个 |
| `PCGCatalogExport` 不带 `-filter=` | 全量几百个节点类刷爆上下文，先按类名或分类过滤 |
| 把 PCG 的 `NodeId` 当 guid | 它是 object name，复制粘贴出来的节点会换名，改图前先重导一次 |
| `PCGGraphExport` 的 `Settings` 看不到全部字段 | 默认只出相对 CDO 的 delta，全量加 `-full` |
| 改完 PCG graph 已打开的编辑器窗口不刷新 | 保存前已广播结构变更，仍不刷新就关掉重开那张图 |
| 编辑器开着时批量改 PCG graph | 改动会 dirty 每个引用它的 PCGComponent，`bRegenerateInEditor` 开着会逐个重生成 |
| 想拿 PCG 节点的 error / warning | 生成期产物，静态导出与审计都拿不到 |
| `EditPCGGraph` 的 `Properties` 指到 `SettingsInstance` 节点 | 会被拒绝，那是共享的 settings 资产 |
| `AuditPCG` 既不给 `-withlevels` 也不给 `-levels=` | 只扫 graph，关卡上的 PCGComponent 不查 |
| `StaticSwitches` 一个 op 里放有依赖的两个 switch | JSON 键序不保证，被隐藏的 switch 报 `not visible`。拆成先后两个 op |
| `Inputs` 报 `Input ... not visible` | 该 input 被 static switch 隐藏。先用 `StaticSwitches` 设 switch |
| `Edit*` 走 queue 失败后直接重跑 | 内存里的资产已改了一半，没保存但保持 dirty，下一次 run 在这份脏数据上继续。先在编辑器里还原该资产（不保存关闭重开，或 revert），再重跑 |
