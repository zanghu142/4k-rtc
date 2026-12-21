# 客户端目录

客户端代码分为可执行程序、共享协议和可复用模块，xmake 目标名称不受目录分层影响。

## apps

- `rtc_console/`：支持桌面交互和无渲染运行的 RTC 操作端。
- `rtc_edge/`：边缘端主程序，编排摄像头采集、视频推流和视觉检测。

应用目录只负责参数解析、依赖组装和生命周期管理。需要被多个应用复用的实现必须放入 `modules/`。

## 构建和运行

以下命令均在仓库根目录执行。运行前应先在 `config/rtc.cfg` 中配置可用的信令服务地址。

### rtc_console

构建并启动桌面界面：

```sh
xmake b rtc_console
xmake r rtc_console
```

构建 `rtc_console` 时，xmake 会将 `config/rtc.cfg` 和
`config/stereo_fisheye_extrinsics.yml` 复制到可执行程序所在目录。
Windows Release 默认输出到 `build/runtime/release/`。需要长期保留的配置请修改
`config/` 下的源文件，重新构建会覆盖输出目录中的同名文件。

`rtc_console` 房间输入框读取配置文件的 `console.room`，当前示例为 `test`；使用 `--room` 可指定其他房间：

```sh
xmake r rtc_console --room my-room
```

是否在登录 RTC 服务后自动打开房间由 `rtc.cfg` 控制，当前示例已开启：

```json
{
  "console": {
    "room": "test",
    "auto_open_room": true
  }
}
```

命令行 `--room` 会覆盖配置文件中的 `console.room`。

服务器无屏幕环境使用 `--no-render`，此模式不会创建 SDL 窗口或 OpenGL 上下文；`--headless` 是等价别名：

无渲染模式没有手动开房界面，需要将 `console.auto_open_room` 设置为 `true` 才会在登录后自动打开房间。

```sh
xmake r rtc_console --no-render --room my-room
```

也可以直接运行构建产物：

```sh
./build/runtime/rtc_console --no-render --room my-room
```

#### 双目鱼眼校正

操作端默认勾选 `Fisheye correction`，取消勾选可对照原图。标定文件为
`config/stereo_fisheye_extrinsics.yml`，安装后位于安装目录下的 `config/`。
操作端先从当前工作目录查找，再查找程序目录及其上级目录。启动日志记录选用的文件。
标定文件缺失、校验失败或 GPU 渲染不可用时显示未校正画面。

输入应为与标定时相同视场的 `merged_image`，左眼在左半幅，右眼在右半幅。
支持整幅缩放，采集端若已裁切、交换左右眼或更换镜头，需要同步调整标定。
操作端使用各眼内参、四个鱼眼畸变系数及 `R1`、`R2` 做去畸变和极线校正，
再用相同焦距和主点投影到两眼共同有效的矩形内。对应点在同一行，保留水平视差。

预览按共同画面的宽高比显示。双击全屏时，两眼按屏幕比例同步居中裁切并等比放大，
避免黑边。`Source cropped` 表示当前显示范围反投影到原始图像后未覆盖的面积比例，
分别显示左右眼和两眼平均值。`Kept` 表示平均保留比例。全屏时左上角显示更新后的裁切率。

在仓库根目录运行校正测试可检查随附标定的有效范围、面积比例和双目对应点。

```sh
xmake b rtc_console_fisheye_tests
xmake r rtc_console_fisheye_tests
```

### rtc_edge

`rtc_edge` 仅在 Linux/Jetson 构建，需要摄像头、CUDA 和对应的 NVIDIA SDK 环境。使用构建时复制到运行目录的默认 `rtc.cfg` 启动：

```sh
xmake b rtc_edge
xmake r rtc_edge
```

使用 `--config` 指定其他配置文件；RTC、摄像头和视觉运行参数均从该文件的 `edge` 配置段读取：

```sh
xmake r rtc_edge --config /path/to/rtc.cfg
```

也可以直接运行构建产物：

```sh
./build/runtime/rtc_edge --config ./build/runtime/rtc.cfg
```

## tests

- `rtc_dual_camera_headless/`：双摄像头、RTC 和视觉链路的集成测试程序。
- `rtc_receiver_headless/`：RTC 视频接收和帧落盘测试程序。

测试程序保留原有 xmake 目标名，但不属于正式发布应用。

## protocols

- `vision/`：视觉能力、类别表、检测帧和 YOLO 远程开关协议。

协议 schema、nanopb 生成代码和 C++ codec 由客户端应用共享，不归属于某个具体可执行程序。详细约束与生成方式见 `protocols/README.md`。

## modules

- `camera/`：公共 V4L2 能力以及 `single/`、`dual/` 单双摄采集和转换。
- `logging/`：基于 spdlog 的公共日志模块。
- `runtime/`：客户端进程生命周期、配置路径解析和可复用 RTC 会话。
- `edge/`：边缘端的单相机、双目和环视推流编排。
- `vision/`：检测发送、双目融合、YOLO 消费与推理适配。

模块公共头文件统一放在 `include/<命名空间>/`。跨模块包含必须使用完整前缀，例如：

```cpp
#include "rtc_runtime/rtc_session.h"
#include "rtc_camera/single/async_image_source.h"
#include "rtc_camera/dual/async_image_source.h"
#include "rtc_edge/dual_camera_streaming_module.h"
#include "rtc_vision/vision_detection_sender.h"
```

`src/internal/` 仅供所属模块内部使用，不应加入其他模块的公共 include 路径。
