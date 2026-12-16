# Foundry R8 · 机械卷轴、立体样张和近战反馈

2026-12-16，`93503da`。Windows x64，Godot 4.8 .NET，OpenGL Compatibility，Radeon 780M。沿用工作区特效时间轴。下列相对路径以 `out/foundry-r8/` 为根目录。

## 桌面和对战

| 内容 | 实测记录 | 证据 |
| --- | --- | --- |
| 首页 | 11 个职业，33 个分层模型牌面；抬牌、倾转、归位、设置、编辑和起手。1280×720，30 FPS，424 帧。 | `console-r8-test.log`、`console-r8/home.mp4` |
| 四种独立随从 | 入场、待机、攻击、受击、格挡、退场的 24 个关节采样，冻结、解冻、复位。 | `meridian-1600x900-poses/poses.png` |
| 近战 | 四次定向冲刺、拖尾、碰撞和格挡反击，有声 60 FPS。 | `meridian-1280x720-melee/melee.mp4` |
| 行动历史 | 六槽、最近 32 条公开行动，来源和目标、奥秘隐私、滚轮和按钮、翻阅锚点、重连去重、清理预览。 | `meridian-1280x720-journal/journal.mp4`、`detail.png` |
| 客户端和模型 | 客户端 39 项测试通过；Edge 检查模型构图、关节运动和边界。 | `foundry-r8-dotnet.log`、`foundry-r8-journal.log` |
| 满场短测 | 标准画质，1920×1080，14 棋子、10 手牌，关闭垂直同步，限帧 120；180 帧均值 113.60 FPS，P95 12.592 ms，627 次绘制，308264 个图元。 | `meridian-1920x1080/full-board.png`、`client.log` |

## 实战和交付

- `roster.log`、`out/desktop-ef6ef83193/`：11 个职业各一局，首个合法指令策略；622 步，342 次 beam、280 次 human，11/11 复播一致，无超时和断线。
- `friends.log`、`out/friends-0gs7y2ju/`：双账号法师对猎人，断线恢复、职业技能、正常击败，双方战绩各新增一条。61 步，0:16，猎人胜。复播 `4b6a9b642024ec2dd1b213691a43bb05154c91f546f3d00f868602eaf71a0a59`。
- `out/hearthstonelike-foundry-r8-win-x64.zip`，182617825 字节，SHA-256 `BFF0252058B151978C373267E19C4D0C0F7D011DA19DFBED39C27127DA024A83`。`build.log` 记录 100 局随机模拟，规则哈希 `68b63616fb4ab1cdf3a3ced448fda1c44ee63b45ca128f2eda982bfe8668861d`。
- `extracted.log`、`out/check-74a2b66d1b/`：校验 329 个文件，11 职业、11 套预组、673 个收藏定义。首页、整局及 12 次进出战场共 14 次正常退出。战士对术士，68 步，术士胜，复播 `abb9f201327677efa30242c76f2915b70adeac663d71dca9c76c71786bcf1689`。
