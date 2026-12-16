# Foundry R10 · 双面鉴赏台和变形演出

2026-12-16，验收清单 `d24e0cb`，客户端 `9aa0c14`，录制用例 `d0308e8`。Windows x64，Godot 4.8 .NET，OpenGL Compatibility，Radeon 780M。实机使用工作区时间轴。截图、两段 MP4 位于 `out/foundry-r10/`，运行包保留 R9。

## 查看方式

首页的展示牌、职业技能、工坊网格、套牌明细、手牌、棋子、装备、技能、已公开的历史记录都可右键打开。收藏和商城也能直接左击。按住主卡拖动，单击翻面，转台底部两键分别翻面、复位。左键查看关联卡，右键逐层返回，Esc 整体关闭。对局更新时收起检视，出牌选择中右键只取消操作。

## 第一轮 · 内容和构建

- `tools/export.py --check` 通过。59 个规则来源、67 条固定关联，其中召唤 53、敌方召唤 2、装备 1、获取 5、附加亡语 2、变形 4。后手水晶由起手流程产生，树苗预留给活体根须。随机池、复制目标等由对局决定，不列固定卡名。
- 48 项客户端测试通过，含 744 个定义按三档模拟字宽验证字形、数字、斜线和标点；循环返回仍保留根卡的实时数值。工作区和提交版隔离构建均为零警告、零错误。日志 `out/r10-final-unit.log`、`out/r10-build-final.log`、`out/r10-isolated-final.log`。
- Godot 首次导入在编辑器回调处异常退出；`--headless --recovery-mode --path client --import` 退出码 0，资源完成导入，退出时仍记录 `HotReloadAssemblyWatcher.RestartTimer`。见 `out/r10-resources.log`、`out/r10-resources.err`。模型检查改按宽幅装订台的投影面积核算，11 个活动及结构部件齐备，两档边缘像素均为 0，变动像素 389840、60261。见 `out/r10-render.log`。

## 第二轮 · 鼠标输入和回放

- `tests/client/workshop.py` 连接本地账号服务和陪练服务。1080p 初验 `out/bindery-1920x1080-fy86ey9b/`，房间 239884、314591，复播各 5 步；720p 复核 `out/bindery-1280x720-_hmbtjv3/`，房间 476129、938599，两份复播分别为 3 步和 5 步。覆盖注册、首页、收藏、商城、长牌名、符文、双形态和反查、牌表滚动、拖动、套牌码、保存、认输、再战及两条战绩。`orrery.mp4` 30 FPS、33.23 秒、峰值 −10.6 dB。
- `tests/client/meridian.py --scenario transmute --record` 使用固定协议送入真实客户端。检查隐藏记录和对手奥秘、技能四个图腾、装备耐久、受伤、费用、取消目标和公开历史。三次变形覆盖敌方、友方、重复目标、快进；恢复后分别查找实体 14 和 23。`transmute.mp4` 60 FPS、11.58 秒、峰值 −12.4 dB。见 `out/r10-forms-trace.log`。`--scenario simple` 1600×900 关闭高层光束，三次操作和恢复通过，见 `out/r10-simple.log`。
- 发现同名形态节点被引擎重命名，改用原型 ID 和实例 ID 组合。首次并行录制出现错误的右键命中和翻面断言；纠正脚本按钮掩码，增加命中、转轴日志，单独录制后两项通过。复核时转轴朝向 Z 为 −1，两个隐藏入口均未生成牌面。保留原日志 `out/r10-forms-record.log`、`out/r10-workshop-record.log`。

## 第三轮 · 画面和性能

- 修复小卡标签覆盖原画、数字对被拆开和标点落在行首。`orrery.png`、`runes.png`、`totems.png`、`changes.png`、`sweep-0.png`、`sweep-1.png`、`restored.png`。四个变形结果及四个基础图腾的借图替换列入下一批。
- `--resolution 1920x1080 --uncapped`，标准画质双满场 14 枚棋子、10 张手牌，关闭垂直同步。180 帧均值 137.40 FPS，P95 8.34 ms，627 次绘制、308264 图元。`out/r10-full.log`。P6.2 保留全卡长测。
