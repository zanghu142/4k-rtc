# dog-rtc

基于 WebRTC 的机器狗远程操控与实时视频系统，支持 ROS、手柄控制和 YOLO 视觉检测。

### 简介
dog-rtc 基于 rtc-framework 和 [Google WebRTC](https://webrtc.org/) 开发，连接桌面操作端、Linux/Jetson 边缘端和机器狗 ROS 节点，主要由以下部分组成：
* signaling-server是WebRTC建立P2P连接的信令服务器，以及管理房间的业务服务器
* vtsrtc是基于WebRTC封装的实时音视频通信库，包括：
   - 视频设备查询
   - 增加视频源
   - 房间管理
   - 实时音视频通信
   - 实时数据通信
* rtc_console 是使用 vtsrtc + Dear ImGui 开发的操作端，支持键盘和手柄操控、双目视频预览、2D 显示切换和远程 YOLO 开关
* rtc_edge 是运行在 Linux/Jetson 上的边缘端主程序，编排摄像头采集、视频推流、视觉检测和机器狗控制
* rtc_dog::DogCommandForwarder 将运动和姿态指令通过 WebSocket/rosbridge 转发到机器狗

### 机器狗控制

```text
键盘 / 手柄 -> rtc_console -> WebRTC DataChannel
                              -> rtc_edge -> rosbridge -> 机器狗 ROS 节点
摄像头 -> rtc_edge -> WebRTC 视频 -> rtc_console
YOLO 检测 -> RTC 检测元数据 -> 操作端叠加显示
```

支持前进、后退、转向、停车、左右横移、站立和趴下。速度指令发布到 `/alphadog_node/set_velocity`；站立和趴下通过 `/agent_skill/do_dog_behavior/execute/goal` 下发，并订阅对应的 `result` 确认执行结果。目标机器狗需要提供兼容的 ROS 接口。

控制实现保留 `vehicle.*.v1` 通道、`VehicleControlInterface` 和相关目录名称，以兼容现有客户端。步态和关节控制由机器狗端负责；RTC 发送成功只表示本地入队，设备执行结果需通过回执确认。

### 工程结构

```text
client/
  apps/                 可执行程序入口与应用专属代码
  modules/              运行时、边缘端、摄像头、视觉和机器狗控制模块
    dog/                机器狗 ROS 指令转发与动作结果处理
  protocols/
    vehicle/            机器狗运动、动作回执和状态协议（保留兼容命名）
    vision/             视觉检测协议、生成代码和 codec
signaling-server/       HTTP 房间管理和 WebSocket 信令服务
vtsrtc/                 RTC 动态库及稳定 C ABI
xmake/                  构建选项、依赖和目标定义
```

客户端详细分层见 `client/README.md`，协议目录说明见 `client/protocols/README.md`。

### 4K 双目与立体显示

`config/rtc.cfg` 的默认双目采集请求为每目 3840 × 2160，发送端将拼接后的视频限制为
1920 × 1080。左右目仍各占合并视频的一半，接收端将每目映射到对应的物理像素列。
相机必须支持所请求的采集模式。

`resolution_limit.merged_image` 控制发送前的合并帧尺寸，默认值可按网络和清晰度需要调整。
左右目并排各占一半宽度，因此默认 1920 × 1080 对应每目约 960 × 1080；若要更充分
利用 2236 × 1204 显示器的物理像素列，可将上限调到约 2140 × 1204，每目约
1070 × 1204。画面仍保持 16:9，并在屏幕两侧留边。提高上限会增加编码带宽需求。
Jetson H.264 配置中的 `codecs` 数值用于构建分辨率对应的码率限制项，不是发送分辨率
开关；当前列表包含 1080、1204、1440 和 2160。

| 目标档位 | 合并帧上限 | 编码高度 |
| --- | --- | --- |
| 默认 | 1920 × 1080 | 最高 1080 |
| 匹配显示区域 | 2140 × 1204 | 最高 1204 |
| 均衡 | 2560 × 1440 | 最高 1440 |
| 高清 | 3840 × 2160 | 最高 2160 |

`rtc_console` 全屏视频默认打开左右像素列交错。GPU 着色器在显示端物理像素网格上
选取左右眼，并用多点采样缩小输入；画面按原始宽高比完整显示，不裁剪或拉伸。
交错测试按钮可显示单眼纯白图和网格，便于检查左右眼映射。GPU 着色器不可用时，
程序保留原 CPU 渲染回退。

### 构建与编译
工程使用xmake组织管理，目前支持：Windows和Linux平台。
* Windows平台推荐使用**VS2019**，VS2017的Debug版本存在问题，种种原因暂时无法解决  
* Linux平台gcc版本需要支持C++14标准（WebRTC库编译要求）
* 为支持ABI，vtsrtc库是C库
#### 安装依赖
* Dear ImGui v1.92.6（由xmake自动拉取）
* OpenGL/X11运行环境（Linux桌面环境通常已具备）
* standalone Asio（signaling-server和vtsrtc网络通信需要）
```
sudo apt-get install build-essential
sudo apt-get install libasio-dev
```

#### 克隆仓库并下载依赖
```
# 克隆仓库
git clone https://github.com/zanghu142/dog-rtc.git
cd dog-rtc
```

> 不再需要 `git submodule update --init`，Simple-Web-Server 和 Simple-WebSocket-Server 已转为普通文件直接包含在仓库中。

#### 下载第三方依赖（webrtc + Video_Codec_SDK）
由于 webrtc 预编译库和 Video_Codec_SDK 体积较大（~2.7 GB），
采用 **GitHub Releases** 方式管理，不再作为 git 子模块。

**首次克隆后执行以下命令：**

**Linux / macOS:**
```bash
bash scripts/download_third_party.sh
```

**Windows (双击运行或命令行):**
```bat
scripts\download_third_party.bat
```

> 脚本会自动从 GitHub Release 下载并解压到 `third_party/` 目录。
> 下载脚本目前沿用上游 rtc-framework 的 Release 地址；大型 SDK、模型和构建产物不随本仓库上传。
>
> **更新依赖版本**：修改脚本中的 `RELEASE_URL` 版本号即可。
>
> **上传新依赖包到 Release**：
> ```bash
> cd third_party/webrtc
> for d in webrtc-linux webrtc-jetson webrtc-jetson-default webrtc-win; do
>     tar -czf "scripts/packages/${d}.tar.gz" "$d/"
> done
> cd ../Video_Codec_SDK_11.0.10
> tar -czf scripts/packages/Video_Codec_SDK_11.0.10.tar.gz .
> ```
> 然后在 GitHub → Releases → 创建新 Release 并上传 `scripts/packages/` 下的压缩包。

#### Windows平台
1. 运行 `run_xmake.bat`，构建 Release 模式的 `rtc_console` 并安装到 `install` 目录
2. 首次构建会自动下载并编译 Dear ImGui v1.92.6 依赖
3. 习惯使用IDE开发，可执行 `xmake project -k vsxmake` 生成Visual Studio工程

#### Linux平台
1. 通用Linux环境执行 `./run_xmake.sh`
2. Jetson(aarch64)环境执行 `./run_xmake_aarch64.sh`
3. 构建产物默认输出到 `build/runtime`，安装输出到 `install`
4. RTC操作端为 `build/runtime/rtc_console`
5. 习惯使用IDE开发，可执行 `xmake project -k compile_commands` 生成 `compile_commands.json`

#### 常用xmake命令
参照[xmake官方文档](https://xmake.io/)
```
Configure
    xmake f [options]

Build
    xmake [target]

Install
    xmake install -o <install_dir>

Generate compile_commands.json
    xmake project -k compile_commands
```

### 配置和运行
根据信令服务器的 IP 地址修改 `config/rtc.cfg` 中的 `api_server` 和
`signaling_server` 字段。构建客户端目标时，该配置文件会复制到可执行程序目录。

当前示例配置使用 `test` 房间，操作端自动开房，机器狗控制开启，YOLO 初始关闭。运行前按实际网络修改 `edge.dog_control.rosbridge_url`，并确认操作端和边缘端房间一致。

```json
{
  "edge": {
    "dog_control": {
      "enabled": true,
      "rosbridge_url": "ws://10.10.10.10:9090",
      "reconnect_interval_ms": 3000,
      "max_forward_speed": 1.0,
      "max_angular_speed": 1.0
    }
  }
}
```

以上为配置片段，应合入完整的 `rtc.cfg`。速度上限单位分别为 m/s 和 rad/s；rosbridge 主机地址需要使用数值 IP。

```sh
# 操作端
xmake b rtc_console
xmake r rtc_console

# 边缘端（Linux/Jetson，需对应摄像头和 NVIDIA 环境）
xmake b rtc_edge
xmake r rtc_edge
```

手柄方向键上下控制前后运动，左右控制横移，右摇杆横轴控制转向；北侧按钮站立，南侧按钮趴下，西侧按钮切换 YOLO，东侧按钮切换 2D 显示，任一肩键制动，左右扳机分别降低和提高速度档位。实际按钮标识以 SDL 映射为准。`F11` 可切换操作端窗口全屏。

运动接收看门狗默认 300 ms，超时发送零速度。机器狗模式下，可恢复故障停车后只接受更新序号的运动指令；协议错误、队列溢出和 RTC 断链等仍触发安全停车。本地制动和硬件急停始终具有最高优先级。

详细说明见 [客户端说明](client/README.md)、[边缘端说明](client/apps/rtc_edge/README.md)、[协议说明](client/protocols/README.md) 和 [开机自启动](docs/rtc_startup_service.md)。
