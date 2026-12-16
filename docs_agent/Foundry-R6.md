# Foundry R6 · 桌面验收报告

2026-12-16，Windows x64，AMD Radeon 780M，Godot 4.8 .NET，OpenGL Compatibility。游戏代码截至 `ddce0dc`，双客户端回归 `7c278b4`。交付包从本机工作区导出，包含工作区已有的特效时间轴。复测时先比对包哈希。以下路径相对仓库根目录。

## 启动和证据

完整解压 `out/hearthstonelike-foundry-r6-win-x64.zip`，双击 `Play.cmd`。包大小 181255536 字节，SHA-256 `45725b467ee4196b23b33de1365e21dd2cbf7bdcffde323d531ce371e6ec3987`。内置 11 套预组，未登录可直接陪练。

| 画面 | 验收内容 | 本机文件 |
| --- | --- | --- |
| 机械桌台 | 11 职业切换、拖动、滚轮、抬牌、编辑、设置、换牌 | `out/console-r7/home.mp4`、`out/console-r7/home-2.png` |
| 动作检查 | 11 行按职业编号排列，列依次为入场、待机、攻击、施法、受击。固定时刻取样，检查 4 个独立关节 | `out/console-r7/motions.png`、`out/console-r7/motion.log` |
| 真实陪练 | 法师对潜行者，桌面端按首个合法指令自动操作，87 步，逐步复播通过 | `out/desktop-112328c6d0/mage.mp4`、`out/desktop-112328c6d0/results.log` |
| 好友房 | 两个新账号，注册、房间码、断线重连、双方技能、结算和战绩 | `out/friends-or_fiih7/0-recovered.png`、`1-result.png`、`0-history.png`、`verified.log` |
| 技能近景 | 11 种职业图案、声音、法力消耗、锁定、快进及恢复 | `out/meridian-1280x720-powers/powers.mp4`、`closeups.png` |
| 施法过程 | 同名牌离手、火焰弹道、破甲、寒冰冻结、空格跳过 | `out/meridian-1280x720-spell/spell.mp4`、`release.png`、`fire-hit.png` |
| 对手出牌 | 公开牌有 3D 插画和文字层，奥秘无正面节点 | `out/meridian-1280x720-rival/rival.mp4`、`ConcealedPlay.png` |
| 棋盘输入 | 插位让路、战吼锁定、右键及 Esc 取消，机关按压、重新上弦、瞄准保护 | `out/meridian-1280x720-placement/placement.mp4`、`out/meridian-1280x720-wind/mechanism.mp4` |

`meridian-*` 采用固定协议局面驱动真实客户端，录像为 1280×720、60 FPS；主场景和陪练录像为 1280×720、30 FPS。录像帧率由录制参数指定。运行时性能单独测量。

## 规则和对局

- `python -X utf8 tools/export.py --check`：673 种收藏牌，11 套预组覆盖 116 种，预组待实现 0。全卡已实装 131 种，待实现 542 种。原图 672 张有效，`1001147` 仍需补图。3 项内容测试通过。
- `out/foundry-r6-engine.log`：40 项 C++ 断言组通过。`Heroes.EveryOrderedOpening` 核对 121 种开局，`Heroes.CostsTargetsLimitsAndRefresh` 检查 11 种技能，`Starters.EveryPresetCardIsPlayable` 检查预组每种出牌。`out/foundry-r6-dotnet.log`：35 项客户端测试通过。`out/foundry-r6-player.log`：Go 玩家服务测试通过。
- `out/win/ember_sim.exe pairs 121 4 1`：AI 交换座位，共 242 局，16168 步，1106 次恢复，121 种有序职业组合、11 技能。`out/foundry-r6-pairs.log`。
- `out/win/ember_sim.exe audit 100000 8 1`：种子 1 至 100000，随机合法动作，共 8688373 步，577262 次快照恢复，51677 次地标激活，14066 次选择。覆盖 116 种预组牌、121 对职业、11 技能；逐步检查和复播一致。`out/foundry-r6-audit.log`。规则包 SHA-256 `68b63616fb4ab1cdf3a3ced448fda1c44ee63b45ca128f2eda982bfe8668861d`。
- `tests/client/roster.ps1`：11 个职业各跑完一场桌面陪练，共 645 步，11/11 复播一致。首个合法指令策略全部落败。`out/desktop-3dbeb681e9/results.log`。R6 另录法师一局，末态 `76997559d69fa215d1554c1222623051ef2c3670442285ef6d967c229b4cc14c`。
- `tests/client/friends.py`：本机两客户端、两账号、独立数据服和对战服。断线后检查座位、手牌隐私、令牌轮换、双方结算各一次。战士对法师认输局 9 步，`out/friends-bk6nefdd/verified.log`。加 `--lethal` 跑法师对猎人，双方轮流使用职业技能，63 步，最终生命 0:15，猎人胜，`out/friends-or_fiih7/verified.log` 末态 `d505ccc390d74b290a86b442b6fb0261258b7c97c634a191cd0ee0d7e77adb7b`。

## 性能和交付

`tests/client/meridian.py` 默认标准画质，1920×1080、14 棋子、10 手牌、上限 120 FPS、垂直同步关闭。180 帧均值 120.17 FPS，帧时间 P95 8.72 ms，605 次绘制、265902 个图元。见 `out/meridian-1920x1080/client.log` 和 `full-board.png`。待做持续运行、交互延迟、4K、超宽屏、独立随从上线后的复测。

`tests/client/package.ps1 -Zip out/hearthstonelike-foundry-r6-win-x64.zip -FieldRuns 12`：329 个文件校验通过。隔离用户目录后首页一次、战场 12 次、完整对战一次共 14 次退出码均为 0。`out/foundry-r6-extracted.log`、`out/check-08a6a3c24d/`，45 步复播末态 `ae254cf2b944f1a4aebae5c8b86deb703ba469ee9cd3ee12c8a3f1d529021683`。

R3 和 R4 曾在截图后退出时出现 `0xc0000005`，日志 `out/check-5347358483/field-3.err` 指向引用计数对象终结器。`5cb582d` 将关闭改为先释放场景、等候终结器，再退出。R5、R6 两轮各 14 次均通过。编辑器导入时仍有热重载计时器退出日志，后续继续跟踪。

## 下轮优先级

1. 将战场凸面原画棋子逐种升级为独立雕塑。以轮廓、辨识度、材质响应、动作节奏、状态遮挡为检查项，先过双满场测试再扩产。
2. 构筑加入拖放、费用曲线、套牌码；对战加跨局再战和连续选择回归。每轮同时保留实机录屏和规则断言。
3. 逐张补齐 542 种规则及衍生物，补图，检查全部素材来源和发行许可。完成全卡模拟、长期运行和安装环境验收。
