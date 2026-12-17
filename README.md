# hearthstonelike

Windows 桌面卡牌游戏。Godot 4.8 .NET / C# / .NET 10 客户端连接 Go 玩家数据服和 C++23 对战服。卡牌效果由 Lua 5.4.9 和 sol2 3.5.0 编排。双人房、Beam 陪练、模拟器和回放执行同一个 `battle` 静态库。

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

[项目目录说明](docs_agent/项目目录说明.md) · [游戏架构设计](docs_agent/游戏架构设计.md) · [技术栈清单](docs_agent/00技术栈清单.md) · [微服务开发计划](docs_agent/微服务开发计划.md)

## Windows 源码构建

使用 Windows x64、PowerShell 7、VS 2022 C++ 桌面工具（v143 14.44、Windows SDK、CMake 和 Ninja）、CMake 3.25+、Go 1.25+、Git、Python 3.11+、系统 tar 和 curl。在仓库根目录运行：

```powershell
./tools/bootstrap.ps1
. ./tools/env.ps1
python tools/export.py
./tools/build.ps1 -Jobs 4
dotnet build client/hearthstonelike.csproj --no-restore
dotnet test tests/client/ClientTests.csproj --no-restore
& $godot --headless --recovery-mode --path client --import
./tools/package.ps1 -Name hearthstonelike-local
./tools/package.ps1 -Online -Name Emberfall-online-win-x64
```

联机包使用 `Windows Online` 导出预设，把游戏资源和 .NET 运行环境嵌入 `Emberfall.exe`。联机地址和证书配置见 [OnlineServer](client/Network/OnlineServer.cs)。本机包和编辑器仍默认连接本机服务。

`bootstrap.ps1` 将 .NET SDK、Godot 编辑器、Windows 模板和 Luban 放在 `.tools/`。发布和编辑器依赖分别用 `packages.export.lock.json`、`packages.lock.json` 锁定。`build.ps1` 固定 vcpkg 基线和 MSVC 工具集，执行 CTest。首次准备依赖需要网络。重复打包使用不同 `-Name`，避免覆盖正在测试的版本。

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

第一行启动对战服和依赖的玩家数据服。第二行启动 Prometheus 和 Grafana，面板地址 `http://127.0.0.1:3000`，首次登录修改管理员口令。默认绑定本机，`players` 卷保存账号数据，`exchange` 卷交接入场票和结算，`replays` 卷保存完整对局。可用 `docker cp hearthstonelike-game-1:/game/replays out/archive` 导出。容器以 UID 65534 运行。

远程账号服在反向代理启用 HTTPS，转发数据服 `/v1/`。对战服使用 WSS，通过只读挂载提供 PEM 证书链和私钥，再传入 `--cert 路径 --key 路径 --accounts-only 1`；客户端填写配套的 `https://` 和 `wss://` 地址。指标端口仅保留在管理网络。`--threads 4 --ai 2 --turn 75 --grace 90` 控制 IO 线程数、AI 线程数、回合秒数和断线宽限期。

## 内容生产

1. 在 [卡表源文件](content/source/) 维护 `catalogue.json`、`effects.json`、`classes.json` 和 `tokens.json`。职业、技能、预组和普通卡的收藏限制由导出器校验。
2. 运行 `python -X utf8 tools/export.py` 生成对战服卡表、共享构筑规则和客户端公开数据。用 `python -X utf8 tools/export.py --check` 检查生成物。
3. 在 [Lua 脚本](content/scripts/) 编排卡效。导出时会检查卡效配置和脚本文件，发布前逐张验证正常结算、边界、网络投影和复播。
4. 原始卡图在 `art/Cards/`，动态裁切见 [CardIllustrations](client/UI/Common/CardIllustrations.cs)。[Three.js 建模工具](tools/foundry/) 生成英雄、职业徽记、桌台、战场和卡框到 `client/Media/Foundry/`。
5. Blender 源文件在 `art/`，导入模型在 `client/Media/Models/`。图像、音效来源见 [资源清单](client/Media/Licenses/ArtSources.txt)。

## 验证入口

```powershell
python -m pip install -r tools/requirements.txt
./out/deps/x64-ember/tools/protobuf/protoc.exe -Iprotocol --python_out=out game.proto
python tests/client/desktop.py $godot --screens
go -C server/player test ./...
python tests/integration/player.py --local --godot $godot --screens
python tests/integration/network.py
python tests/integration/rollout.py
./out/win/ember_sim.exe record out/demo.json 465
./out/win/ember_sim.exe replay out/demo.json 12 out/step12.bin
./out/win/ember_bench.exe --benchmark_out=out/bench.json --benchmark_out_format=json
```

`desktop.py` 需要已构建的 Godot 客户端、导入过的资源及 `tools/env.ps1` 提供的 `$godot`。测试启动临时 WebSocket 服务，用固定局面验证鼠标交互和协议命令。`--screens` 将换牌、满手牌、预览、瞄准及选牌截图输出到 `out/`。`network.py` 连接已启动的服务；`rollout.py` 自行创建隔离的临时服务，保留测试内容和战报。负载、AI 配对赛和指标口径见 [游戏架构设计](docs_agent/游戏架构设计.md)。
