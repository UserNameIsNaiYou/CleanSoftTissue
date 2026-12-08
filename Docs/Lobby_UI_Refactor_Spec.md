# 大厅 UI 与玩法选择界面重构规格书（T-016）

> 记录时间：2026-12-08。读者：策划、美术、程序与负责人。状态：终审定稿（依据负责人拍板方案 **A A A**）。
> 关联前置：`T-015`（只读盘点已完成）；并行视觉规范：`T-017`（`Docs/Lobby_UI_Visual_Spec.md`）；下游程序施工：`T-018`。
> 关联红线：`AGENTS.md`、`Docs/Decisions/ADR_0008_轻联网三玩法与服务端战报演出架构.md`、`Docs/grill-me/Plan_SchemeD_CombatOverhaul.md`。

---

## 1. 需求概述与红线边界

### 1.1 需求名称与目的

- **需求名称**：大厅 UI 纯化与独立玩法选择界面重构。
- **需求目的**：彻底剥离当前大厅（`UCleanSoftTissueLobbyWidget`）中与 4 个玩法 UI 重复、越界的内容（包括主菜单与模式选择屏双重套娃、硬编码商店/战斗细则、双人房状态机、随机匹配单项统计与战报浏览器），让**大厅回归纯游戏主界面（标题页）**，并将全部玩法入口与玩法前置流程统一收口到**独立「玩法选择界面」及对应玩法侧独立 Widget**。

### 1.2 已拍板方向（A A A）与硬红线

1. **大厅纯化红线（严禁触碰）**：标题大厅不干任何玩法的事情。严禁出现 4 玩法大卡、模式选择二级屏、商店/战斗规则细则、账号道号输入框、联机状态/重连按钮、随机匹配积分与幽灵池、未完成对局恢复横幅、双人房弹窗、战报历史弹窗及对局错误提示条。
2. **「开始游戏」落点（A）**：点击标题大厅「开始游戏」进入独立「玩法选择界面」，由玩法侧统一承接 4 个玩法一键直达入口、账号/联机态、断线续局、独立双人房与独立历史战报。
3. **大厅四大功能深度（A）**：设置、公告、关于、退出游戏均做成可真实交互的轻量面板与确认框（不做空壳占位）。
4. **技术路线（A）**：全部沿用**纯 C++ 原生控件树 + `CleanSoftTissueUIStyle.h` 样式库**，通过 `UCleanSoftTissueUISubsystem::ShowNativeUI()` 调度，不新增 UMG 蓝图逻辑，与方案 D Phase 1（`T-014`）零冲突并行。

### 1.3 优先级划分

| 优先级 | 范围 |
| --- | --- |
| **必须有（P0）** | 纯标题大厅（Logo/图标、开始游戏、设置、公告、关于、退出确认、版本角标）；彻底删除 `PanelModeSelect` 与硬编码长文案；独立「玩法选择界面」（4 玩法一键直达、道号/联机态、续局横幅、门禁）；拆分独立 `DuoRoomWidget` 与 `HistoryWidget`；保障客方自动进局与放弃旧局链路不断链；解除 `ReturnLobbyOverlay` 对大厅头文件的反向依赖。 |
| **应该有（P1）** | 设置面板完整落地音频持久化、窗口模式/分辨率/垂直同步/帧率上限并兼容 PIE 降级；本地 `Game/Config/Announcements.json` 公告读取与异常兜底；清理停用 Lua 空壳 `PageHome/PageLoadout/PageCodex.lua`；历史战报改为按需拉取（修复单飞锁竞态）。 |
| **以后再做（P2）** | `T-014` 合并后在 `UCleanSoftTissueMatchSubsystem` 新增 `AbandonMatchById(MatchId)` 彻底退役 `bPendingAbandonForNewSolo`；接入音频 SoundClass/SoundMix 使 BGM/SFX 分轨即时生效；公告接入远程服务端拉取覆盖；Steam 身份接入（M5）。 |

---

## 2. 全局页面路由与场景流转架构

### 2.1 场景与原生 UI 视图归属

保持现网 4 个 `Scenario.*` 标签不变（无需改 `Game/Config/DefaultGameplayTags.ini` 或 `ACleanSoftTissueGameMode`），由 `ACleanSoftTissueScenarioLobby` 统一管理标题大厅与玩法选择界面两层互斥原生视图：

| 场景标签 | 原生 UIKey | C++ Widget 类（拟定命名） | 职责定位 | ZOrder 建议 |
| --- | --- | --- | --- | --- |
| `Scenario.Lobby` | `Lobby` | `UCleanSoftTissueLobbyWidget`（瘦身后） | 纯标题大厅主界面（游戏 Logo/图标 + 5 按钮 + 版本角标） | `10` |
| `Scenario.Lobby` | `LobbySettings` / `LobbyAnnouncements` / `LobbyAbout` / `LobbyQuitConfirm`（或由 `Lobby` 内部统一模态栈管理） | 4 个独立轻量模态类（或轻量组件） | 标题大厅四大游戏级轻量弹窗，互斥弹出 | `60` |
| `Scenario.Lobby` | `ModeHub` | `UCleanSoftTissueModeHubWidget`（新增） | 独立玩法选择界面（4 玩法一键直达、道号/联机态、续局横幅、战报/双人入口） | `10` |
| `Scenario.Lobby` | `DuoRoom` | `UCleanSoftTissueDuoRoomWidget`（拆出） | 双人对战专属建房/进房/等待室模态界面 | `65` |
| `Scenario.Lobby` | `MatchHistory` | `UCleanSoftTissueHistoryWidget`（拆出） | 战绩统计与历史战报分页回放模态界面 | `60` |
| `Scenario.Match` | `MatchShop` / `hud` | `UCleanSoftTissueShopWidget` / `WBP_BattleHUD` | 正式三玩法局内商店、同步等待、战斗演出、终局结算（本轮零改布局） | `10` / `80` |
| `Scenario.Default` | `MainShell` / `ReturnModeHub` | `WBP_MainShell` / 公共返回浮标 | 演武测试配装台与返回玩法选择浮标 | `50` / `50` |
| `Scenario.Battle` | `hud` | `WBP_BattleHUD` | 演武测试战斗演出（本轮零改） | `80` |

### 2.2 玩家流转状态机

```mermaid
flowchart TD
    BOOT["启动客户端<br/>GameMode进入Scenario.Lobby"] --> TITLE["纯标题大厅<br/>UCleanSoftTissueLobbyWidget"]
    TITLE -->|"点击设置/公告/关于/退出"| MODAL["轻量弹窗（互斥）<br/>设置 / 公告 / 关于 / 退出确认"]
    MODAL -->|"关闭/取消"| TITLE
    MODAL -->|"确认退出"| QUIT["退出游戏"]

    TITLE -->|"点击「开始游戏」"| HUB["独立玩法选择界面<br/>UCleanSoftTissueModeHubWidget"]
    HUB -->|"点击「返回标题」"| TITLE

    HUB -->|"单机游玩（过门禁）"| SOLO["StartMatch(solo) -> Scenario.Match"]
    HUB -->|"随机匹配（过门禁）"| MATCH["StartMatch(match) -> Scenario.Match"]
    HUB -->|"双人对战（过门禁）"| DUO["UCleanSoftTissueDuoRoomWidget<br/>建房/输码进房/等待室"]
    DUO -->|"房主开局/客方WS同步"| DUO_MATCH["Scenario.Match（双人）"]
    HUB -->|"演武测试（无联机门禁）"| TEST["Scenario.Default（WBP_MainShell）<br/>-> Scenario.Battle"]
    HUB -->|"点击「战报历史」"| HIST["UCleanSoftTissueHistoryWidget"]
    HIST -->|"点击「重播」"| REPLAY["Scenario.Match（历史回放模式）"]

    SOLO -->|"返回大厅/对局结束返回"| HUB
    MATCH -->|"返回大厅/对局结束返回"| HUB
    DUO_MATCH -->|"返回大厅/再来一局"| HUB
    TEST -->|"点击返回浮标"| HUB
    REPLAY -->|"播完返回"| HUB
```

### 2.3 冷启动与对局返回的落位规则

1. **冷启动首次进入 `Scenario.Lobby`**：强制展示**纯标题大厅（`Lobby`）**；`ACleanSoftTissueScenarioLobby::OnEnter()` 后台静默调用 `MatchSubsystem->LoginGuest()`（仅在未登录时触发，不在标题大厅显示任何联机文本或报错提示，避免阻塞玩家看标题页同时确保点「开始游戏」时鉴权已就绪）。
2. **从玩法返回 `Scenario.Lobby`**：无论是从 `Scenario.Match`（商店顶栏返回、结算返回、历史回放结束返回）还是从 `Scenario.Default`（演武测试返回浮标）切回 `Scenario.Lobby`，默认直接展示**独立玩法选择界面（`ModeHub`）**，免去玩家每次结束一局还要再点一次「开始游戏」的冗余操作。
   - **实现约定**：在 `ACleanSoftTissueScenarioLobby` 维护轻量入口目标枚举（如 `ECleanSoftTissueLobbyLandingView::Title | ModeHub | DuoRoom`，使用静态成员或挂载在 `UISubsystem` / `ScenarioLobby` 静态意图变量中）：冷启动首次为 `Title`，离开大厅进入任意玩法前（或切回前）记为 `ModeHub`；当双人局终局点击「再来一局」（`CleanSoftTissueShopWidget.cpp:1042-1050`）返回时，可直接设为 `DuoRoom`（落位 `ModeHub` 并自动拉起 `DuoRoomWidget`）。
   - 玩家在 `ModeHub` 点击左上角「返回标题」时，切回 `Title` 并关闭已展开的 `DuoRoom` / `History` 模态层。

---

## 3. 纯标题大厅规格（`UCleanSoftTissueLobbyWidget` 瘦身后）

### 3.1 保留功能与控件清单

布局尺寸、间距、字号与视觉样式以 `T-017`（`Docs/Lobby_UI_Visual_Spec.md`）为准，以下定义功能与交互契约：

| 模块 | 控件标识建议 | 玩家操作与状态反馈 | 行为说明 |
| --- | --- | --- | --- |
| 游戏图标 / 主 Logo 区 | `ImgGameLogo`、`TxtGameTitle`、`TxtGameSubtitle` | 静态或轻量氛围展示，不可点击 | 展示游戏主 Logo/图标、`清风剑域 · 灵宠论剑` 主标题与简短副标；缺图时按 `T-017` 规范以圆印/纯色画刷兜底，不显示破图。 |
| 主 CTA「开始游戏」 | `BtnStartGame` | 悬停高亮、按下反馈 | 通知 `ACleanSoftTissueScenarioLobby` 隐藏 `Lobby` 并显示 `ModeHub`（若后台自动登录尚未成功，由 `ModeHub` 承接状态显示与重连）。 |
| 功能按钮「设置」 | `BtnOpenSettings` | 悬停高亮、按下反馈 | 关闭其他已开弹窗，打开设置面板 `SettingsModal` 并加载当前已保存设置。 |
| 功能按钮「公告」 | `BtnOpenAnnouncements` | 悬停高亮、按下反馈 | 关闭其他已开弹窗，打开公告面板 `AnnouncementModal` 并加载本地 `Announcements.json`。 |
| 功能按钮「关于」 | `BtnOpenAbout` | 悬停高亮、按下反馈 | 关闭其他已开弹窗，打开关于面板 `AboutModal`。 |
| 功能按钮「退出游戏」 | `BtnQuitGame` | 次级/危险强调态 | 关闭其他已开弹窗，打开退出二次确认弹窗 `QuitConfirmModal`。 |
| 版本号角标 | `TxtVersionTag` | 只读微标签，右下/左下角 | 显示当前版本号（例：`v0.1.0-alpha`；非 Shipping 构建附带 `(DebugGame)` 标记）。 |

### 3.2 标题大厅弹窗互斥与快捷键规则

- 4 个弹窗（设置 / 公告 / 关于 / 退出确认）严格互斥，同一时刻最多打开 1 个，打开任意弹窗时底层以 `CleanSoftTissueUIStyle::Scrim` 半透明全屏遮罩阻挡标题页按钮误触。
- 按键盘 `Esc` 键时：若当前有弹窗打开，则等同点击该弹窗的「关闭/取消」；若无弹窗打开，则不触发退出（避免误按 `Esc` 闪退，或仅留待后续需要时开启）。

### 3.3 从 `UCleanSoftTissueLobbyWidget` 彻底清理的模块与控件清零表

以下表项必须全部从 `Game/Source/CleanSoftTissue/Public/Gameplay/Lobby/CleanSoftTissueLobbyWidget.h` 与 `Private/Gameplay/Lobby/CleanSoftTissueLobbyWidget.cpp` 中删除或迁出：

| 处置方式 | 原模块 / 控件 / 符号 | 原文件精确位置 | 迁出目标 / 说明 |
| --- | --- | --- | --- |
| **彻底删除** | 模式选择整屏 `PanelModeSelect`、`ImgModeCardSolo/Match/Duo`、`BtnConfirmSoloMode/MatchMode/DuoMode`、`BtnReturnMainMenu`、`TxtModeToast`、`FocusedModeIndex` 及函数 `ShowModeSelect`、`RefreshModeSelectCards`、`OnClickConfirmSoloMode/MatchMode/DuoMode`、`OnClickReturnMainMenu` | `CleanSoftTissueLobbyWidget.h:60-62,79-82,168-178,184`<br>`.cpp:196-199,459-567,1073-1103,1275-1346` | **彻底销毁**，不再在任何界面存在二级模式确认屏。 |
| **彻底删除** | 主菜单 4 张巨型玩法详述卡及其硬编码规则长文案（“10金+1免费刷新”“6门秘术”“同名升三星”等） | `.cpp:366-452` | **彻底销毁**；新 4 玩法短卡片迁入 `ModeHub`。 |
| **彻底删除** | 顶栏随机匹配单项统计 `TxtPlayerStats` 与 `RefreshStatsDisplay()` 中的顶栏写入分支 | `.h:53,121`<br>`.cpp:340-341,797-819` | 随机匹配积分/胜率/连胜/幽灵池仅保留在独立 `HistoryWidget` 内，不常驻大厅或玩法选择顶栏。 |
| **迁出至 `ModeHub`** | 联机状态与账号改名组（`TxtServerStatus`、`TxtUserId`、`InputDisplayName`、`BtnRename`、`BtnReconnect`、`OnClickRename`、`OnClickReconnect`、`HandleAuthUpdated`、`HandleWebSocketStateChanged`）、恢复横幅组（`PanelResumeBanner`、`TxtResumeInfo`、`BtnResumeMatch`、`BtnAbandonActive`、`OnClickResumeMatch`、`OnClickAbandonActive`）、4 玩法直达入口（`BtnStartSolo/RandomMatch/DuoMatch/BattleTest`、`PassModeEntryGate`）、底部对局提示 `TxtToast` | `.h:52,56,63,67-68,74-78,89,109,111,114,119-120,122-123,125-134`<br>`.cpp:184,186,191-195,206,225-276,335-364,454-457,742-794,1040-1054,1106-1160,1217-1273,1310-1317,1420-1427,1482-1500,1534-1539,1585-1588` | 全部迁入独立 `UCleanSoftTissueModeHubWidget`，标题大厅不再订阅 `MatchSubsystem` 或 `NetworkSubsystem` 的任何对局/房间/历史委托。 |
| **迁出至 `DuoRoomWidget`** | 双人好友房间模态层 `PanelDuoRoomModal`、`PanelDuoEntry`、`PanelDuoWaiting`、14 个房码/席位/操作控件及函数 `RefreshDuoRoomModal`、`OnClickClose/Create/Join/Copy/Start/LeaveDuo*`、`HandleRoomUpdated` | `.h:55,83-88,113,151-166`<br>`.cpp:200-205,231,237,256,268,663-739,974-1037,1348-1417,1552-1582` | 拆分为独立 `UCleanSoftTissueDuoRoomWidget`（建议落位 `Gameplay/Match/` 或 `Gameplay/Lobby/` 独立文件）。 |
| **迁出至 `HistoryWidget`** | 历史战报弹窗 `PanelHistoryModal`、`FHistoryMatchRowWidgets`、`FHistoryBattleRowWidgets`、`HistoryMatchRows[6]`、`HistoryBattleRows[8]`、`DisplayedBattleIds`、`SelectedHistoryMatchIndex`、`HistoryBattlePage` 及 14 个行按钮与翻页回调 | `.h:30-48,54,69-73,90-105,112,124,137-149,181-183`<br>`.cpp:185,187-190,208-222,230,236,239-242,267,347-349,568-661,831-971,1162-1214,1429-1476,1541-1549` | 拆分为独立 `UCleanSoftTissueHistoryWidget`，改为按需加载。 |
| **迁出至公共/演武侧** | `UCleanSoftTissueReturnLobbyOverlay` 类定义与实现 | `.h:190-213`<br>`.cpp:1592-1657` | 从大厅头文件剥离，消除 `CleanSoftTissueScenarioDefault.cpp:15` 对 `CleanSoftTissueLobbyWidget.h` 的反向依赖。 |
| **迁出至 `ScenarioLobby`** | `HandleMatchStateUpdated` 自动切入 `Scenario.Match` 与 `bPendingAbandonForNewSolo` 协调逻辑 | `.h:110,186`<br>`.cpp:1503-1531` | 收口至 `ACleanSoftTissueScenarioLobby` 唯一监听位（见第 4.4 节硬约束）。 |

---

## 4. 独立「玩法选择界面」与拆分玩法侧 Widget 规格

### 4.1 独立玩法选择界面（`UCleanSoftTissueModeHubWidget`，UIKey=`ModeHub`）

#### （1）模块结构与交互流程

1. **顶栏（全局导航 + 身份联机 + 战报入口）**：
   - 左侧：**「← 返回标题」按钮**（`BtnReturnTitle`）→ 隐藏 `ModeHub`（及已打开的 `DuoRoom`/`History`）并切回纯标题大厅 `Lobby`；旁列页面标题「选择玩法」。
   - 中右：**账号与联机状态区**——显示道号与 ID 摘要（`TxtUserId`）、服务端/WebSocket 连接状态（`TxtServerStatus`，在线松绿 / 离线朱砂）、道号输入框 `InputDisplayName` + 「改名」`BtnRename`、「重连登录」`BtnReconnect`（未登录或断线时突出显示）。
   - 右侧：**「战报历史」按钮**（`BtnOpenHistory`）→ 校验已登录后拉起独立 `UCleanSoftTissueHistoryWidget`。
2. **条件未完成对局恢复横幅（`PanelResumeBanner`）**：
   - 显示条件：`Profile.bLoggedIn && !Profile.ActiveMatchId.IsEmpty()`；否则 `Collapsed` 折叠不占位遮挡。
   - 按钮：「继续对局」（`BtnResumeMatch` → `MatchSub->ResumeMatch(ActiveMatchId)`）与「放弃旧局」（`BtnAbandonActive` → 走 4.4 节安全放弃链路）。
3. **4 个玩法一键直达入口卡片（严格禁止硬编码细则）**：
   - 点击直接执行对应动作，**彻底取消二次模式确认屏**。
   - 卡片文案硬规范：**仅保留「玩法印章 + 玩法名称 + 1 句定位短标 + 主按钮」**，严禁写商店金币数、秘术槽数、升星倍率、回合秒数、道体/丹药等具体规则（以防方案 D 迭代导致文案失真）：

| 玩法 | 印章 | 名称 | 唯一 1 句定位短标（定稿） | 主按钮文案 | 点击行为与门禁 |
| --- | --- | --- | --- | --- | --- |
| 单机游玩 | 爬塔 | 单机游玩 | AI 妖兽与妖王阶梯挑战，随时开打 | 开始爬塔 | `PassModeEntryGate(false)` 通过 → `MatchSub->StartMatch("solo")` |
| 随机匹配 | 匹配 | 随机匹配 | 异步真人镜像对抗，即时开局 | 开始匹配 | `PassModeEntryGate(false)` 通过 → `MatchSub->StartMatch("match")` |
| 双人对战 | 双人 | 双人对战 | 4 位房间码邀请好友实时 1v1 同桌 | 进入房间 | `PassModeEntryGate(true)` 通过 → 打开独立 `DuoRoomWidget` 并调 `FetchCurrentRoom()` |
| 演武测试 | 演武 | 演武测试 | 自由配装与权威战报验证沙盒 | 进入演武 | **不走联机登录/旧局门禁** → 直接 `SwitchScenario("Scenario.Default")` |

4. **底部状态提示栏（`TxtToast`）**：展示登录、改名、门禁拦阻、开局中、请求失败等反馈文案（正常松绿 / 报错朱砂）。

#### （2）边界与异常流程

- **未登录状态点击联机玩法（单机/匹配/双人）**：`PassModeEntryGate` 返回 `false`，底部提示“尚未连接服务端，正在尝试自动重连，请确认本地服务端已启动”，并自动触发一次 `LoginGuest()`（若当前无进行中请求）。
- **存在未完成对局时点击单机/匹配/双人**：`PassModeEntryGate` 返回 `false`，提示“检测到未完成对局，请先点击上方「继续对局」或「放弃旧局」”，并确保 `PanelResumeBanner` 可见。
- **单飞请求防连点**：`MatchSub->IsRequestInFlight() == true` 时点击开局/改名/重连应给出“请求处理中，请稍候”轻提示而不静默失效，防止连续点击触发 `BeginRequest skipped busy`。
- **演武测试离线可达**：即使未登录或存在未完成联机对局，仍允许点击「进入演武」直达 `Scenario.Default`（具体点开战调用 `/api/debug/simulate` 时的网络异常由 `WBP_BattleHUD::HandlePlaybackFailed` 兜底提示）。

---

### 4.2 独立双人好友房间界面（`UCleanSoftTissueDuoRoomWidget`，UIKey=`DuoRoom`）

- **视图 A（建房/进房 `PanelDuoEntry`）**：
  - 「创建房间」：`MatchSub->CreateDuoRoom(6, 60)`（规则参数保持与服务端默认值一致，面板内不堆砌长段规则说明）。
  - 「输入房码加入」：`InputDuoRoomCode`（限 4 位字母数字，自动 `TrimStartAndEnd().ToUpper()`，空输入本地拦截提示）+ `BtnJoinDuoRoom` → `MatchSub->JoinDuoRoom(Code)`。
- **视图 B（等待室 `PanelDuoWaiting`）**：
  - 展示房间码（`TxtDuoRoomCode`）+「复制房码」（`FPlatformApplicationMisc::ClipboardCopy` + 复制成功提示）。
  - 席位一（房主 `TxtDuoHostName`）与席位二（挑战者 `TxtDuoGuestName`，未入座显示“等待好友输入房间码加入...”）。
  - 状态提示 `TxtDuoRoomStatus`；「开始双人对决」按钮（仅 `Room.bIsHost == true` 可见，且仅 `Room.bCanStart == true` 可点击，调用 `MatchSub->StartDuoRoom()`）；「离开房间」按钮（`MatchSub->LeaveDuoRoom()`）。
- **关闭与切回行为**：
  - 点击右上角「关闭」仅隐藏弹窗（若仍在等待房内，后台 WS 与轮询保持存活，再次点击「双人对战」可直接恢复等待室视图）。
  - 收到 `RoomInfo.Status == "in_match"` 时自动隐藏弹窗，由 `ACleanSoftTissueScenarioLobby` 的唯一监听位统一推进切入 `Scenario.Match`。

---

### 4.3 独立战绩与历史战报界面（`UCleanSoftTissueHistoryWidget`，UIKey=`MatchHistory`）

- **结构**：完整承接原 `PanelHistoryModal` 的三块内容：
  1. 顶部随机匹配战绩统计横幅（积分、随机匹配局数与十胜数、小局胜负与胜率、当前/最高连胜、幽灵池份数）+「刷新战报」+「关闭」。
  2. 左栏：近期最多 6 条历史对局（模式标 `[单机爬塔]/[随机匹配]/[双人对战]`、终局结论、胜负/道心/回合、总战报数、「查看战报」选中态）。
  3. 右栏：选中对局的逐回合战报（每页 8 条 + 上/下一页翻页与页码显示；每条显示回合、胜负、对手名、对手来源、战报号与「重播」按钮）。
- **按需拉取规则（修复单飞锁竞态）**：
  - **禁止**在进入 `Lobby`、进入 `ModeHub` 或 `HandleAuthUpdated` 时自动调用 `MatchSub->FetchMatchHistory()`。
  - 仅在用户主动打开 `HistoryWidget`（且 `!MatchSub->IsRequestInFlight()`）或点击「刷新战报」时调用 `FetchMatchHistory()`。
- **重播跳转**：点击「重播」→ 调用 `MatchSub->BeginHistoryReplay(BattleId)` → 关闭 `HistoryWidget` → 切换至 `Scenario.Match`（播放完成后 `ACleanSoftTissueScenarioMatch::CompleteCurrentWatch()` 切回 `Scenario.Lobby`，落位至 `ModeHub`）。

---

### 4.4 三大核心解耦与不断链硬约束（`T-018` 必须严格遵守）

#### 约束 1：双人房客方自动进局的 `OnMatchStateUpdated → SwitchScenario("Scenario.Match")` 唯一监听位

- **问题根因**：双人房主开局后，客方通过 `UCleanSoftTissueMatchSubsystem::HandleWebSocketEvent("room_updated")`（`CleanSoftTissueMatchSubsystem.cpp:1187-1191`）及 3 秒兜底轮询 `HandleFallbackPollTick`（`.cpp:1372-1376`）触发 `RequestMatchSync(MatchId)`，进而广播 `OnMatchStateUpdated`。原代码由 `UCleanSoftTissueLobbyWidget::HandleMatchStateUpdated` 负责切场景；一旦拆分出 `ModeHub` 和 `DuoRoomWidget`，多处监听会导致重复切场景，漏监听会导致客方永久卡在等待室。
- **硬性架构方案**：
  - 将 `OnMatchStateUpdated` 的场景跳转监听**唯一收口到 `ACleanSoftTissueScenarioLobby`**（在 `OnEnter()` 绑定，在 `OnExit()` 解绑）。
  - `UCleanSoftTissueLobbyWidget`、`UCleanSoftTissueModeHubWidget`、`UCleanSoftTissueDuoRoomWidget` **均不再直接调用 `SwitchScenario("Scenario.Match")`（历史回放显式触发除外）**。
  - `ACleanSoftTissueScenarioLobby::HandleMatchStateUpdated` 判定逻辑：
    1. 若处于放弃旧局中间态（见约束 2），执行放弃闭环，不切场景；
    2. 若 `MatchModel.bHasActiveMatch` 为 `true` 且阶段不是 `Finished/Abandoned`，则关闭 `DuoRoom` / `History` 弹窗，记录返回落位为 `ModeHub`，并唯一执行 `SwitchScenario("Scenario.Match")`。

#### 约束 2：`bPendingAbandonForNewSolo` 放弃未完成旧局链路不断链

- **现状根因**：`UCleanSoftTissueMatchSubsystem::AbandonMatch()`（`CleanSoftTissueMatchSubsystem.cpp:601-620`）要求本地 `CurrentMatch.bHasActiveMatch == true`，但冷启动刚登录时仅 `UserProfile.ActiveMatchId` 非空、本地尚未拉取 `CurrentMatch`。
- **本轮（`T-018`，零碰 `MatchSubsystem` 与 `T-014` 零冲突）硬要求**：
  - 将原放弃状态标志重命名为清晰语义 `bPendingAbandonActiveMatch` 并收归 `ACleanSoftTissueScenarioLobby` 持有（供 `ModeHub` 触发 `RequestAbandonActiveMatch()`）。
  - 状态机完整路径：
    1. `ModeHub` 点击「放弃旧局」→ 调用 `ScenarioLobby->RequestAbandonActiveMatch(ActiveId)` → 置 `bPendingAbandonActiveMatch = true` → 调 `MatchSub->ResumeMatch(ActiveId)`；
    2. `ScenarioLobby::HandleMatchStateUpdated` 拦截回调：若 `Phase` 已是 `Abandoned/Finished`，则复位 `bPendingAbandonActiveMatch = false`、`MatchSub->ClearLocalMatchState()` 并通知 `ModeHub` 刷新视图与提示“旧对局已放弃”；否则立即续调 `MatchSub->AbandonMatch()`；
    3. **异常兜底**：在 `ScenarioLobby::HandleMatchRequestFailed` 及 `ScenarioLobby::OnExit` 中强制复位 `bPendingAbandonActiveMatch = false`，彻底杜绝请求失败后状态机卡死导致下次点「继续对局」反被误放弃。
- **后续优化（P2，待 `T-014` 合并后）**：可在 `UCleanSoftTissueMatchSubsystem` 新增 `AbandonMatchById(const FString& MatchId)` 直接发 `POST /api/match/abandon`，届时删除两段式状态机。

#### 约束 3：解除 `UCleanSoftTissueReturnLobbyOverlay` 反向依赖与演武返回路径

- 将 `UCleanSoftTissueReturnLobbyOverlay` 从 `Gameplay/Lobby/CleanSoftTissueLobbyWidget.{h,cpp}` 中移出，拆分为独立公共轻量控件（建议：`Public/Base/Support/UI/CleanSoftTissueReturnLobbyOverlay.h` 及对应 `.cpp`，或放于 `Gameplay/Default/`）；文案更新为「← 返回玩法」，点击仍切回 `Scenario.Lobby`（按 2.3 节规则自动落位至 `ModeHub`）。
- 解除 `Game/Source/CleanSoftTissue/Private/Gameplay/Default/CleanSoftTissueScenarioDefault.cpp:15` 对 `Gameplay/Lobby/CleanSoftTissueLobbyWidget.h` 的 `#include` 依赖。
- 实施 `T-018` 前检索确认无 `require` 引用后，清理 `Game/Source/CleanSoftTissue/Lua/UserWidget/Main/` 下的 3 个已停用空壳文件：`PageHome.lua`、`PageLoadout.lua`、`PageCodex.lua`。

---

## 5. 标题大厅四大轻量功能详细规格

### 5.1 设置面板（`Settings`）

#### （1）功能项、数值定义与默认值

| 分组 | 配置项 | 控件类型 | 初始值 | 单位与合法范围 | 实时生效与底层引擎接口 |
| --- | --- | --- | --- | --- | --- |
| 音频 | 主音量（`MasterVolume`） | 减/加步进按钮或滑块 + 百分比数字 + 静音切换 | `80` | `0~100`，单位 `%`，步进 `5` | 立即调用当前 World `FAudioDevice::SetTransientPrimaryVolume(MasterVolume / 100.0f)`（静音时传 `0.0f`） |
| 音频 | 背景音乐（`BgmVolume`） | 步进/滑块 + 百分比数字 | `80` | `0~100`，单位 `%`，步进 `5` | 持久化落盘并暴露给全局设置对象读取（注：现网 `Game/Content/Sound/` 仅有 `BGM_*.uasset`/`SFX_*.uasset`，尚无独立 SoundClass/SoundMix 资产，本轮不强造资产，后续音频管理器接入时直读本配置） |
| 音频 | 战斗音效（`SfxVolume`） | 步进/滑块 + 百分比数字 | `80` | `0~100`，单位 `%`，步进 `5` | 同上，持久化落盘并预留绑定口 |
| 画面 | 窗口模式（`WindowMode`） | 三段胶囊单选 | `无边框窗口` | `全屏(Fullscreen)` / `无边框窗口(WindowedFullscreen)` / `窗口化(Windowed)` | `UGameUserSettings::SetFullscreenMode(EWindowMode::Type)` |
| 画面 | 分辨率（`Resolution`） | 预设档位切换（左/右或下拉） | `1920×1080` | 预设 16:9：`1280×720`、`1600×900`、`1920×1080`、`2560×1440`；自动过滤高于当前桌面分辨率的档位 | `UGameUserSettings::SetScreenResolution(FIntPoint)`；仅「窗口化」模式可编辑，其余模式置灰并显示“跟随桌面” |
| 画面 | 垂直同步（`bVSyncEnabled`） | 开关按钮（开/关） | `开 (true)` | `bool` | `UGameUserSettings::SetVSyncEnabled(bool)` |
| 画面 | 帧率上限（`FrameRateLimit`） | 四段胶囊单选 | `60` | `30` / `60` / `120` / `不限(0)`，单位 `FPS` | `UGameUserSettings::SetFrameRateLimit(float)` |

#### （2）本地持久化数据结构建议

- **画面项**：直接复用 UE 原生 `UGameUserSettings::SaveSettings()` 写入 `Saved/Config/WindowsEditor/GameUserSettings.ini`（打包端 `Windows/GameUserSettings.ini`）。
- **音频项**：使用 `GConfig` 写入 `GGameUserSettingsIni` 的专用 Section `[CleanSoftTissue.AudioSettings]`（无需引入额外 JSON 写盘或 SaveGame 蓝图），示例：

```ini
[CleanSoftTissue.AudioSettings]
MasterVolume=80
BgmVolume=80
SfxVolume=80
bMuted=False
```

- **启动自动加载**：在 `ACleanSoftTissueScenarioLobby::OnEnter()`（首次冷启动仅执行一次）或新建轻工具类 `FCleanSoftTissueUserSettingsHelper::LoadAndApplyAudioSettings(UWorld*)` 中读取并应用 `MasterVolume` / `bMuted`，确保重开客户端配置不丢失。

#### （3）正常流程与异常边界

- **正常流程**：打开弹窗 → 读取当前已落盘值快照为 `SavedSnapshot` 与编辑态 `DraftSettings` → 玩家调节音频可即时试听主音量变化 → 点击「应用并保存」执行 `ApplySettings(false)`、`SaveSettings()` 并落盘音频配置，底部提示“设置已保存”。
- **恢复默认**：点击「恢复默认」→ 将 `DraftSettings` 重置为上表全部默认初始值并立即应用且落盘，提示“已恢复默认设置”。
- **取消/关闭未保存**：点击右上角「关闭」或按 `Esc` 时，若 `DraftSettings != SavedSnapshot`，自动回滚主音量至 `SavedSnapshot` 并丢弃未保存画面草稿。
- **PIE 编辑器边界**：在 `World->IsPlayInEditor()` 为 `true` 时，调节窗口模式/分辨率仍保存配置，但跳过可能干扰编辑器窗口的强制全屏调用，并在画面区底部显示微标签“窗口模式与分辨率在独立客户端中完整生效”，严禁崩溃或把编辑器视口拉变形。
- **超高/超低屏幕分辨率边界**：若运行机桌面分辨率小于 `1280×720`，则至少保留当前桌面分辨率作为唯一可选档位，避免分辨率列表为空。

---

### 5.2 公告面板（`Announcements`）

#### （1）本地 JSON 配置文件路径与数据结构

- **建议文件路径**：`Game/Config/Announcements.json`（UTF-8 无 BOM；后续打包需在 `DefaultGame.ini` 核对 `Config/` 已随包体打入，或由程序通过 `FPaths::ProjectConfigDir() / TEXT("Announcements.json")` 读取）。
- **数据结构定义**：

| 字段 | 类型 | 必填 | 约束与说明 |
| --- | --- | --- | --- |
| `schema_version` | `int` | 是 | 固定 `1`，用于后续结构升级校验 |
| `updated_at` | `string` | 否 | 公告集最后更新日期（`YYYY-MM-DD`） |
| `items` | `array<object>` | 是 | 公告条目数组；客户端加载后按 `pinned` 降序、同级按 `date` 降序排列 |
| `items[].id` | `string` | 是 | 唯一条目标识（如 `"ann_20261208_01"`） |
| `items[].tag` | `string` | 是 | 分类标签，限定 `"版本更新"` / `"玩法指引"` / `"系统通知"` |
| `items[].title` | `string` | 是 | 公告标题，建议 `<= 24` 个汉字，超出截断不撑破卡片 |
| `items[].date` | `string` | 是 | 发布日期（`YYYY-MM-DD`） |
| `items[].pinned` | `bool` | 否 | 是否置顶，默认 `false`；置顶条目显示「置顶」徽标 |
| `items[].summary` | `string` | 否 | 列表页 1 行摘要（建议 `<= 36` 字） |
| `items[].body` | `string` | 是 | 正文内容，支持 `\n` 分段，右侧支持垂直滚动阅读 |

#### （2）首版默认公告内容（`Game/Config/Announcements.json` 蓝本，供 `T-018` 落盘）

```json
{
  "schema_version": 1,
  "updated_at": "2026-12-08",
  "items": [
    {
      "id": "ann_20261208_01",
      "tag": "版本更新",
      "title": "青岚标题大厅焕新与玩法入口重构",
      "date": "2026-12-08",
      "pinned": true,
      "summary": "大厅回归纯粹主界面，四大玩法收拢至独立玩法选择页。",
      "body": "道友你好：\n\n本次更新对主界面与入口结构进行了全面整理：\n1. 标题大厅现已精简为「开始游戏 / 设置 / 公告 / 关于 / 退出游戏」，启动体验更清爽。\n2. 点击「开始游戏」即可进入独立玩法选择界面，单机游玩、随机匹配、双人对战与演武测试均支持一键直达，不再经过多余的二级确认屏。\n3. 战报历史回放与双人好友房间已拆分为独立界面，局内结算返回也更顺手。\n\n祝各位道友论剑顺遂！"
    },
    {
      "id": "ann_20261208_02",
      "tag": "玩法指引",
      "title": "轻联网模式与本机联调说明",
      "date": "2026-12-08",
      "pinned": false,
      "summary": "单机爬塔、随机匹配与双人房均由权威服务端结算并支持断线续局。",
      "body": "联机体验提示：\n\n1. 开发阶段运行单机游玩、随机匹配、双人对战及战报回放前，请先启动本地服务端（Server/scripts/run_local.bat）。\n2. 若对局中途意外退出，重新进入玩法选择界面后可通过顶部横幅一键「继续对局」恢复进度。\n3. 演武测试沙盒支持离线进入配装台，点击开战时直连权威战斗模拟器生成战报演出。"
    },
    {
      "id": "ann_20261208_03",
      "tag": "系统通知",
      "title": "战斗构筑大改版前瞻：道体派生与动态堆栈",
      "date": "2026-12-08",
      "pinned": false,
      "summary": "开局道体三选一、双面丹药与五单位动态堆栈正在稳步推进中。",
      "body": "后续版本预告：\n\n1. 第一期将上线开局「道体」三选一属性派生体系、正负双面丹药与商店阶段触发秘术，大幅拓展单局构筑取舍深度。\n2. 第二期将开放至多五单位动态堆栈战列、常驻灵宠独立参战与场内召唤溢出机制。\n\n敬请期待后续更新公告！"
    }
  ]
}
```

#### （3）交互流程与异常边界

- **正常流程**：打开公告弹窗 → 读取 `Game/Config/Announcements.json` → 按 `pinned` 与 `date` 排序 → 默认选中第 1 条在正文区显示标题、分类标签、日期与滚动正文；点击左侧其他条目切换右侧正文并高亮选中行。
- **异常与边界**：
  - 文件不存在、无法读取或 JSON 解析失败：不崩溃、不弹窗报错，记录 1 条 `print(UI, Warning, ...)` 日志，并在正文区展示友好空态「暂无公告，敬请期待后续更新。」。
  - `items` 为空数组：展示同上友好空态。
  - 单条公告缺少可选字段（`summary`、`pinned`、`tag`）：以安全默认值兜底（`pinned=false`、`tag="通知"`）。
  - 正文超长（>20 行）：正文区必须置于 `UScrollBox` 内支持鼠标滚轮滚动，严禁文字溢出裁剪。

---

### 5.3 关于面板（`About`）

#### （1）信息展示结构

| 信息块 | 内容来源与默认值 | 说明 |
| --- | --- | --- |
| 游戏主标识与名称 | 图标 + `清风剑域 · 灵宠论剑`（`CleanSoftTissue`） | 与标题大厅品牌名保持统一 |
| 版本与构建信息 | 优先读取 `GGameIni` 中 `[/Script/EngineSettings.GeneralProjectSettings] ProjectVersion`；为空时回退 `v0.1.0-alpha`；同时拼接引擎版本 `Unreal Engine 5.8`（非 Shipping 构建追加 `DebugGame` / `Development`） | 严禁写死与引擎不符的版本号 |
| 游戏简介 | `单人独立开发 · 轻联网 2D 修仙策略构筑对战游戏。` | 一句话定位，不罗列玩法数值 |
| 制作与技术鸣谢 | `开发制作：CleanSoftTissue Studio（独立开发）`<br>`引擎与框架：Unreal Engine 5.8 / UnLua / Spine2D Runtime`<br>`联机服务端：Go + SQLite 权威轻服务端架构` | 清晰分组，支持滚动扩展 |
| 版权底注与操作 | `© 2026 CleanSoftTissue. All Rights Reserved.` + 底部「关闭」按钮 | 纯本地只读，离线 100% 正常打开 |

---

### 5.4 退出游戏二次确认（`QuitConfirm`）

- **触发入口**：标题大厅「退出游戏」按钮（`BtnQuitGame`）。
- **弹窗内容**：
  - 标题：`退出游戏`
  - 正文提示：`确认退出《清风剑域 · 灵宠论剑》吗？未完成的联机对局进度将保留在服务端，下次登录可继续。`
  - 按钮区：「取消」（左侧次级白底描边按钮，默认安全选项）+ 「确认退出」（右侧朱砂主色按钮）。
- **执行与边界**：
  - 点击「取消」或按 `Esc`：仅关闭弹窗，回到标题大厅。
  - 点击「确认退出」：置防重入标记 `bQuitRequested = true`（防双击）→ 调用 `UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false)`。
  - PIE 编辑器实测：能正常退出当前 PIE 会话且不引发编辑器断言或残留 Widget 崩溃。

---

## 6. 依赖事项与方案 D（`T-014`）零冲突边界

### 6.1 依赖与协同事项

| 依赖方 | 依赖内容 | 说明 |
| --- | --- | --- |
| `T-017`（小美术） | `Docs/Lobby_UI_Visual_Spec.md` | 提供标题大厅、4 轻量弹窗、独立玩法选择界面的精确坐标、尺寸、色板映射及 Logo/背景资产实查与缺失兜底方案，`T-018` 按 `T-016`（逻辑/交互）+ `T-017`（布局/视觉）双文档施工。 |
| `T-018`（小程序） | 代码落盘与编译验证 | 按本规格拆分 Widget、落盘 `Game/Config/Announcements.json`、解除 `ReturnLobbyOverlay` 反向依赖、刷新架构看板并跑通 `Tools\build.bat`。 |
| 现有共享样式库 | `Public/Base/Support/UI/CleanSoftTissueUIStyle.h` | 只复用常量与画刷工厂，如需增补样式工具函数采用纯增量方式，严禁破坏 `CleanSoftTissueShopWidget` 已用签名。 |

### 6.2 与方案 D Phase 1 `T-014`（UE 客户端增量）零冲突边界核验

| 对比维度 | 方案 D Phase 1（`T-014`）范围 | 本次大厅重构（`T-018`）范围 | 冲突判定 |
| --- | --- | --- | --- |
| **UI 所属场景** | `Scenario.Match`（`MatchShop` 商店备战与道体选卡） | `Scenario.Lobby`（`Lobby` / `ModeHub` / `DuoRoom` / `MatchHistory`）与 `Scenario.Default`（返回浮标） | **零容器冲突** |
| **修改的既有源码** | `CleanSoftTissueConfigRows.h`、`CleanSoftTissueMatchTypes.h`、`CleanSoftTissueMatchSubsystem.{h,cpp}`、`CleanSoftTissueShopWidget.{h,cpp}`、`CleanSoftTissueBattleReplayTypes.h` | `CleanSoftTissueLobbyWidget.{h,cpp}`、`CleanSoftTissueScenarioLobby.{h,cpp}`、`CleanSoftTissueScenarioDefault.cpp`（解除 include）及新增独立 Widget 文件、`Game/Config/Announcements.json` | **零文件冲突（100% 可并行）** |
| **严格禁止碰触的跨边界文件** | — | `T-018` **严禁修改** `CleanSoftTissueMatchSubsystem.{h,cpp}`、`CleanSoftTissueMatchTypes.h`、`CleanSoftTissueShopWidget.{h,cpp}` 及 `Game/Config/Csv/*` | 确保双线合并零冲突 |

*(注：若在 `T-014` 合并前保持不改 `CleanSoftTissueShopWidget.cpp`，则双人结算点「再来一局」仍自动切回 `Scenario.Lobby` 并落位至 `ModeHub`，完全可用；如需直拉 `DuoRoom`，可排在 `T-014` 合并后补 3 行意图标记。)*

---

## 7. 验收标准与测试用例草案

以下用例供 `T-018` 开发自测及负责人进 UE5.8 编辑器实测验收：

| 编号 | 验收模块 | 操作步骤 | 预期结果（通过标准） |
| --- | --- | --- | --- |
| AC-01 | 标题大厅红线 | 启动 PIE 进入游戏首屏 | 仅显示游戏 Logo/图标与标题、开始游戏、设置、公告、关于、退出游戏与版本角标；**绝无** 4 玩法大卡、模式选择屏、道号输入框、联机状态、随机匹配积分、续局横幅、双人房、战报入口或任何商店/战斗细则文案。 |
| AC-02 | 弹窗互斥与遮罩 | 在标题大厅依次点击设置/公告/关于/退出游戏，并测试 `Esc` 与点击空白遮罩 | 任一时刻仅 1 个弹窗可见；弹窗打开时无法穿透点击底层标题按钮；点击「关闭/取消」或按 `Esc` 正常关闭。 |
| AC-03 | 设置-音频实时与持久化 | 打开设置，将主音量调至 `30%` 并点「应用并保存」，关闭重启 PIE 后再打开设置 | 调节时主音量立即生效；重启后设置页仍回显 `30%`，且 BGM/SFX 音量值成功保留；点击「恢复默认」回到 `80%` 并落盘。 |
| AC-04 | 设置-未保存回滚与 PIE 降级 | 打开设置改主音量与窗口模式但不点保存直接点「关闭」；在 PIE 中测试切窗口模式 | 未保存关闭时主音量回滚至上次保存值；PIE 中操作窗口模式/分辨率不崩溃、不变形，且有清晰提示。 |
| AC-05 | 公告-正常阅读 | 打开公告面板，点击左侧不同公告条目并滚动长正文 | 正确读取 `Game/Config/Announcements.json`，置顶公告排第一并带置顶标，切换条目刷新右侧标题/日期/正文，长文本可顺畅滚动。 |
| AC-06 | 公告-异常兜底 | 临时将 `Announcements.json` 改名缺失或填入非法 JSON 后打开公告 | 客户端不崩溃，正文区显示「暂无公告，敬请期待后续更新。」并输出警告日志。 |
| AC-07 | 关于面板 | 离线状态下打开「关于」 | 正确展示游戏名、版本号（含兜底值）、引擎版本、简介与鸣谢信息，无空字段或乱码。 |
| AC-08 | 退出二次确认 | 点击「退出游戏」→ 点「取消」；再点「退出游戏」→ 点「确认退出」 | 点「取消」停留在标题大厅；点「确认退出」干净退出 PIE/客户端进程，无崩溃或报错。 |
| AC-09 | 开始游戏与返回标题 | 标题大厅点「开始游戏」→ 进入玩法选择界面 → 点左上角「返回标题」 | 顺畅切至独立 `ModeHub`；点「返回标题」回到纯标题大厅且不残留 `DuoRoom`/`History` 弹窗。 |
| AC-10 | 4 玩法一键直达与短文案 | 在 `ModeHub` 检查 4 张玩法卡片文案并分别点击单机/随机匹配/双人/演武 | **彻底无 `PanelModeSelect` 二级确认屏**；每张卡仅有名称 + 1 句定位短标；单机/匹配直进 `Scenario.Match`，双人直开独立 `DuoRoomWidget`，演武无视联机门禁直进 `Scenario.Default`。 |
| AC-11 | 门禁与断线续局/放弃 | 1）未启服务端点单机；2）开启单机对局后返回 `ModeHub` 点「随机匹配」；3）点「继续对局」；4）另开旧局返回后点「放弃旧局」 | 1）门禁拦截并提示重连；2）门禁拦截并提示使用上方续局横幅；3）正常回到旧局商店；4）`bPendingAbandonActiveMatch` 完整执行放弃，横幅消失且可立即新开局，**不会误跳进旧局**；请求失败时状态标记正确复位。 |
| AC-12 | 双人房独立化与客方自动进局 | 本机双开两个 PIE：A 进 `ModeHub` 点双人建房并复制 4 位房码；B 进 `ModeHub` 点双人输码入座；A 点「开始双人对决」 | 房码复制、席位实时刷新正常；A 开局后 A、B 均通过 `ScenarioLobby` 唯一监听位同步切入 `Scenario.Match`，无卡死、无重复切换。 |
| AC-13 | 战报历史按需拉取与重播 | 登录后立刻在 `ModeHub` 点单机开局；另在 `ModeHub` 点「战报历史」翻页并重播一场历史战报，播完点返回 | 登录后不再自动发 `FetchMatchHistory` 抢占单飞锁，开局点击零吞操作；打开 `HistoryWidget` 正常拉取统计与翻页；点击「重播」正常播放，播完返回 `ModeHub`。 |
| AC-14 | 演武返回与解耦核验 | 从 `ModeHub` 进演武测试，点右上角「← 返回玩法」；检查 `CleanSoftTissueScenarioDefault.cpp` 头文件引用 | 顺畅返回 `ModeHub`；`CleanSoftTissueScenarioDefault.cpp` 已不再 `#include "Gameplay/Lobby/CleanSoftTissueLobbyWidget.h"`；3 个空壳 Lua 已清理且无报错。 |
| AC-15 | 工程与并行冲突核验 | 执行 `Tools\build.bat` 编译、运行 `python Docs/Architecture/architecture_board.py` 并核对 `git status --short` | `CleanSoftTissueEditor Win64 DebugGame` 编译 0 错；零触碰 `Game/Plugins/`、零触碰 `T-014` 所属源码文件（`ShopWidget`、`MatchSubsystem`、`MatchTypes` 等）。 |

---

## 8. 待确认问题

无。负责人已拍板最终方案 **A A A**，本规格可直接交付 `T-017` 对齐与 `T-018` 施工。
