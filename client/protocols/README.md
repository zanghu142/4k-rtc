# 客户端协议目录

protobuf 协议以各目录中的 `schema/` 为唯一事实来源，并与生成代码和 C++ codec 一起维护；固定长度的控制协议以对应头文件和 codec 为准。

- `vehicle/`：机器狗运动、姿态动作、事务回执和状态反馈协议，保留既有目录、protobuf package 和 `vehicle.*.v1` 通道名称。
- `vision/`：视觉能力、类别表、检测帧，以及 `vision.yolo_control.v1` 远程开关协议。

机器狗控制已接入现有协议：`DriveCommand` 表达前后运动、转向和制动，`DogAction` 表达左右横移、横移停止、站立和趴下。兼容消息 `SetGear` 不映射为机器狗姿态或步态动作。

| DataChannel | 用途 | 传输方式 |
| --- | --- | --- |
| `vehicle.control.v1` | 实时运动与制动 | 乱序、不重传 |
| `vehicle.event.v1` | 机器狗动作事务与回执 | 有序、可靠 |
| `vehicle.state.v1` | 控制状态反馈 | 沿用现有配置 |
| `vision.yolo_control.v1` | 查询、切换和反馈 YOLO 状态 | 有序、可靠 |

`DogAction` 的站立和趴下通过 ROS 行为结果确认完成；RTC 发送成功不代表动作执行成功。实时运动保留序号、数值范围校验和默认 300 ms 看门狗。未经兼容性迁移，不修改既有通道和字段编号。

每个协议目录遵循相同布局：

```text
schema/                .proto 与 nanopb .options
generated/             nanopb 自动生成的 C 文件
include/<命名空间>/    对外 C++ codec 头文件
src/                   codec 实现
tests/                 协议测试（存在时）
```

禁止手工修改 `generated/`。修改 schema 后必须使用 nanopb 0.4.9 重新生成并提交对应的 `.pb.h` 与 `.pb.c`：

```sh
python tools/generate_nanopb.py
python tools/generate_nanopb.py --check
```
