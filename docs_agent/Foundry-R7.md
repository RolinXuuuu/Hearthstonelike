# Foundry R7 · 独立随从和解压验收

2026-12-16，游戏提交 `7724116`，解压校验 `b0d5661`。Windows x64，AMD Radeon 780M，Godot 4.8 .NET，OpenGL Compatibility。工作区导出包含现有特效时间轴。内容和职业基线见 [R6](Foundry-R6.md)。

## 实机检查

| 卡牌 ID | 名称 | 三角面 | 造型 |
| --- | --- | ---: | --- |
| 1000648 | 石牙野猪 | 6488 | 栗色鬃毛、弯牙、鼻环 |
| 1069668 | 恐狼前锋 | 6896 | 高耳、灰白颈毛、红色喉饰 |
| 1000090 | 冰风雪人 | 7696 | 卷角、蓝脸、三缕冰晶 |
| 1069542 | 森金持盾卫士 | 5996 | 红冠、玉色面庞、木盾包边 |

- `node tools/foundry/inspect.mjs` 检查每种模型的 `Torso / Face / Detail` 三层关节、边界和旋转像素差。`out/foundry-r7-inspect.log`、`out/foundry-r7/carvings-1600.png`。
- `tests/client/meridian.py` 固定协议局面，14 个棋子、10 张手牌。标准画质，1920×1080，垂直同步关闭，上限 120 FPS。180 帧平均 120.16 FPS，P95 8.745 ms，621 次绘制，290872 个图元。`out/foundry-r7/meridian-1920x1080/` 下见 `full-board.png` 和 `client.log`。
- `--scenario inspect --record --resolution 1280x720`：原卡、动态费用、受伤生命、倾转和快速移出清理通过。`out/foundry-r7/meridian-1280x720-inspect/inspection.mp4`。`--scenario placement --resolution 1600x900`：插位、战吼锁定、取消和点击落位通过，`out/foundry-r7/meridian-1600x900-placement/placed.png`。

## 游戏包

解压 `out/hearthstonelike-foundry-r7-win-x64.zip` 后双击 `Play.cmd`。182015008 字节，SHA-256 `9841a4484f35dc24746a9cca199fbe6ec23ec30a9b40f88b10d4b4d4a75a5073`。

`tests/client/package.ps1 -Zip out/hearthstonelike-foundry-r7-win-x64.zip -FieldRuns 12` 校验 329 个文件、11 个职业、11 套预组、673 条收藏定义。隔离用户目录，整局、首页、战场 12 次共 14 次退出码均为 0。战士对法师，63 步，战士获胜，复播末态 `04929a02ac3f06fdadc1df40729898ba6d95988d08030f936633ec1aa97771f1`。证据：`out/foundry-r7-verified.log`、`out/check-bc8105d563/`。

首次测试按写入时间误选了一场截图后延迟结算的房间。原陪练为战士对猎人，45 步，复核见 `out/check-29619baaf8/match-replay.log`。修正后先跑唯一整局，再开截图房间。验收会比对职业、步数、赢家、哈希，并拒绝超时、断线和认输。
