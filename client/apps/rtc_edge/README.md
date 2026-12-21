# rtc_edge

`rtc_edge` 是运行在 Linux/Jetson 上的边缘端主程序，统一编排 RTC、摄像头采集和视觉检测。

## 模块结构

- `client/apps/rtc_edge/main.cpp`：进程入口，安装信号处理并报告未捕获异常。
- `client/apps/rtc_edge/edge_options.*`：定义应用选项，解析并校验命令行参数。
- `client/apps/rtc_edge/edge_application.*`：创建各子模块，管理 RTC 回调、主循环和关闭顺序。
- `client/apps/rtc_edge/edge_options_tests.cpp`：覆盖配置读取、相机参数、媒体路径和 YOLO 参数校验。
- `client/modules/edge/`：与设备类型无关的摄像头推流编排。
- `client/modules/camera/`：公共 V4L2 能力以及单摄、双摄采集和转换。
- `client/modules/runtime/`：进程生命周期、配置路径解析和 RTC 会话。

摄像头数据流：

```text
双目摄像头
    -> AsyncDualCameraImageSource
    -> DualCameraStreamingModule
    -> I420 拼接帧
    -> RtcSession
```

## 相机视频通道

RTC 会话使用五个独立的外部视频源：

| 视频源 ID | 内容 | 当前状态 |
| --- | --- | --- |
| `merged_image` | 双目拼接画面 | 已接入采集和发送 |
| `surround_front` | 环视前摄像头 | 配置设备后接入采集和发送 |
| `surround_rear` | 环视后摄像头 | 配置设备后接入采集和发送 |
| `surround_left` | 环视左摄像头 | 配置设备后接入采集和发送 |
| `surround_right` | 环视右摄像头 | 配置设备后接入采集和发送 |

双目作为一路完整视频发送，不拆分左右目通道。环视四路独立采集和发送；对应设备路径为空时禁用该路。当前操作端显示 `merged_image` 双目画面。

4K 双目运行时，请将左右相机设置为每目 3840 × 2160 采集模式，并确认相机支持该模式。
项目默认将合并后发送的视频限制为 1920 × 1080，每目约占 960 × 1080。可按带宽和清晰度
需要修改根配置 `resolution_limit.merged_image`。若要匹配 2236 × 1204 显示器内完整显示的
16:9画面，可将合并帧上限提高到约 2140 × 1204，每目约 1070 × 1204，两侧保留黑边。
提高上限会增加带宽需求。
合并后由接收端的立体显示渲染器按物理像素交错和屏幕宽高比进行采样。

## 构建和运行

Linux/Jetson 需要现有双摄像头依赖和 CUDA 运行环境：

```sh
xmake b rtc_edge
xmake r rtc_edge --config rtc.cfg
```

源码树中的配置文件位于 `config/rtc.cfg`，构建时会复制到可执行程序目录，
因此上述命令仍可直接使用 `rtc.cfg`。除了用于选择配置文件的 `--config` 和显示帮助的
`--help`，其他运行参数都从该配置读取。网络、编码器和分辨率限制继续使用原有根配置，
边缘端专用参数位于 `edge` 配置段：

```json
{
  "edge": {
    "rtc": {
      "room": "test",
      "join_retry_ms": 3000,
      "status_interval_sec": 5,
      "frame_limit": 0
    },
    "stereo_camera": {
      "left_device": "/dev/video0",
      "right_device": "/dev/video1",
      "width": 1280,
      "height": 720,
      "buffer_count": 4,
      "timeout_ms": 2000,
      "warmup_frames": 0,
      "warmup_delay_ms": 0,
      "frame_wait_ms": 20
    },
    "surround_camera": {
      "front_device": "/dev/video2",
      "rear_device": "/dev/video3",
      "left_device": "/dev/video4",
      "right_device": "/dev/video5",
      "width": 1280,
      "height": 720,
      "buffer_count": 4,
      "timeout_ms": 2000,
      "warmup_frames": 0,
      "warmup_delay_ms": 0,
      "frame_wait_ms": 20
    },
    "yolo": {
      "enabled": false,
      "max_fps": 15,
      "processing_downscale": 2
    }
  }
}
```

以上为 `edge` 配置示例，需合入包含信令等根配置的完整 `rtc.cfg`。`stereo_camera` 配置双目左右设备，`surround_camera` 配置环视前后左右设备，各组相机共享采集参数。

`edge.yolo.enabled` 决定初始检测状态。操作端通过 `vision.yolo_control.v1` 查询状态和切换检测；启用检测需要构建时提供 YOLO/TensorRT 支持及模型。

为避免部分系统终端编码不兼容，配置文件和命令行错误信息统一使用 ASCII 英文。

在 Linux/Jetson 上可运行配置和视频发送调度测试，无需接入摄像头。

```sh
xmake b rtc_edge_options_tests
xmake r rtc_edge_options_tests
xmake b rtc_edge_streaming_tests
xmake r rtc_edge_streaming_tests
```
