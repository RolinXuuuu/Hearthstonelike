# hearthstonelike

Windows 桌面卡牌游戏。Godot 4.8 .NET 客户端提交操作意图，C++23 对战服务为每个房间串行提交局面，Go 数据中心负责账号、资产、准入和战绩。双人房、陪练、模拟器与战报复播调用同一个无会话 [战斗引擎](server/game/battle/engine.hpp)。Lua 5.4.9 脚本通过受限接口编排卡效。

本次契约使用协议 `3`、引擎 `0.4.0` 和快照格式 `4`。切换时同步更新客户端、服务和配置，历史战报须用匹配的引擎和内容复播。规则入口见 [engine.hpp](server/game/battle/engine.hpp)，各端的写入权限与未通过的发布条件见 [验收清单](docs_agent/架构重构计划.md)。

**联机试玩：** 解压 Windows 联机包，双击 `Emberfall.exe`。两人都以游客身份进入，或分别登录不同账号。「好友对战」中一人创建房间，另一人输入六位房间码加入。[联机说明](docs_agent/联机说明.txt)

**本机试玩：** 解压本机包，双击 `Play.cmd`。在转盘上选择 11 套职业预组之一，点击「挑战陪练」或「好友对战」。[操作说明](docs_agent/Play.md) · [验收里程碑](docs_agent/里程碑.md)

打包时加 `-IncludeShowcase` 可附带 `Showcase.cmd`，双击即可离线观看 3D 对战循环。按 `Esc` 返回首页。模型重建、动画接入、特效预设和性能测试见 [3D 美术和特效](docs_agent/3D美术和特效.md)。

## 开发导航

| 我想做什么 | 入口 |
| --- | --- |
| 修改桌面界面、操作提示、拖拽、动效 | [UI](client/UI/) · [前置判断](client/Precheck/) · [输入](client/Input/) · [表现](client/Presentation/) |
| 修改账号、金币、商城、收藏、套牌和战绩 | [Go 玩家服务](server/player/) · [接口客户端](client/Network/PlayerApi.cs) · [服务说明](docs_agent/玩家数据服.md) |
| 修改对战规则、房间生命周期或 AI | [规则引擎](server/game/battle/) · [大厅](server/game/lobby/) · [房间](server/game/room/) · [AI](server/game/ai/) |
| 制作卡牌、调整技能和预组 | [卡牌源数据](content/source/) · [技能脚本](content/scripts/) · [导出工具](tools/export.py) |
| 修改消息、运行测试、构建发布 | [协议](protocol/game.proto) · [测试](tests/) · [工具](tools/) · [部署](deploy/) |

[重构计划与验收清单](docs_agent/架构重构计划.md) · [项目目录说明](docs_agent/项目目录说明.md) · [游戏架构设计](docs_agent/游戏架构设计.md) · [技术栈清单](docs_agent/00技术栈清单.md) · [微服务开发计划](docs_agent/微服务开发计划.md)

## Windows 源码构建

完整构建使用 Windows x64、PowerShell 7、VS 2022 C++ 桌面工具（v143 14.44、Windows SDK、CMake 和 Ninja）、CMake 3.25+、Go 1.25+、Git、Python 3.11+、系统 tar 和 curl。下列命令在仓库根目录执行。

```powershell
./tools/bootstrap.ps1
. ./tools/env.ps1
python -B -X utf8 tools/export.py --check
./tools/build.ps1 -Jobs 4
dotnet build client/hearthstonelike.csproj --no-restore
dotnet test tests/client/ClientTests.csproj --no-restore
& $godot --headless --recovery-mode --single-threaded-scene --path client --import
./tools/package.ps1 -Name hearthstonelike-local
./tools/package.ps1 -Online -Name Emberfall-online-win-x64
```

联机包使用 `Windows Online` 导出预设，把游戏资源和 .NET 运行环境嵌入 `Emberfall.exe`。联机地址和证书配置见 [OnlineServer](client/Network/OnlineServer.cs)。本机包和编辑器仍默认连接本机服务。

`bootstrap.ps1` 将 .NET SDK、Godot 编辑器和 Windows 模板放在 `.tools/`。发布、编辑器和测试依赖使用锁文件还原。`build.ps1` 运行 CTest 和 Go 测试，在 `out/win/build-stamp.json` 记录实际构建输入。`package.ps1` 通过 [清单工具](tools/release.py) 校验本机包程序、配置和导出版本。两类包均生成 `release.json` 与 `SHA256SUMS`，联机包可单独导出。重复打包使用不同的 `-Name`。

本机 Godot 4.8 Mono 普通无窗口导入在最小 C# 工程也会异常退出。上面使用恢复模式导入，编辑器可能输出热重载计时器诊断。运行游戏、客户端操作、导出包分开验收。

仅验证引擎时需要支持 C++23 的编译器和 CMake，无需 Godot、Lua、网络库或数据库。

```powershell
cmake -S server/game/battle -B out/battle -DCMAKE_BUILD_TYPE=Release
cmake --build out/battle --config Release
ctest --test-dir out/battle -C Release --output-on-failure
```

原生构建入口是 [server/CMakeLists.txt](server/CMakeLists.txt)，`build.ps1` 自动处理旧构建目录的 CMake 缓存，并测试、编译 Go 服务。源码调试时从仓库根目录开两个终端，分别运行 `./out/win/ember_player.exe` 和 `./out/win/ember_server.exe`，另开 PowerShell，执行 `. ./tools/env.ps1` 后运行 `& $godot --path client`。数据服地址 `http://127.0.0.1:9073`，对战服地址 `ws://127.0.0.1:9071`，指标端点 `http://127.0.0.1:9072/metrics`。开发时读取 `content/`，Windows 游戏包和 Linux 容器直接读取工作目录的 `config/`、`scripts/`。

## Linux 服务

公网部署使用 [systemd 服务和 Nginx 配置](deploy/online/)。`/opt/emberfall/current` 指向当前发布目录，`game/` 存放两个服务、配置、脚本和运行库，`lib64/` 存放加载器。Nginx 在 443 端口处理 TLS，`/` 的 WebSocket 请求转发到本机 9071，`/v1/` 转发到本机 9073。两个服务使用同一用户，在 `/var/lib/emberfall/exchange` 交接入场票和结算。证书私钥仅保留在服务器的 `/etc/emberfall/`。

本地容器部署：

```sh
docker compose -f deploy/compose.yml up -d --build game
docker compose -f deploy/compose.yml --profile monitor up -d
docker compose -f deploy/compose.yml logs -f game
docker compose -f deploy/compose.yml --profile monitor down
```

第一行启动两服，第二行启动 Prometheus 和 Grafana，面板地址为 `http://127.0.0.1:3000`。容器以 UID 65534 运行。`players` 卷保存账号，`exchange` 卷交接票据、结果和收据，`outbox` 卷保存本机待发，`replays` 卷保存完整战报。账号房返回 `STORED` 表示本机已持久化。数据中心提交事务后才可查到战绩。补投和异常隔离见 [玩家数据服](docs_agent/玩家数据服.md)。

远程账号服在反向代理启用 HTTPS，转发数据服 `/v1/`。对战服使用 WSS，通过只读挂载提供 PEM 证书链和私钥，再传入 `--cert 路径 --key 路径 --accounts-only 1`；客户端填写配套的 `https://` 和 `wss://` 地址。指标端口仅保留在管理网络。`--threads 4 --ai 2 --turn 75 --grace 90` 控制 IO 线程数、AI 线程数、回合秒数和断线宽限期。

## 内容生产

1. 在 [卡表源文件](content/source/) 维护 `catalogue.json`、`classes.json`、`effects.json`、`tokens.json`。预组使用稳定 ID。每张收藏牌显式声明效果。新增脚本、效果、触发组合或固定产物时同步检查 [机制声明](content/source/abilities.json)。
   `value` 仅保存数值，`count` 表示次数。固定产物用 `outputs` 及明确的 ID 列表。增加原生实现时同时检查 [脚本和效果注册](server/game/battle/core/native.inc) 及 [触发对照](tests/server/triggers.cpp)，重新构建服务后再加载。
2. 执行 `python -B -X utf8 tools/export.py` 生成 `content/config/` 下的 `roster.json`、`cards.json`、`rules.json` 及 `client/cards.json`。用 `--check` 确认四份数据无差异。Go 仅加载构筑表。
3. 在 [Lua 脚本](content/scripts/) 编排卡效。导出时会检查卡效配置和脚本文件，发布前逐张验证正常结算、边界、网络投影和复播。
4. 原始卡图在 `art/Cards/`，动态裁切见 [CardIllustrations](client/UI/Common/CardIllustrations.cs)。[Three.js 建模工具](tools/foundry/) 生成英雄、职业徽记、桌台、战场和卡框到 `client/Media/Foundry/`。
5. Blender 源文件在 `art/`，导入模型在 `client/Media/Models/`。图像、音效来源见 [资源清单](client/Media/Licenses/ArtSources.txt)。

## 验证入口

```powershell
python -m pip install -r tools/requirements.txt
./out/deps/x64-ember/tools/protobuf/protoc.exe -Iprotocol --python_out=out game.proto
python -B -X utf8 tools/export.py --coverage | ConvertFrom-Json | Group-Object category | Select-Object Name,Count
python -B -m unittest discover -s tests/content -v
python -B -m unittest discover -s tests/architecture -v
python -B tests/client/desktop.py $godot --headless
python -B tests/client/meridian.py $godot --scenario reuse --headless
python -B tests/client/friends.py $godot --headless --lethal
python -B tests/client/workshop.py $godot --headless
python -B tests/client/workshop.py $godot --headless --cycles 12
./tests/client/roster.ps1 -Headless -Animate
go -C server/player test ./...
python -B tests/integration/player.py --local --godot $godot --headless
python -B tests/integration/choice_timeout.py
python -B tests/integration/rules.py
python -B tests/integration/rules.py --full
python -B tests/integration/load.py
python tests/integration/rollout.py
./out/win/ember_sim.exe record out/demo.json 465
./out/win/ember_sim.exe replay out/demo.json 12 out/step12.bin
./out/win/ember_bench.exe --benchmark_out=out/bench.json --benchmark_out_format=json
```

桌面测试需要已构建的客户端、导入过的资源及 `tools/env.ps1` 提供的 `$godot`。`--headless` 验证逻辑和输入，实体渲染与帧时需另做实机验收。`desktop.py` 使用固定局面验证输入序列。`player.py`、`rollout.py`、`choice_timeout.py` 和 `load.py` 启动隔离服务。`network.py` 直连已在运行的服务，仅用于明确的测试地址。详细覆盖和验收状态见 [架构重构计划](docs_agent/架构重构计划.md)。

`ember_sim trace 121 1` 输出每步指令、游标、事件、双方视图和状态摘要。用 `python -B tests/integration/rules.py --compare before.txt after.txt` 定位第一处差异。只在有意切换快照结构时加 `--changed-snapshot`，它仍会核对双方合法操作、可见事实和事件顺序。

<!-- code-stats:start -->
## 代码统计

**27,611 行代码** · 396 个文件 · 共 29,350 行 · 322 行纯注释 · 1,417 行空白

统计已提交的源码、测试和构建脚本。代码行占比按剔除空白行、纯注释行后的行数计算。

| 语言 | 文件 | 总行数 | 代码行 | 纯注释行 | 空行 | 代码行占比 | 字节占比 |
|:---|---:|---:|---:|---:|---:|---:|---:|
| C++ | 103 | 9,287 | 8,871 | 112 | 304 | 32.13% | 31.91% |
| C# | 103 | 7,414 | 6,977 | 76 | 361 | 25.27% | 26.62% |
| Python | 27 | 4,927 | 4,411 | 48 | 468 | 15.98% | 17.16% |
| GDScript | 7 | 1,940 | 1,841 | 8 | 91 | 6.67% | 6.54% |
| Go | 15 | 1,880 | 1,745 | 26 | 109 | 6.32% | 3.85% |
| JavaScript | 18 | 1,706 | 1,618 | 36 | 52 | 5.86% | 6.30% |
| GDShader | 20 | 746 | 717 | 1 | 28 | 2.60% | 2.18% |
| Lua | 87 | 660 | 658 | 2 | 0 | 2.38% | 2.34% |
| PowerShell | 7 | 370 | 366 | 3 | 1 | 1.33% | 1.63% |
| CMake | 5 | 187 | 181 | 4 | 2 | 0.66% | 0.75% |
| Protocol Buffer | 1 | 152 | 145 | 6 | 1 | 0.53% | 0.51% |
| Dockerfile | 1 | 44 | 44 | 0 | 0 | 0.16% | 0.15% |
| Batch | 2 | 37 | 37 | 0 | 0 | 0.13% | 0.07% |

| 模块 | 文件 | 总行数 | 代码行 | 纯注释行 | 空行 | 代码行占比 | 字节占比 |
|:---|---:|---:|---:|---:|---:|---:|---:|
| 测试 | 80 | 9,082 | 8,583 | 53 | 446 | 31.09% | 32.36% |
| 服务端 | 107 | 7,803 | 7,375 | 118 | 310 | 26.71% | 23.47% |
| 客户端 | 107 | 7,195 | 6,770 | 77 | 348 | 24.52% | 25.49% |
| 工具 | 35 | 4,427 | 4,048 | 67 | 312 | 14.66% | 15.78% |
| 卡牌脚本 | 63 | 610 | 609 | 1 | 0 | 2.21% | 2.17% |
| 协议 | 1 | 152 | 145 | 6 | 1 | 0.53% | 0.51% |
| 部署 | 3 | 81 | 81 | 0 | 0 | 0.29% | 0.22% |
<!-- code-stats:end -->
