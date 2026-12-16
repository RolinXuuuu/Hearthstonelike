# Foundry R9 · 立体工坊、终局和陪练再战

2026-12-16，清单 `5c08aaa`，候选包游戏代码 `6b91a81`。Windows x64，Godot 4.8 .NET，OpenGL Compatibility，Radeon 780M。导出使用工作区的特效时间轴。视频、图片和汇总日志位于 `out/foundry-r9/`。

## 第一轮 · 规则和异常输入

- `dotnet build client/hearthstonelike.csproj --no-restore`：初次报告 `Vector2.Clamp` 重载歧义，`b8eb184` 修复，最终 0 错误、0 警告。独立索引版本在 `b8eb184` 构建通过。`bindery-build.log`、`bindery-committed.log`。
- `dotnet test tests/client/ClientTests.csproj --no-restore`：44/44。逐职业验证 0、1、15、29、30 张的套牌码往返，不传账号标识、版本号和名字。异常输入覆盖非收藏牌、损坏、跨职业、传说、符文冲突和藏量不足。逐卡核对 673 种定义的筛选条件。`bindery-unit.log`。

## 第二轮 · 实际客户端

- `tests/client/workshop.py`，新账号执行收藏筛选、空结果恢复、翻页、清空、检视、拖放、取消、套牌码输入、导入副本、保存、起手、认输、再战和战绩。使用独立编码的测试输入，保留系统剪贴板。`out/bindery-1920x1080-bomerdhk/` 房间 785995、902636，各一条战绩，5 步和 3 步复播通过。
- `tests/client/friends.py --lethal`，双账号法师对猎人。首次 `out/friends-mubvi43f/` 第 5 回合一端离线，原因未定位。`2fd806e` 增加进程退出码记录，复测 `out/friends-5417uexi/` 两端均为 0，控制断线后恢复，技能正常，好友结算无陪练按钮，双方各一条战绩。63 步猎人胜，复播 `75b9ba33a05bb488b361eb3b38c5e17ffeddf9db8539769402e40631f3d211e0`。保留该中断作为稳定性长测的排查项。

## 第三轮 · 画面、声音和性能

- `tests/client/classes.gd` 1600×900 逐职业新建、筛选、添加、切换全卡池，逐个检查 3D 徽记和卡面贴图，11/11。`out/bindery-classes/`。`tools/foundry/inspect.mjs` 对装订台、棋盘、卡框、角色和机关逐项检查构图、关节、有效像素和旋转变化，`bindery-models.log`。
- 工坊 720p 实机录像 `workshop.mp4`，30 FPS，23.60 秒，峰值 −10.4 dB。`out/bindery-1280x720-g3thzz0t/`：验证牌表滚动 141 像素后删牌不跳，最长牌名完整，费用柱随增删更新；房间 432466、520546，5 步和 3 步分别复播通过。持有量改为右上角单一标记，空槽关闭发光。`bindery.png`、`long-title.png`、`add.png`、`filters.png`、`code.png`。
- `tests/client/meridian.py --scenario awards`：固定协议驱动客户端，33 种终局，额外插入一次入场失败，验证重试、双击、行动记录、模型、职业音效和收势。首次截图发现技能检视残留，`697d088` 修复，复核 33/33。`awards.mp4` 1280×720，60 FPS，53.98 秒，峰值 −6.9 dB；`matrix.png` 按职业 ID 从上到下排列，左胜、中负、右平。`--scenario draw` 1600×900 平局快照恢复、返回通过。
- `full-board.png`、`bindery-full.log`：1920×1080 标准画质，14 棋子和 10 手牌，关闭垂直同步，限帧 120。180 帧短测平均 119.93 FPS，帧耗时 P95 8.706 ms，627 次绘制，308264 个图元。发行长测见 P6.2。

## 候选包

`out/hearthstonelike-foundry-r9-win-x64.zip`，183477494 字节，解压后启动 `Play.cmd`。SHA-256 `F53ED1584E37BDF3C51ECAF17962AC4B2CDDE12D9822A6E2DAD5C3E7459F20DB`。

包内随机模拟 100 局，规则哈希 `68b63616fb4ab1cdf3a3ced448fda1c44ee63b45ca128f2eda982bfe8668861d`。独立解压到 `out/check-d781fda7a7/`，329 文件核验通过；首页、战场和整局进程均正常退出。战士对德鲁伊，64 步战士胜，复播 `16235e83c9b05fb49f79c430d72befd520321ccf96a3af2cd12d92c7c7ef3846`。导出退出码 0；编辑器退出时 `GodotTools.HotReloadAssemblyWatcher.RestartTimer` 的计时器日志保留在 `export.err`。
