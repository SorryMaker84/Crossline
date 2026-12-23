# Crossline

**单人战术射击 · Unreal Engine 5.8 · Windows x64**

[▶ 观看实机演示](Media/Crossline.mp4)　约 24 秒 · 1080p · 两张地图与一场 B 点攻防

你是唯一的进攻方。首回合只有 800 点预算，买一把 650 点的步枪，或者带着手枪和护甲出发。面对三名守方，你可以逐个清场，也可以借雾幕掩护进入 A、B 任一爆破点，安放装置后守住拆除路线。

![赤砂集市的主菜单、场地示意图与赛场勋章](Media/Menu.png)

[运行项目](#运行项目) · [第一场比赛](#第一场比赛) · [操作](#操作) · [源码导览](#源码导览)

## 运行项目

使用 Windows 64 位、Unreal Engine 5.8 和支持 DirectX 12 的显卡。安装 Visual Studio 的「使用 C++ 的游戏开发」工作负载，包含 MSVC x64 编译工具和 Windows SDK。已验证的组合为 UE 5.8.3、MSVC 14.50 和 Windows SDK 10.0.22621.0。

项目包含两张地图、角色和武器资源、中文字体以及 Win64 版 Lua 5.4.8 静态库。无需单独安装 Lua 或下载额外资源包。

在 [Crossline.uproject](Crossline.uproject) 所在目录打开 PowerShell，运行

```powershell
.\Play.ps1
```

[启动脚本](Play.ps1) 会编译 `CrosslineEditor` 的 Win64 Development 目标，然后以独立游戏窗口启动。首次加载需要编译着色器。若脚本没有找到引擎，指定包含 `Engine` 子目录的安装路径即可。

```powershell
.\Play.ps1 -EngineRoot 'D:\Epic Games\UE_5.8'
```

**从编辑器运行**　执行 `.\Play.ps1 -BuildOnly`，再打开 `Crossline.uproject`。在默认地图 `Transfer07` 中选择「运行 → 独立游戏」，即可从主菜单切换地图。也可以右键工程文件，生成 Visual Studio 项目文件后编译 `Development Editor | Win64`。

## 第一场比赛

1. 选择 **07 号转运站** 或 **赤砂集市**。初次体验推荐「速赛 · 三局两胜」和「练习」强度。经典赛为七局四胜。
2. 按 `Enter` 开始。在[补给界面](Media/Loadout.png)按 `1` 购买步枪，余额会变为 150。部署结束前按 `2` 可退回刚购买的步枪，改用手枪并按 `7` 购买护甲。
3. 再按 `Enter` 出发。按住 `Tab` 查看路线，到达爆破点后按住 `E` 2.75 秒完成安放。守方需要 3.25 秒拆除，安放后记得看住装置。

安放前，进攻方出局或时间耗尽都会判负。安放后，即使进攻方出局，回合仍会继续。守方完成拆除则守方胜，装置引爆或守方全灭则进攻方胜。

| 07 号转运站 | 赤砂集市 |
| :---: | :---: |
| ![转运站中路的路标和守方](Media/Transfer07.png) | ![赤砂集市的钟楼和主街](Media/SaffronSquare.png) |

## 操作

| 场景 | 按键 |
| --- | --- |
| 主菜单 | `M` 切换地图，`I` 打开设置，`Enter` 开始 |
| 补给部署 | `1` 步枪，`2` 手枪，`7` 护甲，`Enter` 结束部署 |
| 移动 | `WASD` 移动，`Space` 跳跃，左 `Shift` 静步，左 `Ctrl` 下蹲，按住 `V` 冲刺 |
| 武器 | `1 / 2 / 3` 切换步枪、手枪、刀，鼠标左键攻击，`R` 换弹 |
| 投掷物 | `4 / 5 / 6 / 8` 选择闪光、冲击、燃烧、雾幕，鼠标左键使用 |
| 目标 | 按住 `Tab` 查看地图，点内按住 `E` 安放 |
| 暂停与战报 | `Esc` 暂停，`H` 暂停战报自动翻页，`Enter` 继续 |

## 源码导览

| 系统 | 入口 | 关注点 |
| --- | --- | --- |
| 回合与经济 | [ShooterGameMode](Source/TP_FirstPerson/Variant_Shooter/ShooterGameMode.cpp) · [CrosslineEconomy](Source/TP_FirstPerson/Variant_Shooter/CrosslineEconomy.h) | 从部署、交战到战报的阶段切换，购枪退款、护甲和跨回合结算 |
| 武器与动画 | [CrosslineAbilities](Source/TP_FirstPerson/Variant_Shooter/CrosslineAbilities.cpp) · [CrosslineRifleView](Source/TP_FirstPerson/Variant_Shooter/CrosslineRifleView.inl) | 手臂与枪械的成对动画、空仓和非空仓换弹、弹药交付时机 |
| 移动与体力 | [ShooterPlayerController](Source/TP_FirstPerson/Variant_Shooter/ShooterPlayerController.cpp) · [Sprint](Source/TP_FirstPerson/Variant_Shooter/Sprint) | Enhanced Input 绑定、GAS 冲刺能力、体力消耗与恢复 |
| 防守行为 | [CrosslineBotController](Source/TP_FirstPerson/Variant_Shooter/AI/CrosslineBotController.cpp) · [守方参数表](Content/Crossline/Data/DT_DefenderProfiles.uasset) | 视线与声音记忆、搜索和回防，练习与标准强度的参数差异 |
| 界面 | [CrosslineScreens](Source/TP_FirstPerson/Variant_Shooter/CrosslineScreens.inl) · [CrosslineLedgerWidget](Source/TP_FirstPerson/Variant_Shooter/UI/CrosslineLedgerWidget.cpp) | Slate 菜单与 UMG 结算组件如何读取对局数据 |
| 赛场勋章 | [CrosslineCareer](Source/TP_FirstPerson/Variant_Shooter/CrosslineCareer.cpp) · [Career.lua](Content/Crossline/Scripts/Career.lua) | C++ 提供回合快照，Lua 通过元表复用勋章规则，按地图、赛制和强度分别记录进度 |

主游戏为离线单人模式。[NetworkLab](Source/TP_FirstPerson/NetworkLab) 单独演示网络复制和服务端判定，主菜单不提供联机匹配。
