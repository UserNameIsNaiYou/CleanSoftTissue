# 大厅 UI 与玩法选择界面视觉与布局规范（T-017）

- **适用范围**：`Scenario.Lobby` 下的纯标题大厅（`UCleanSoftTissueLobbyWidget` 瘦身后）、四大轻量功能弹窗（设置 / 公告 / 关于 / 退出确认）、独立「玩法选择界面」及其附属入口。
- **技术约束**：纯 C++ UMG 原生控件树（`WidgetTree->ConstructWidget` / `RebuildWidget()` / `BuildWidgetTree()`）+ `Game/Source/CleanSoftTissue/Public/Base/Support/UI/CleanSoftTissueUIStyle.h` 样式体系。
- **设计定位**：严格遵循“纯游戏主界面大厅”原则——标题大厅仅承载品牌标识、开始游戏、设置、公告、关于、退出游戏与版本角标，**不呈现任何玩法规则、商店数值、双人房状态、单模式战绩或续局横幅**。
- **画布与坐标双标约定**：
  - 视觉基准分辨率为 **1920×1080**（16:9）；
  - C++ 控件树实际画布沿用 `CleanSoftTissueUIStyle::CanvasWidth × CanvasHeight` = **2560×1440**（等比 `×4/3`，外层通过 `UScaleBox(EStretch::ScaleToFit)` + `USizeBox(2560, 1440)` 自动适配任意 PIE / 窗口尺寸）。
  - 下文所有尺寸与坐标均采用 **`1920×1080` 基准值 / `2560×1440` C++ 实填值（`Pos`, `Size`）** 双标，程序施工可直接取 `2560×1440` 数值写入 `Place(...)`。

---

## 一、仓库现有视觉资产只读实查与缺失清单

已对 `H:/CleanSoftTissue/CST/Game/Content/Art/`、`Game/Build/` 及 `XDDQ/art/` 完成实查，结果如下：

### 1.1 现有可用资产清单（精确路径与分辨率）

| 类别 | 仓库精确路径（及 UE 资源路径） | 实测分辨率 | 视觉特征与拟用位置 |
| --- | --- | --- | --- |
| **全屏背景图** | `Game/Content/Art/ui/ui_bg_qianli.png`<br>（`/Game/Art/ui/ui_bg_qianli.ui_bg_qianli`） | **2560×1440** | 宋风青绿山水插画（`#F4F2EC` 宣纸底色、左侧竹影、远山亭台、右上弱水印“千里江山”）。**可用于纯标题大厅全屏背景**，建议叠加浅宣纸半透遮罩保证左侧标题与按钮对比度 |
| **主视觉圆环底台** | `Game/Content/Art/ui/ui_enso_stage.png`<br>（`/Game/Art/ui/ui_enso_stage.ui_enso_stage`） | **960×960** | 墨绿圆相笔刷 + 薰香炉石台 + 顶部“子·丑·寅·卯·辰·巳”点阵。可用于标题大厅右侧主视觉氛围底衬（在完整立绘缺失前承接主角与灵宠组合） |
| **朱砂印章框** | `Game/Content/Art/ui/ui_seal_frame.png`<br>（`/Game/Art/ui/ui_seal_frame.ui_seal_frame`） | **128×128** | 微倾朱砂双边方印框（`#C4543E`）。可用于标题大厅左上/左中品牌印章底框（替代纯色圆点“论剑”） |
| **圆形徽框（青绿/朱砂）** | `Game/Content/Art/ui/ui_circle_frame_qinglu.png`<br>`Game/Content/Art/ui/ui_circle_frame_seal.png` | **160×160** | 青绿+金 / 朱砂+金双环圆框。可用于占位游戏图标徽章外框或玩法卡头标 |
| **卷轴/面板九宫格底板** | `Game/Content/Art/ui/ui_scroll_panel_light.png`<br>`Game/Content/Art/ui/ui_scroll_panel_qinglu.png`<br>`Game/Content/Art/ui/ui_scroll_panel_cinnabar.png`<br>`Game/Content/Art/ui/ui_silk_veil_card.png` | **256×256** | 宣纸/青绿/朱砂细边装饰底板；当前 C++ 原生界面已统一采用 `CleanSoftTissueUIStyle` 矢量圆角画刷（`MakeCardBrush` / `MakeSubCardBrush`），可按需保留为次级装饰或统一矢量圆角保证锐度 |
| **装饰底纹（备选）** | `Game/Content/Art/ui/ui_octagon_window.png`（960×880）<br>`Game/Content/Art/ui/ui_fan_halo.png`（520×520） | 960×880<br>520×520 | 八角窗棂框与扇形光晕，仅作大厅右侧主视觉备选衬底 |
| **功能小图标（现有 4 枚）** | `Game/Content/Art/ui/ui_ico_home.png`<br>`Game/Content/Art/ui/ui_ico_battle.png`<br>`Game/Content/Art/ui/ui_ico_codex.png`<br>`Game/Content/Art/ui/ui_ico_loadout.png` | **96×96** | 现有 4 枚图标用于商店兜底与旧主页页签：`ui_ico_battle` 可复用为「开始游戏 / 玩法」小图标，其余 3 枚不适合直接代指「设置 / 公告 / 关于 / 退出」 |
| **角色/灵宠帧图（临时主视觉）** | `Game/Content/Art/frames/players/140501/idle/0000.png`<br>`Game/Content/Art/frames/pets/111001/stand/0000.png`<br>（另 `XDDQ/art/01_player/appearance/` 含 `140501`–`140708` 造型） | **512×512** | 透明底手绘主角与九尾灵狐静帧。**注意**：原生分辨率为 512×512，在 2560×1440 画布上展示尺寸不得超过 512×512（1920×1080 下 ≤384×384），避免放大发虚 |

> **C++ 加载方式提示**：`DefaultGame.ini` 已配置 `+DirectoriesToAlwaysStageAsNonUFS=("Art")`，同时 `Game/Content/Art/ui/*.uasset` 也已入库。推荐优先通过 `LoadObject<UTexture2D>(nullptr, TEXT("/Game/Art/ui/xxx.xxx"))` 加载；磁盘 PNG 备选可用 `UCleanSoftTissueCommonLibrary::SetImageBrushFromPNG`。

### 1.2 缺失资产清单与补产规范（本轮不生成图片，先用程序降级方案）

| 编号 | 缺失资产 | 用途 | 补产规格建议 | 本轮 C++ 占位 / 降级方案 |
| --- | --- | --- | --- | --- |
| **M-1** | **游戏主标题 Logo（Wordmark）**<br>`T_UI_GameLogo.png` | 标题大厅主视觉区核心标题（含“清风剑域 · 灵宠论剑”书法艺术字与副印组合） | `1024×320` px，透明背景 PNG，sRGB，主字 `#1B2420` 浓墨书法体 + `#C4543E` 朱砂印章点缀 | 使用 `ui_seal_frame.png`（叠加“论剑”`UTextBlock`）+ 主标题 `UTextBlock`（特大号 `FontSizeDisplay` 或 `56pt`）+ 副标 `UTextBlock` 组合排版 |
| **M-2** | **游戏品牌图标 / 应用图标**<br>`T_UI_GameIcon.png` & `Application.ico` | 标题大厅品牌角标、关于弹窗图标、Windows 打包图标（当前 `Game/Build/` 无 `.ico`） | PNG：`512×512` px 圆角/圆形兼容构图；Windows ICO：含 `256/128/64/48/32/16` 多尺寸 | 关于弹窗与大厅品牌徽标使用 `ui_circle_frame_qinglu.png`（160×160）居中嵌套 `frames/pets/111001/stand/0000.png` 或朱砂印章徽标 |
| **M-3** | **标题大厅专属主视觉立绘**<br>`T_UI_LobbyKeyArt.png` | 标题大厅右侧大画幅视觉焦点（剑修主角与灵宠并立意境图） | `1080×1080` 或 `1200×1200` px，透明底 PNG，青绿水墨风格与 `ui_bg_qianli` 融合 | 组合 `ui_enso_stage.png`（960×960）+ 主角 `140501/idle/0000.png`（440×440）+ 灵宠 `111001/stand/0000.png`（260×260），严格控制在 1:1 像素内 |
| **M-4** | **大厅功能图标组（4 枚）**<br>`T_UI_Ico_Settings.png`<br>`T_UI_Ico_Notice.png`<br>`T_UI_Ico_About.png`<br>`T_UI_Ico_Exit.png` | 设置、公告、关于、退出按钮左侧辅助图标（提升扫视速度） | `96×96` px，单色扁平线稿（`#1B2420` / `#2C6B57`），1.5px 等宽圆角描边 | 本轮纯文本胶囊按钮（`设置` / `公告` / `关于` / `退出游戏`），主按钮「开始游戏」可前置 `ui_ico_battle.png` 或纯文本居中 |
| **M-5** | **启动闪屏图**<br>`Game/Content/Splash/Splash.bmp` | 打包后启动加载画面（非大厅内必须，打包期补齐） | `1200×675` 或 `1920×1080` BMP | 暂沿用引擎默认 |

---

## 二、视觉基调与 `CleanSoftTissueUIStyle.h` 样式映射表

严格复用 `CleanSoftTissueUIStyle.h` 现有命名空间常量，不引入冲突色系：

| 语义角色 | `CleanSoftTissueUIStyle` 常量 | 色值 / 数值 | 本规范应用说明 |
| --- | --- | --- | --- |
| 全屏画布底 | `CanvasColor` | `#F4F2EC` | 宣纸暖白底层（底图 `ui_bg_qianli` 下垫） |
| 卡片底 / 次级底 | `Card` / `CardSub` | `#FFFFFF` / `#FAF9F5` | 弹窗主卡片、次级面板与玩法卡底色 |
| 边框描边 | `Line` / `LineStrong` | `#E6E4DC` / `#D4D1C6` | `HairlineWidth (1.5f)` 常规边框、`EmphasisWidth (2.0f)` 强调边框 |
| 主文字 / 辅文字 / 微字 | `Ink` / `InkMid` / `InkDim` | `#1B2420` / `#5C6762` / `#8B9791` | 主标题与正文、说明文案、版本号与占位提示 |
| 主交互色（松绿） | `Green` / `GreenHover` / `GreenPress` / `GreenLight` / `GreenLine` | `#2C6B57` / `#347A63` / `#1F4F40` / `#E7F1EC` / `#CFE0D8` | 「开始游戏」主 CTA、保存设置、卡片选中高亮 |
| 警示 / 退出色（朱砂） | `Vermilion` / `VermilionHover` / `VermilionLight` | `#C4543E` / `#D4614A` / `#F7E9E5` | 朱砂印章、「退出游戏」危险描边按钮、断线/错误提示 |
| 强调金 | `Gold` / `GoldText` / `GoldLight` | `#C9A227` / `#8A6D12` / `#F7F0DA` | 公告置顶徽标、未完成对局恢复横幅 `MakeGoldCardBrush()` |
| 弹窗遮罩 | `Scrim` | `RGBA(27, 36, 32, 112/255 ≈ 44%)` | 4 类轻量弹窗全屏半透遮罩 |
| 圆角档位 | `CardRadius` / `SubRadius` / `PillRadius(H)` | `35.0f` / `21.0f` / `H * 0.5f` | 主弹窗与大卡用 35px，内嵌子区用 21px，按钮与输入栏用全胶囊 |
| 字号档位 | `FontSizeDisplay` / `Hero` / `Title` / `Body` / `Caption` / `Micro` | `38 / 28 / 20 / 16 / 14 / 12` | 注意：UE Slate `FSlateFontInfo.Size` 与 `2560×1440` 画布配套使用 |

> **注（大号展示字说明）**：标题大厅主游戏名若纯文本占位，可在 `CleanSoftTissueLobbyWidget.cpp` 局部使用 `56`（对应 1080p 下 `42pt`），或直接调用 `UiStyle::FontSizeDisplay`（`38`）以保持绝对统一；如需扩展可在 `CleanSoftTissueUIStyle.h` 新增 `FontSizeBanner = 52`。

---

## 三、纯标题大厅视觉布局（`PanelTitleLobby`）

### 3.1 构图策略（1920×1080 基准 / 2560×1440 实现）

采用 **“非对称左文右画（Left Editorial Stack + Right Zen Stage）”** 构图，呼应 `v3-d-bento.html` 留白气质，同时彻底清空玩法内容：
- **底层（ZOrder=0~1）**：全屏 `CanvasColor (#F4F2EC)` + 铺满 `ui_bg_qianli.png`（2560×1440，建议 `ColorAndOpacity = FLinearColor(1, 1, 1, 0.85f)`），左侧叠一层轻宣纸渐变/半透柔光遮罩卡片（`MakeRoundedBrush(FLinearColor(0.957f, 0.949f, 0.925f, 0.72f), 0)` 或左栏轻底卡），保证文字绝对清晰。
- **左区（主视觉标题 + 垂直/矩阵菜单区）**：占据画布左侧安全区（1080p `X=84, W=540` / 1440p `X=112, W=720`），自上而下依次为：
  1. **品牌标识区**：朱砂方印 `ui_seal_frame`（内嵌“论剑”）+ 游戏 Logo / 主标题「清风剑域 · 灵宠论剑」+ 一句意境副标「青岚水墨 · 灵宠同行」。
  2. **主按钮区（强弱层级分明）**：
     - **一级主 CTA「开始游戏」**：通栏松绿实心胶囊大按钮，高度明显大于次级按钮（1080p `68px` / 1440p `90px`），成为全屏唯一强色重心；
     - **二级功能组（2×2 网格）**：「设置」、「公告」、「关于」、「退出游戏」——前 3 项采用白底描边幽灵按钮（`AddGhostButton` 样式），「退出游戏」采用朱砂描边按钮（`AddDangerOutlineButton` 样式），避免与主 CTA 抢焦点。
- **右区（主视觉画幅）**：右侧留白展示区（1080p `X=720, Y=120, W=1080, H=840` / 1440p `X=960, Y=160, W=1440, H=1120`）：
  - 居中放置 `ui_enso_stage.png`（1080p `660×660` / 1440p `880×880`），环内组合主角 `140501/idle/0000.png` 与灵宠 `111001/stand/0000.png`（两者均控制在原生 `512×512` 以内不放大），营造“人宠静立于禅意圆相中”的主界面氛围。
- **角落信息**：
  - **右下角版本角标**：纯文字弱色标签（`v0.x.x · Build ...`），`FontSizeMicro (12)` 或 `FontSizeCaption (14)`，`InkDim (#8B9791)`，右对齐；
  - **右上角（可选极简角标）**：不放任何服务器/战绩/改名控件！仅预留极简「新公告提示小点」（若当天有未读公告，公告按钮右上角可挂 `12×12` 朱砂小圆点 `MakeCircleBrush(16.0f, UiStyle::Vermilion)`）。

### 3.2 纯标题大厅精确坐标与控件规范表

| 控件逻辑名 | 控件类型 | 1920×1080 基准 (X, Y, W, H) | 2560×1440 C++ 实填 (X, Y, W, H) | ZOrder | 样式与视觉规范（映射 `CleanSoftTissueUIStyle`） |
| --- | --- | --- | --- | --- | --- |
| `ImgTitleBg` | `UImage` | `(0, 0, 1920, 1080)` | `(0, 0, 2560, 1440)` | 0 | 加载 `/Game/Art/ui/ui_bg_qianli`，`ColorAndOpacity=(1,1,1,0.85)` |
| `ImgLeftWash` | `UImage` | `(40, 80, 620, 920)` | `(53, 107, 827, 1226)` | 1 | `MakeRoundedBrush(FLinearColor(0.96f,0.95f,0.92f,0.78f), CardRadius, Line, HairlineWidth)` 柔光托底卡 |
| `ImgBrandSeal` | `UImage` | `(96, 150, 72, 72)` | `(128, 200, 96, 96)` | 2 | 加载 `ui_seal_frame`（或 `MakeCircleBrush(96, Vermilion)`） |
| `TxtBrandSeal` | `UTextBlock` | `(96, 150, 72, 72)` | `(128, 200, 96, 96)` | 3 | `TEXT("论剑")`，`FontSizeTitle(20)`，朱砂 `Vermilion`（配 `ui_seal_frame`）或 `Card`（配实心印）居中 |
| `ImgGameLogo` *(预留)* | `UImage` | `(186, 140, 420, 130)` | `(248, 187, 560, 173)` | 2 | 缺图前 `Collapsed`，由下方 `TxtGameTitle` 占位 |
| `TxtGameTitle` | `UTextBlock` | `(96, 246, 510, 64)` | `(128, 328, 680, 86)` | 3 | `TEXT("清风剑域 · 灵宠论剑")`，字号 `48`（或 `FontSizeDisplay`），颜色 `Ink` |
| `TxtGameSubtitle` | `UTextBlock` | `(96, 316, 510, 32)` | `(128, 421, 680, 43)` | 3 | `TEXT("青岚水墨 · 轻联网策略对弈")`，`FontSizeBody(16)`，颜色 `InkMid` |
| `HairlineTitleSep` | `UImage` | `(96, 372, 510, 1.5)` | `(128, 496, 680, 1.5)` | 3 | `AddHairline`（`Line` 颜色） |
| `BtnStartGame` | `UButton` | `(96, 420, 510, 68)` | `(128, 560, 680, 90)` | 4 | **主 CTA**：`AddPrimaryButton`（`Green`/`GreenHover`/`GreenPress`，文字 `Card`，`FontSizeHero(28)` 或 `24`），胶囊圆角 `45.0f` |
| `BtnSettings` | `UButton` | `(96, 516, 245, 52)` | `(128, 688, 327, 70)` | 4 | `AddGhostButton`（`Card` / `GreenLight` 悬停 / `LineStrong` 描边，文字 `Ink`，`FontSizeTitle(20)`） |
| `BtnAnnouncements` | `UButton` | `(361, 516, 245, 52)` | `(481, 688, 327, 70)` | 4 | `AddGhostButton` 同上；右上角可选 `16×16` 朱砂新公告圆点 |
| `BtnAbout` | `UButton` | `(96, 588, 245, 52)` | `(128, 784, 327, 70)` | 4 | `AddGhostButton` 同上 |
| `BtnQuitGame` | `UButton` | `(361, 588, 245, 52)` | `(481, 784, 327, 70)` | 4 | `AddDangerOutlineButton`（`Card` 底 / `VermilionLight` 悬停 / `Vermilion` 描边与文字，`FontSizeTitle(20)`） |
| `TxtVersion` | `UTextBlock` | `(96, 932, 510, 24)` | `(128, 1243, 680, 32)` | 3 | 版本号角标，`FontSizeCaption(14)`，`InkDim`，左对齐 |
| `ImgEnsoStage` | `UImage` | `(930, 210, 660, 660)` | `(1240, 280, 880, 880)` | 2 | 加载 `ui_enso_stage`，居中于右区 |
| `ImgHeroKeyArt` | `UImage` | `(1040, 330, 360, 360)` | `(1387, 440, 480, 480)` | 3 | 加载 `frames/players/140501/idle/0000.png`（不超原生 512×512） |
| `ImgPetKeyArt` | `UImage` | `(1320, 500, 210, 210)` | `(1760, 667, 280, 280)` | 4 | 加载 `frames/pets/111001/stand/0000.png` |
| `TxtCopyrightCorner` | `UTextBlock` | `(1380, 1020, 500, 24)` | `(1840, 1360, 667, 32)` | 3 | 底部极简声明/版权角标，`FontSizeMicro(12)`，`InkDim`，右对齐 |

### 3.3 交互态规范（直接映射 `FButtonStyle`）

| 按钮层级 | Normal | Hovered | Pressed | Disabled |
| --- | --- | --- | --- | --- |
| **主 CTA（开始游戏）** | 填充 `Green` / 文字 `Card` | 填充 `GreenHover` / 文字 `Card` | 填充 `GreenPress` / 文字 `Card` | 填充 `CardSub` / 描边 `Line` / 文字 `InkDim` |
| **次级功能（设置/公告/关于）** | 填充 `Card` / 描边 `LineStrong(1.5)` / 文字 `Ink` | 填充 `GreenLight` / 描边 `Green(1.5)` / 文字 `Green` | 填充 `GreenLine` / 描边 `Green(2.0)` / 文字 `GreenPress` | 填充 `CardSub` / 描边 `Line` / 文字 `InkDim` |
| **危险描边（退出游戏）** | 填充 `Card` / 描边 `Vermilion(1.5)` / 文字 `Vermilion` | 填充 `VermilionLight` / 描边 `VermilionHover(1.5)` / 文字 `Vermilion` | 填充 `Vermilion` / 文字 `Card` | 填充 `CardSub` / 描边 `Line` / 文字 `InkDim` |

> **关键优化提示**：当前 `CleanSoftTissueLobbyWidget.cpp:124` 的 `AddGhostButton` 在 `Hovered` 时没有高亮描边为 `Green`，建议在重构中升级 `AddGhostButton` 的 Hover 态为 `OutlineColor = UiStyle::Green`，按压态字体改为 `UiStyle::GreenPress`，反馈手感会明显更干脆。

---

## 四、四大轻量弹窗统一规范

设置 / 公告 / 关于 / 退出确认 4 类弹窗共用同一套 **Modal Shell** 视觉语法，保证代码复用与一致质感。

### 4.1 统一弹窗外壳（Modal Shell）规格

- **ZOrder 层级**：`ZOrder = 70`（高于基础层 `1~10`；退出确认若可从任何界面唤起建议 `ZOrder = 80`）。
- **全屏遮罩（Scrim）**：`MakeRoundedBrush(UiStyle::Scrim, 0.0f)` 铺满 `(0, 0, 2560, 1440)`，且需消费鼠标点击防止穿透到底层按钮（可使用全屏透明 `UButton` 垫底或 `ESlateVisibility::Visible` 拦截）。
- **弹窗尺寸分档**（均水平垂直居中）：
  - **标准功能窗（设置 / 公告 / 关于）**：
    - 1920×1080 基准：`960×660`，位置 `(480, 210)`；
    - 2560×1440 C++ 实填：`1280×880`，位置 `(640, 280)`；
    - 卡片背景：`MakeCardBrush()`（`Card #FFFFFF`，圆角 `CardRadius = 35.0f`，描边 `Line 1.5f`）。
  - **轻量确认窗（退出确认）**：
    - 1920×1080 基准：`600×330`，位置 `(660, 375)`；
    - 2560×1440 C++ 实填：`800×440`，位置 `(880, 500)`；
    - 卡片背景：`MakeCardBrush()`。
- **标准内部结构（1280×880 规格，内边距左右 `48px`）**：
  1. **标题栏（Top `Y=0..108`）**：
     - 标题文本：`Pos(48, 34)`，`FontSizeHero(28)`，`Ink`；
     - 右上关闭按钮：`AddGhostButton`「关闭」，`Pos(1280 - 48 - 140, 28)`，`Size(140, 56)`；
     - 底部分隔线：`AddHairline` 位于 `Y=108`，宽 `1280 - 96 = 1184`。
  2. **内容滚动区（Body `Y=128..740`，高 `612`）**：
     - 使用 `UScrollBox`（位置 `(48, 128)`，尺寸 `(1184, 612)`）承载超出内容，子项采用 `MakeSubCardBrush()`（`CardSub`，圆角 `SubRadius = 21.0f`，内部 `Padding = 24.0f`）分块排版，块间距 `16.0f`（`GridGap`）。
  3. **底栏操作区（Footer `Y=756..880`）**：
     - 顶分隔线：`AddHairline` 位于 `Y=756`；
     - 按钮右对齐或居中排布，按钮高度统一 `64px`（1080p 下 `48px`），间距 `16px`。

### 4.2 各弹窗内部视觉细则

#### A. 设置弹窗（`PanelSettingsModal`，`1280×880`）
内容区采用 `CardSub` 纵向分块列表（每行高 `104px` / 1080p `78px`，间距 `16px`）：
1. **主音量 / BGM 音量 / 音效音量（3 行）**：
   - 左侧：项名称（`FontSizeTitle(20)`，`Ink`）+ 简短说明（`FontSizeCaption(14)`，`InkDim`）；
   - 右侧：纯 C++ 推荐采用 **“减号胶囊按钮 `[ - ]` + 进度条/数值百分比胶囊（`80%`）+ 加号胶囊按钮 `[ + ]`”** 或样式化 `USlider`（轨道用 `MakePillBrush(Line, 12)`，填充用 `Green`）。步进器按钮视觉清晰、无需额外贴图资产且与整体圆角风格一致；
   - 最右侧可附静音切换胶囊（`已开启` / `已静音`）。
2. **显示模式（1 行）**：
   - 右侧 3 枚横向分段胶囊按钮（`全屏` / `无边框全屏` / `窗口化`），选中态用 `Green` 实心 + `Card` 字，未选态用 `Card` 底 + `LineStrong` 描边 + `InkMid` 字。
3. **窗口分辨率（窗口化时可用，1 行）**：
   - 分段胶囊：`1280×720` / `1600×900` / `1920×1080` / `2560×1440`。
4. **底栏**：左侧「恢复默认」（Ghost 按钮），右侧「取消」（Ghost）+「应用并保存」（Primary 松绿按钮）。

#### B. 公告弹窗（`PanelNoticeModal`，`1280×880`）
- **左/右或顶部标签式结构**（推荐上下流式单栏 `UScrollBox`，轻量直观）：
  - 每条公告为一张 `MakeSubCardBrush()` 圆角子卡（`SubRadius = 21`），内边距 `28px`：
    - 卡片头行：左侧胶囊标签（`置顶` 用 `GoldLight` 底 + `GoldText` 字 + `Gold` 描边；`更新` 用 `GreenLight` 底 + `Green` 字）+ 公告标题（`FontSizeTitle(20)`，`Ink`）；右侧日期（`FontSizeCaption(14)`，`InkDim`）；
    - 正文区：自动换行文本（`FontSizeBody(16)`，`InkMid`，行高感清晰，建议分段留空行）。
- **底栏**：右侧单按钮「我知道了」（Primary 或 Ghost，高度 `64px`）。

#### C. 关于弹窗（`PanelAboutModal`，`1280×880`）
- **居中叙事卡片式布局**：
  - 顶部名片卡（`MakeGreenCardBrush()`，高 `200px`）：左侧 `128×128` 品牌徽标（`ui_circle_frame_qinglu` + `111001` 灵狐或 `ui_seal_frame`），右侧游戏名 `清风剑域 · 灵宠论剑`（`FontSizeHero`）+ 当前版本号 + 一句话定位；
  - 中部信息块（2 张 `MakeSubCardBrush()` 并排或纵向排列）：制作与技术栈说明（UE + 青岚水墨视觉 + 轻联网架构）、鸣谢与开源/资产声明；
  - 底部免责/测试版本提示（`FontSizeCaption`，`InkDim`）。
- **底栏**：右侧「关闭」（Primary）。

#### D. 退出确认弹窗（`PanelQuitConfirmModal`，`800×440`）
- **极简居中卡片**：
  - 标题：`确认退出游戏`（`FontSizeHero(28)`，`Ink`，居左或居中）；
  - 提示正文：`确定要离开《清风剑域 · 灵宠论剑》吗？`（`FontSizeBody(16)`，`InkMid`）；
  - 底栏双按钮（间距 `24px`，宽各 `240px`、高 `68px`）：左「取消」（`AddGhostButton`），右「确认退出」（`AddDangerButton` 朱砂实心按钮）。

---

## 五、独立「玩法选择界面」视觉布局（`PanelModeSelect`）

> 点击标题大厅「开始游戏」后进入此全屏视图（替代原主菜单上的 4 张 601×903 巨型卡 + 原 `PanelModeSelect` 双层套娃）。本界面统一收编“账号身份、联机状态、战报历史入口、断线续局横幅、4 个玩法一键直达入口”。

### 5.1 分区架构（1920×1080 基准 / 2560×1440 实现）

自上而下 4 个清晰水平带，严格控制密度与留白：

1. **顶栏导航与身份卡（Top Bar）**
   - 位置与尺寸：1080p `(40, 30, 1840, 108)` / 1440p `(53, 40, 2454, 144)`，底板 `MakeCardBrush()`。
   - **左侧区**：
     - 「← 返回大厅」幽灵胶囊按钮：1440p `Pos(85, 82), Size(200, 60)`；
     - 页面标题「选择玩法」：`FontSizeHero(28)`，`Ink`，`Pos(313, 74)`；
     - 副说明「择一模式即刻开局，对战与构筑共用同一套灵宠体系」：`FontSizeCaption(14)`，`InkDim`，`Pos(313, 120)`。
   - **右侧区（紧凑单行工具链）**：
     - 联机状态与道号摘要（两行右对齐）：`TxtServerStatus`（绿/朱砂指示）+ `TxtUserId`（`道号 · ID`）；
     - 改名输入框 `InputDisplayName`（宽 `280`, 高 `56`）+「改名」`BtnRename`（宽 `110`, 高 `56`）；
     - 「战报历史」`BtnOpenHistory`（金浅底描边胶囊，宽 `170`, 高 `56`）；
     - 「重连」`BtnReconnect`（幽灵胶囊，宽 `130`, 高 `56`）。
   - **重要减负**：移除原顶栏仅服务随机匹配的 `TxtPlayerStats`，避免对单机/双人/演武造成误导（统计信息归入 `HistoryWidget` 内部）。

2. **条件浮现：未完成对局恢复横幅（`PanelResumeBanner`）**
   - **默认 `Collapsed`**，仅当 `!Profile.ActiveMatchId.IsEmpty()` 时显示。
   - 位置与尺寸：1080p `(40, 152, 1840, 76)` / 1440p `(53, 202, 2454, 102)`，底板 `MakeGoldCardBrush()`。
   - 内容：左侧提示「检测到未完成对局 (ID)，可继续上次进度或放弃重开」（`GoldText`），右侧「继续对局」（Primary 宽 `240`, 高 `56`）+「放弃旧局」（DangerOutline 宽 `200`, 高 `56`）。

3. **主区：4 玩法轻量化一键直达卡片（淘汰旧版 601×903 巨型长文案卡）**
   - 采用 **2×2 轻量 Bento 网格**（比 4 列超瘦长条更均衡、阅读视野更集中，且无论 `PanelResumeBanner` 是否展开都不会产生空洞留白）：
     - 网格起点：1080p `Y=244`（1440p `Y=326`），整体宽 `1840`（1440p `2454`），高 `724`（1440p `966`），行列间距 `16px`（`GridGap`）；
     - **单卡尺寸**：1080p **`912×354`** / 1440p **`1219×475`**（面积仅为旧卡的 ~55%，横向舒展）。
   - **卡片内部结构（严格禁止写死商店金币/回合秒数等易漂移细则）**：
     - **卡 1（左上）· 单机游玩**：头标胶囊「爬塔」（`GreenLight`）+ 标题「单机游玩」（`FontSizeHero 28`）+ 一句定位「挑战 AI 妖兽与妖王的 15 关阶梯试炼，可随时暂停。」+ 右下角主按钮「开始单机」（`AddPrimaryButton`，`280×68`）；
     - **卡 2（右上）· 随机匹配**：头标胶囊「匹配」（`GreenLight`）+ 标题「随机匹配」+ 一句定位「与异步真人镜像队伍同台较量，战后完整重放战斗演出。」+ 右下角主按钮「开始匹配」（`AddPrimaryButton`，`280×68`）；
     - **卡 3（左下）· 双人对战**：头标胶囊「同桌」（`GoldLight` + `GoldText` + `Gold` 边，突出好友联机特色）+ 标题「双人对战」+ 一句定位「创建或输入 4 位房间码，邀请好友实时 1v1 同桌对决。」+ 右下角主按钮「进入双人房」（`AddPrimaryButton`，`280×68`）；
     - **卡 4（右下）· 演武测试（次级样式 `MakeSubCardBrush()`）**：头标胶囊「沙盒」（`Card` + `InkMid`）+ 标题「演武测试」+ 一句定位「无限制自由配装与挑战强敌的战斗演练沙盒。」+ 右下角按钮「进入演武」（`AddGhostButton`，`280×68`）。
   - **交互反馈**：整卡支持 Hover 边框从 `Line` 高亮为 `Green`（演武卡高亮为 `LineStrong`）；右侧可装饰一枚低对比度 `96×96` 水印图标（如 `ui_ico_battle` / `ui_circle_frame_qinglu`，Opacity `0.15`），留出充足呼吸空间。

4. **底栏状态提示条（`TxtModeToast`）**
   - 位置与尺寸：1080p `(40, 984, 1840, 66)` / 1440p `(53, 1312, 2454, 88)`，底板 `MakeCardBrush()`。
   - 居中显示门禁提示、登录/重连错误与双人房状态反馈（`FontSizeBody 16`），错误时切换为 `Vermilion`。

### 5.2 独立 `DuoRoomWidget` 与 `HistoryWidget` 视觉继承约定

从 `CleanSoftTissueLobbyWidget` 代码级剥离出的两个弹窗 Widget，保持原视觉骨架并沿用上述统一弹窗标准：
- `ZOrder = 70`（覆盖于「玩法选择界面」之上），全屏 `Scrim` 遮罩；
- **双人房 `DuoRoomWidget`**：沿用 `1440×880`（1440p）/ `1080×660`（1080p）卡片容器，左侧创建/右侧输码布局不变，**需删除原 `PanelDuoEntry` 左侧硬编码的 4 条数值细则（“6颗/60秒+3秒”）**，改为简洁说明“生成 4 位房间码邀请好友入座，房主开局后同步进入备战”；
- **战报历史 `HistoryWidget`**：沿用 `2133×1184`（1440p）/ `1600×888`（1080p）双栏弹窗，并将原顶栏剥离出的随机匹配统计整合到弹窗顶部统计横幅中（后续可扩展跨模式切换标签）。

---

## 六、纯 C++ 施工指引与验证要点（供 T-018 对接）

1. **旧代码清理边界**：
   - 彻底删除 `PanelModeSelect` 原三卡对比屏（`ImgModeCardSolo/Match/Duo`、`BtnConfirm*`、`RefreshModeSelectCards`）及原 `PanelMainMenu` 下的 4 张 601×903 巨卡；
   - 新 `UCleanSoftTissueLobbyWidget` 内部拆为两块互斥根容器：`PanelTitleLobby`（默认 `SelfHitTestInvisible`）与 `PanelModeSelect`（新独立玩法选择视图，默认 `Collapsed`），加上 4 个轻量弹窗层（`ZOrder=70/80`）。
2. **控件树复用建议**：
   - 在 `CleanSoftTissueLobbyWidgetPrivate` 中补齐统一的 `AddModalShell(...)` 辅助函数，生成遮罩 + 居中卡片 + 标题栏 + 关闭按钮 + 分隔线，供设置/公告/关于弹窗共用，避免重复手写位置计算；
   - 设置面板音量调节推荐用「`[-]` + `80%` + `[+]`」胶囊步进器（或 `USlider`），避免额外制作滑块贴图资产。
3. **验证检查项**：
   - **1920×1080 与 1280×720 缩放检查**：`ScaleBox(EStretch::ScaleToFit)` 下文字不截断、按钮不重叠、弹窗居中且不超出安全边距 `SafeMargin (53px)`；
   - **标题大厅纯洁度检查**：首屏截图中不得出现“单机/匹配/双人/演武”字样、商店规则、道号输入框、战绩统计或续局横幅；
   - **点击链路检查**：标题大厅「开始游戏」→「玩法选择界面」→「← 返回大厅」往返切换无状态残留；`PanelResumeBanner` 显隐不影响 2×2 玩法卡坐标与点击热区；
   - **与 `T-014` 零冲突确认**：本视觉方案仅涉及 `Gameplay/Lobby/*` 及独立 `DuoRoomWidget` / `HistoryWidget`，零触碰 `CleanSoftTissueShopWidget`。
