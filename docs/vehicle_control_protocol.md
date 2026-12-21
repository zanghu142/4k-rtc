# 机器狗控制协议 v1

`rtc_vehicle_control_protocol` 为机器狗远程操控提供 nanopb 消息编解码，保留现有目录、类型和通道名称以兼容已接入的客户端。当前支持：

- 前进、后退和停止
- 左转、右转和停止转向
- 归一化运动速度和制动
- 左右横移及横移停止
- 站立和趴下动作，以及动作执行回执

该协议以原生 C++ 库形式提供。它不负责对端身份认证、直接控制电机，也不能替代设备本地的硬件安全联锁。

## DataChannel

设备端作为加入房间的一方，在加入房间前创建以下通道：

| Label | 优先级 | 传输方式 | 载荷 |
| --- | --- | --- | --- |
| `vehicle.control.v1` | High | 乱序，`max_retransmits=0` | 实时运动 `DriveCommand`，50 Hz |
| `vehicle.event.v1` | High | 有序、可靠 | `DogAction`、兼容事务 `SetGear` 和 `EventAck` |
| `vehicle.state.v1` | Medium | 乱序，`max_retransmits=0` | `VehicleState`，默认 20 Hz 及状态变化反馈 |

三类消息都应通过 `RtcSendData(remote_sessionid, label, payload.data(), payload.size())` 发送。禁止使用 `RtcBroadcastData` 广播机器狗控制指令。

## 线协议消息

每个载荷都是 `VehicleControlEnvelope`，包含魔数 `VCL1`、协议版本 `1.0`、消息类型和发送端单调递增序号。

`DriveCommand` 是实时运动帧：

- `drive_direction` 为停止、前进或后退。
- `steering_direction` 为停止转向、左转或右转，对应零、正或负角速度。
- `throttle` 和 `brake` 是 `[0, 1]` 范围内的有限 `float32` 值；前者映射为运动速度比例。

机器狗转发器在 `brake > 0` 时发送零速度，制动优先于运动输入。

`DogAction` 包含非零 `request_id`、动作类型和 `[0, 1]` 范围内的横移速度比例。动作包括 `LateralLeft`、`LateralRight`、`LateralStop`、`Stand` 和 `LieDown`。操作端横移期间默认每 100 ms 发送新心跳，松开按键或手柄断开时发送横移停止。

站立和趴下通过 ROS 行为接口下发；接收模块等待 rosbridge 返回动作执行结果，再用 `EventAck` 返回相同请求 ID、是否成功和错误码。超时或断链应报告失败，不能将本地发送入队视为执行成功。

`SetGear` 和 `VehicleState.active_gear` 保留兼容，机器狗转发器不将其映射为步态或姿态。`VehicleState` 还返回最近接受的前后运动帧序号，以及看门狗停车状态。

## 安全规则

- 前后运动和转向过程中每 20 ms 发送一个新的运动帧。
- `DriveCommandGate` 丢弃重复或乱序的运动序号，无效帧不会刷新看门狗。接收模块对前后运动和横移统一比较运动序号，防止跨通道旧帧覆盖新状态。
- 默认看门狗时间为 300 ms。超时发送零速度；归一化输入越界或出现 NaN/Inf 时拒绝消息并要求安全停车。
- 机器狗转发器将停车请求转换为 `vx=vy=wz=0`，设备端必须落实本地停车和保护。
- 物理急停、限位和本地安全逻辑始终拥有最高优先级。
- 机器狗模式允许看门狗及接口暂时不可用后的恢复，但只接受更新序号的合法运动输入。协议错误、队列溢出和 RTC 断链仍触发安全停车。

## 公共 C++ API

包含头文件 `rtc_vehicle_protocol/vehicle_control_protocol.h`。C++ API 位于 `vts_rtc::vehicle` 命名空间，编解码接口包括：

- `EncodeDriveCommand`
- `EncodeDogAction`
- `EncodeSetGear`
- `EncodeEventAck`
- `EncodeVehicleState`
- `DecodeEnvelope`

当前 nanopb 生成的消息封装最大编码长度为 51 字节，缓冲区大小应以生成头文件中的 `vtsrtc_vehicle_v1_VehicleControlEnvelope_size` 为准。

`DriveCommandGate` 是接收端使用的序号和 300 ms 看门狗辅助类。在本地控制器准备完成后调用 `Start(now_ms)`；每次解码出运动帧后调用 `Accept(seq, command, now_ms)`；在设备控制循环中持续调用 `PollWatchdog(now_ms)`。

需要在看门狗停车后允许设备恢复时，使用 `Recover(seq, command, now_ms)` 接受恢复帧。该接口保留停车前的最近序号，只允许严格递增且合法的新帧重新启动门控；重复、乱序或非法帧必须保持停车状态。

## 生成、构建与测试

修改 schema 后，按[协议目录说明](../client/protocols/README.md)准备生成环境，再重新生成 nanopb 源文件。

```powershell
xmake f -y --enable_nanopb_generator=y
python tools/generate_nanopb.py --protocol vehicle
```

构建并运行协议测试：

```powershell
xmake b rtc_vehicle_control_protocol_tests
xmake r rtc_vehicle_control_protocol_tests
```
