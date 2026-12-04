# OpenBot 项目架构与核心函数调试手册

> **适用方案**：标准 DIY 四轮底盘 + Arduino Nano（ATmega328P）+ L298N + 安卓手机（荣耀 V20，USB OTG）+ Python TensorFlow 训练。  
> **使用建议**：这是一份“带着 Debugger 学源码”的地图。所有函数均已附上精确文件路径与行号，在编辑器中按住 `Ctrl` 点击链接即可直达对应源码行打断点。

---

## 一、一图看懂 OpenBot 全貌（整体架构与核心闭环）

可以把整个 OpenBot 仓库拆成四个职责非常清晰的角色：

- **手脚（[firmware/openbot/openbot.ino](../firmware/openbot/openbot.ino)）**：烧录在 **Arduino Nano** 里，不负责看路、也不跑 AI，只负责两件事——把手机发来的左右轮指令转成电机 PWM，以及把电池电压、轮速、超声波距离通过串口回报给手机。
- **车载眼睛与大脑（`robot/android/`）**：装在 **荣耀 V20** 手机里的 Robot App。负责调用相机看路、运行人物跟随或自动驾驶 TFLite 模型、录制驾驶数据集，并把最终算出的控制量发给 Nano。
- **驾校与训练场（`policy/openbot/`）**：在 **电脑上运行的 Python 训练脚本**。把手机采集到的照片和左右轮操作日志对齐打包，训练出轻量神经网络并导出 `.tflite` 文件装回手机。
- **遥控器（`controller/`）**：手柄、另一台手机或电脑键盘/浏览器，在人工驾驶和采数据时用来远程控车。

### 端到端数据流闭环

```text
[遥控器 / 手柄] ──► [Android Robot App: 眼睛与大脑] ──(USB OTG 串口 115200)──► [Arduino Nano: 手脚] ──► L298N 电机
                         ▲                   │                                        │
                         │ (相机图像+操控日志) │ (上行遥测: 电压/轮速/超声波/就绪)         │ (硬件中断采集)
                         ▼                   └────────────────────────────────────────┘
             [电脑 Python 驾校: policy/openbot] ──(导出 best.tflite 模型装回手机)──┘
```

### 手机 ↔ Arduino Nano 串口协议速查表

每一条指令都以**单个首字母**开头、以**换行符 `\n`** 结尾（波特率 `115200`）。软件和硬件的衔接全靠这几条短消息：

| 方向 | 示例指令 | 含义与作用 | 手机端源码 | 单片机端源码 |
| --- | --- | --- | --- | --- |
| Nano → 手机 | `r` | 开机就绪信号，通知 App 可以查配置了 | [`ControlsFragment`](../robot/android/app/src/main/java/org/openbot/app/robot/common/ControlsFragment.java#L148-L153) | [`setup`](../firmware/openbot/openbot.ino#L1339) |
| 手机 → Nano | `f` | 查询当前车身类型和开启的传感器 | [`requestVehicleConfig`](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L168-L170) | [`process_feature_msg`](../firmware/openbot/openbot.ino#L2196-L2229) |
| Nano → 手机 | `fDIY:v:i:s:wf:` | 回报车型为 `DIY`，开启了电压/转向灯/声纳/前轮测速 | [`processVehicleConfig`](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L172-L206) | [`process_feature_msg`](../firmware/openbot/openbot.ino#L2196-L2229) |
| 手机 → Nano | `c180,-120` | 控制指令（`c` + 左轮 PWM + `,` + 右轮 PWM，范围 `-255~255`） | [`sendControl`](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L415-L430) | [`process_ctrl_msg`](../firmware/openbot/openbot.ino#L2079-L2091) |
| 手机 → Nano | `h750` | 心跳看门狗（每 250 ms 发一次，超时 750 ms 自动刹车） | [`startHeartbeat`](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L456-L460) | [`process_heartbeat_msg`](../firmware/openbot/openbot.ino#L2110-L2117) |
| 手机 → Nano | `v250` / `s100` / `w500` | 设定电压、超声波、轮速的上报间隔（毫秒） | [`Vehicle.java`](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L436-L446) | [`parse_msg`](../firmware/openbot/openbot.ino#L2292-L2305) |
| Nano → 手机 | `v11.14` / `w60.00,30.00` / `s8` | 上报电池电压（V）、左右轮转速（RPM）、前方距离（cm） | [`ControlsFragment`](../robot/android/app/src/main/java/org/openbot/app/robot/common/ControlsFragment.java#L157-L195) | [`send_voltage_reading`](../firmware/openbot/openbot.ino#L2384-L2386) 等 |
| 手机 → Nano | `i1,0` / `i0,0` / `i0,1` | 转向灯控制（左闪 / 全灭 / 右闪） | [`setIndicator`](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L348-L361) | [`process_indicator_msg`](../firmware/openbot/openbot.ino#L2121-L2133) |
| 电脑 → Nano | `poff:4` / `preset` | 在线开关传感器或改电压阈值并存入 EEPROM | — | [`process_live_settings_msg`](../firmware/openbot/openbot.ino#L1141-L1206) |

---

## 二、底层执行层：单片机固件 `firmware/openbot/openbot.ino`（现在即可按 F5 调试）

### 核心本质
`openbot.ino` 是一个**非阻塞状态机 + 串口协议解析器 + 硬件中断回调 + 安全看门狗**。单片机只有一个主线程，因此在 `loop()` 中**从不死等**，而是每圈快速完成“收 1 个串口字节 → 检查心跳与避障 → 刷新电机 PWM → 按时间间隔采样并回报传感器”。

### 重要函数汇总表（标准 DIY + Nano 路径）

#### 2.1 开机初始化与配置管理
| 函数名 | 位置 | 输入 / 输出 | 一句话理解本质 |
| --- | --- | --- | --- |
| `setup()` | [openbot.ino#L1211-L1377](../firmware/openbot/openbot.ino#L1211-L1377) | 无参 / 初始化硬件与串口 | 开机只运行 1 次：先设电机引脚为输出确保静止，再闪烁转向灯自检、挂载测速中断、开启 115200 串口发送 `r`、读取 EEPROM 配置并打印启用部件 |
| `load_live_settings()` | [openbot.ino#L1079-L1091](../firmware/openbot/openbot.ino#L1079-L1091) | 读 EEPROM 结构体 `live` | 开机从断电保存区读配置；若校验码 `firmware_id` 与当前固件不一致（首次烧录或换了固件），自动恢复默认设置 |
| `apply_live_settings()` | [openbot.ino#L1094-L1125](../firmware/openbot/openbot.ino#L1094-L1125) | 无参 / 刷新运行态 | 让新配置生效：切驾驶模式时把电机速度清零、清空轮速计脉冲、按 `voltage_min / voltage_max` 重新计算最小有效 PWM（`ctrl_min`） |
| `print_config()` | [openbot.ino#L1386-L1438](../firmware/openbot/openbot.ino#L1386-L1438) | 无参 / 串口输出 | 启动后在串口打印一行直观摘要，例如 `OpenBot DIY (Nano): voltage, indicators, sonar, speed sensors front` |
| `process_live_settings_msg()` | [openbot.ino#L1141-L1206](../firmware/openbot/openbot.ino#L1141-L1206) | 读 `msg_buf` / 写 EEPROM 并回执 | 解析 `p` 指令（`tools.openbot.org/firmware` 网页配置的底层协议），支持不重新烧录固件就在线开关部件或修改分压比 |

#### 2.2 主循环与非阻塞串口解析
| 函数名 | 位置 | 输入 / 输出 | 一句话理解本质 |
| --- | --- | --- | --- |
| `loop()` | [openbot.ino#L1443-L1582](../firmware/openbot/openbot.ino#L1443-L1582) | 无参 / 死循环调度 | 单片机心跳心脏：每次只处理 1 字节串口、查避障和心跳、刷新电机 PWM、采一次电压，再按各自 `millis()` 间隔发传感器数据 |
| `on_serial_rx()` | [openbot.ino#L2231-L2246](../firmware/openbot/openbot.ino#L2231-L2246) | 读 `Serial.read()` | 每次只从串口收件箱取 1 个字节：不是 `\n` 就暂存后立刻返回，绝不卡死主循环；遇到 `\n` 才触发 `parse_msg()` |
| `process_header()` | [openbot.ino#L2248-L2251](../firmware/openbot/openbot.ino#L2248-L2251) | `char inChar` | 把整条命令的第一个字母记入 `header`，并把状态切为收集正文（`BODY`） |
| `process_body()` | [openbot.ino#L2253-L2259](../firmware/openbot/openbot.ino#L2253-L2259) | `char inChar` | 把后续字符逐个放进草稿纸 `msg_buf[]`，超过 59 字节则丢弃防止内存越界 |
| `parse_msg()` | [openbot.ino#L2261-L2314](../firmware/openbot/openbot.ino#L2261-L2314) | 读 `header` 和 `msg_buf` | 按首字母分发命令（`c`/`h`/`f`/`v`/`w`/`s`/`i`/`p`），处理完后立即清空缓冲区状态等待下一句 |
| `sendData()` | [openbot.ino#L2546-L2556](../firmware/openbot/openbot.ino#L2546-L2556) | `String data` | 统一串口发送封装，自动补全换行符 `println()` |

#### 2.3 电机控制与安全保护
| 函数名 | 位置 | 输入 / 输出 | 一句话理解本质 |
| --- | --- | --- | --- |
| `process_ctrl_msg()` | [openbot.ino#L2079-L2091](../firmware/openbot/openbot.ino#L2079-L2091) | 读 `msg_buf` / 写 `ctrl_left, ctrl_right` | 用 `strtok` 按逗号拆出左右轮目标速度并转为整数 |
| `update_vehicle()` | [openbot.ino#L1645-L1656](../firmware/openbot/openbot.ino#L1645-L1656) | 无参 / 更新四路电机 | 统一驾驶入口，在 DIY 车型中依次调用左右轮更新函数 |
| `update_left_motors()` / `update_right_motors()` | [openbot.ino#L1732-L1746](../firmware/openbot/openbot.ino#L1732-L1746) / [L1758-L1772](../firmware/openbot/openbot.ino#L1758-L1772) | 读 `ctrl_left/right` / 写 `analogWrite` | 负数控制脚 1 给 PWM、脚 2 给 0（反转）；正数脚 1 给 0、脚 2 给 PWM（正转）；0 则按 `COAST_MODE` 滑行或刹车 |
| `stop_left_motors()` / `coast_left_motors()` | [openbot.ino#L1748-L1751](../firmware/openbot/openbot.ino#L1748-L1751) / [L1753-L1756](../firmware/openbot/openbot.ino#L1753-L1756) | 写电机两引脚 | **滑行**是两引脚都置 `0`（自由滚停）；**刹车**是两引脚都置 `255`（电枢短路制动） |
| `process_heartbeat_msg()` | [openbot.ino#L2110-L2117](../firmware/openbot/openbot.ino#L2110-L2117) | 读 `msg_buf` / 刷新看门狗 | 记录手机发来的超时上限 `heartbeat_interval` 并刷新最近一次心跳时间戳 `heartbeat_time = millis()` |
| `stop_at_obstacle()` | [openbot.ino#L1800-L1805](../firmware/openbot/openbot.ino#L1800-L1805) | 读 `distance_estimate` | 当超声波测距 `<= 10 cm` 且左右轮都在正转前进时，强行将 `ctrl_left/right` 清零；允许原地转向或倒车脱困 |

#### 2.4 传感器采集与硬件中断
| 函数名 | 位置 | 输入 / 输出 | 一句话理解本质 |
| --- | --- | --- | --- |
| `get_voltage()` / `send_voltage_reading()` | [openbot.ino#L1589-L1596](../firmware/openbot/openbot.ino#L1589-L1596) / [L2384-L2386](../firmware/openbot/openbot.ino#L2384-L2386) | 读 `vin_array[]` / 串口发 `v...` | 对 `A7` 最近的 10 次 ADC 采样做滑动平均，乘以 `ADC_FACTOR * 3` 还原真实电池电压 |
| `update_speed_lf()` / `update_speed_rf()` | [openbot.ino#L2581-L2587](../firmware/openbot/openbot.ino#L2581-L2587) / [L2590-L2596](../firmware/openbot/openbot.ino#L2590-L2596) | 硬件引脚上升沿中断 | 码盘转过 1 格触发一次，根据当前电机正反转方向对脉冲计数器 `counter_lf/rf` 加 1 或减 1 |
| `send_wheel_reading()` | [openbot.ino#L2392-L2428](../firmware/openbot/openbot.ino#L2392-L2428) | `long duration` / 发 `w<L>,<R>` | 根据窗口时间 `duration` 和码盘孔数（`TICKS_PER_REV = 20`）把脉冲数换算为 RPM 转速并清零计数器 |
| `send_ping()` / `start_timer()` / `stop_timer()` | [openbot.ino#L2516-L2529](../firmware/openbot/openbot.ino#L2516-L2529) / [L2564-L2574](../firmware/openbot/openbot.ino#L2564-L2574) | 异步超声波测距 | 先发 10 us 触发脉冲，再把 `Echo` 上升/下降沿交给中断在后台记录微秒差 `echo_time`，不阻塞主循环 |
| `send_sonar_reading()` | [openbot.ino#L2511-L2513](../firmware/openbot/openbot.ino#L2511-L2513) | 发 `s<距离>` | 把距离估计值（cm）通过串口回报手机 |
| `process_feature_msg()` | [openbot.ino#L2196-L2229](../firmware/openbot/openbot.ino#L2196-L2229) | 回报 `fDIY:...` | App 刚连上发 `f` 握手时，拼出当前机型和所有启用传感器代号 |

### Debugger 实操指南（本地仿真，立即可用）

我们已经为你配置好了 [launch.json](../.vscode/launch.json) 和 [test_openbot.cpp](firmware_sim/test_openbot.cpp)，**不需要连接真车也能单步调试**：

1. **启动方法**：在编辑器打开 [openbot.ino](../firmware/openbot/openbot.ino)，点击行号左侧打红点，直接按 **F5**（或终端执行 `bash myprogram/firmware_sim/run.sh gdb`）。
2. **小白必看两个调试常识**：
   - **`Locals` 里看不到 `MCU` / `OPENBOT` 是正常的**：它们是 `#define` 预处理宏，编译前就已经替换完了，运行期内存里不存在；且 `setup()` 没有局部变量，所以进入 `setup()` 时 `Locals` 为空。
   - **一定要用左侧 `Watch`（监视）面板**：点 `+` 添加下面这组全局变量，就能全程看清整台车状态：
     `ctrl_left`、`ctrl_right`、`sim_hw.pwm_val`、`header`、`msg_buf`、`distance_estimate`、`live`、`Serial.tx_lines`。
3. **推荐的 5 个断点学习实验**（对应 `test_openbot.cpp` 的 7 个场景）：
   - **实验 1（看透非阻塞收信）**：在 `on_serial_rx()`（`L2232`）打断点，看 `msg_buf` 如何一圈 `loop()` 攒 1 个字母，直到 `\n` 才跳进 `parse_msg()`。
   - **实验 2（看懂差速控制）**：只保留 `process_ctrl_msg()`（`L2081`）和 `update_left_motors()`（`L1733`）断点，观察 `"c180,-120"` 如何变成 `sim_hw.pwm_val[5..10]` 的 PWM 值。
   - **实验 3（看懂看门狗急停）**：在 [openbot.ino#L1486-L1489](../firmware/openbot/openbot.ino#L1486-L1489) 打断点，看超时 500 ms 后固件如何自动清零速度。
   - **实验 4（看懂硬件中断算转速）**：在 `update_speed_lf()`（`L2582`）和 `send_wheel_reading()`（`L2394`）打断点，看 20 个脉冲如何算出 `60.00 RPM`。
   - **实验 5（看懂避障拦截）**：在 `stop_at_obstacle()`（`L1801`）打断点，观察 8 cm 障碍物如何拦下 `"c150,150"` 却放行倒车 `"c-120,-120"`。

---

## 三、车载大脑层：Android App `robot/android/`

### 整体架构简述
Android App 采用 **单 Activity + Navigation 多 Fragment + 全局 `Vehicle` 单例 + `MainViewModel` 数据总线** 架构：
- [OpenBotApplication.java](../robot/android/app/src/main/java/org/openbot/app/robot/OpenBotApplication.java#L22-L41)：App 启动时创建全局静态 `Vehicle`（波特率 `115200`）并自动尝试 `connectUsb()`。
- [MainActivity.java](../robot/android/app/src/main/java/org/openbot/app/robot/main/MainActivity.java#L53-L110)：接收系统 USB 串口本地广播和物理手柄按键（`L210-L234`），通过 `MainViewModel.setDeviceData()` 广播给当前页面。
- 核心页面继承树：`ControlsFragment`（串口解析 + 遥控分发）派生出 `RobotInfoFragment` 与 `CameraFragment`（相机取帧流水线），`CameraFragment` 再派生出 `ObjectNavFragment`（人物跟随）、`AutopilotFragment`（自动驾驶）和 `LoggerFragment`（数据采集）。

> 下方模块表中省略了统一的前缀目录：`robot/android/app/src/main/java/org/openbot/app/robot/`。

### 3.1 USB 串口通信与底盘控制
| 类与相对路径 | 函数名 | 行号 | 一句话理解本质 |
| --- | --- | --- | --- |
| [vehicle/Control.java](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Control.java#L7-L22) | `Control(left, right)` / `mirror()` | `L7-L10` / `L20-L22` | 把 AI 或手柄算出的左右轮控制量统一限幅在 `[-1.0, 1.0]`；前置摄像头镜像时 `mirror()` 交换左右轮 |
| [vehicle/Vehicle.java](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L367-L385) | `connectUsb()` / `disconnectUsb()` | `L367-L375` / `L377-L385` | 建立或断开串口连接；连上自动开心跳，断开前先停车并停心跳 |
| [vehicle/Vehicle.java](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L281-L289) | `setControl()` | `L281-L289` | App 统一控制入口：更新目标控制量并立刻调用 `sendControl()` |
| [vehicle/Vehicle.java](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L401-L430) | `getLeftSpeed()` / `sendControl()` | `L401-L407` / `L415-L430` | 把 `[-1, 1]` 乘以速度档位（`128/192/255`），格式化成 **`c%d,%d\n`** 发往串口 |
| [vehicle/Vehicle.java](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L432-L460) | `startHeartbeat()` / `HeartBeatTask.run()` | `L456-L460` / `L448-L454` | 每 **250 ms** 定时发送 **`h750\n`**，给 Nano 续命防止被看门狗停掉 |
| [vehicle/Vehicle.java](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L168-L206) | `requestVehicleConfig()` / `processVehicleConfig()` | `L168-L170` / `L172-L206` | 发 `f\n` 查询车身能力；收到 `DIY:v:i:s:wf:...` 后自动下发 `v250`/`s100`/`w500` 上报频率 |
| [vehicle/Vehicle.java](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/Vehicle.java#L348-L361) | `setIndicator()` | `L348-L361` | 发送 `i1,0\n`（左转）、`i0,0\n`（直行）、`i0,1\n`（右转），同时也是驾驶数据采集的高层意图标签 |
| [vehicle/UsbConnection.java](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/UsbConnection.java#L114-L169) | `startUsbConnection()` / `startSerialConnection()` | `L114-L140` / `L142-L169` | 枚举 USB 设备、申请 OTG 权限并用 `115200 8N1` 打开串口 |
| [vehicle/UsbConnection.java](../robot/android/app/src/main/java/org/openbot/app/robot/vehicle/UsbConnection.java#L66-L81) | `callback` / `onSerialDataReceived()` / `send()` | `L66-L81`, `L171-L178`, `L203-L211` | `send()` 写串口字节；`callback` 把碎片字节按 `\n` 拼成整行广播出去 |
| [common/ControlsFragment.java](../robot/android/app/src/main/java/org/openbot/app/robot/common/ControlsFragment.java#L139-L202) | `getDeviceData().observe(...)` | `L139-L202` | **总解析器**：按首字母分发 Nano 发回的 `r`/`f`/`v`/`s`/`w`/`b` 消息更新 `Vehicle` 状态 |
| [robot/RobotInfoFragment.java](../robot/android/app/src/main/java/org/openbot/app/robot/robot/RobotInfoFragment.java#L98-L210) | `refreshGui()` / `processUSBData()` | `L98-L107` / `L176-L210` | 收到 `r` 后触发 `f` 握手并在界面勾选显示检测到的硬件 |

### 3.2 相机采集与通用推理主流程
| 类与相对路径 | 函数名 | 行号 | 一句话理解本质 |
| --- | --- | --- | --- |
| [common/CameraFragment.java](../robot/android/app/src/main/java/org/openbot/app/robot/common/CameraFragment.java#L130-L177) | `setupCamera()` / `bindCameraUseCases()` | `L130-L144` / `L147-L177` | 配置 CameraX 预览与 `ImageAnalysis`（默认 `720×1280`），将每帧分析器绑定到 `analyzeFrame` |
| [common/CameraFragment.java](../robot/android/app/src/main/java/org/openbot/app/robot/common/CameraFragment.java#L180-L193) | `analyzeFrame(ImageProxy)` | `L180-L193` | 每帧入口：把摄像头 `YUV` 转成 RGB `Bitmap`，交给子类 `processFrame()` 处理，最后关闭 `image` 防阻塞 |
| [utils/YuvToRgbConverter.kt](../robot/android/app/src/main/java/org/openbot/app/robot/utils/YuvToRgbConverter.kt#L37-L66) | `yuvToRgb()` | `L37-L66` | 用 RenderScript 高速将手机相机 3 平面 `YUV_420_888` 转为可显示/可推理的 RGB 图 |
| [env/ImageUtils.java](../robot/android/app/src/main/java/org/openbot/app/robot/env/ImageUtils.java#L165-L228) | `getTransformationMatrix()` | `L165-L228` | 计算裁剪 + 旋转 + 缩放矩阵，把竖屏/横屏手机图精确缩成神经网络要求的尺寸 |

### 3.3 物体检测与人物跟随（Object Tracking）
| 类与相对路径 | 函数名 | 行号 | 一句话理解本质 |
| --- | --- | --- | --- |
| [objectNav/ObjectNavFragment.java](../robot/android/app/src/main/java/org/openbot/app/robot/objectNav/ObjectNavFragment.java#L302-L362) | `recreateNetwork()` | `L302-L362` | 初始化目标检测模型（如 MobileNet-SSD / YOLO）与坐标正逆变换矩阵 |
| [objectNav/ObjectNavFragment.java](../robot/android/app/src/main/java/org/openbot/app/robot/objectNav/ObjectNavFragment.java#L447-L552) | `processFrame()` / `handleDriveCommand()` | `L447-L527` / `L543-L552` | 防重入异步检测目标 → 过滤置信度 `>= 0.5` 的框 → 交给 `MultiBoxTracker` 算控制量并下发底盘 |
| [tflite/Detector.java](../robot/android/app/src/main/java/org/openbot/app/robot/tflite/Detector.java#L61-L315) | `create()` / `recognizeImage()` / `nms()` | `L61-L74`, `L181-L217`, `L274-L315` | 检测器基类：图像转字节缓冲、跑推理、做非极大值抑制（NMS 阈值 `0.25`）去重框 |
| [tflite/DetectorDefault.java](../robot/android/app/src/main/java/org/openbot/app/robot/tflite/DetectorDefault.java#L132-L154) | `getRecognitions()` | `L132-L154` | 解析 SSD/EfficientDet 输出的坐标与类别，只保留指定目标（如 `"person"`） |
| [tracking/MultiBoxTracker.java](../robot/android/app/src/main/java/org/openbot/app/robot/tracking/MultiBoxTracker.java#L154-L202) | `updateTarget()` | `L154-L202` | **人物跟随核心算法**：没检测到人就停 `(0,0)`；检测到人时根据框中心左右偏移（归一化到 `[-1,1]`）算出差速转向，再按框面积占比动态调速（占画面 `25%~75%` 减速，超过 `75%` 即人很近时自动停车） |

### 3.4 端到端自动驾驶策略（Autopilot / TFLite 推理）
| 类与相对路径 | 函数名 | 行号 | 一句话理解本质 |
| --- | --- | --- | --- |
| [tflite/Network.java](../robot/android/app/src/main/java/org/openbot/app/robot/tflite/Network.java#L75-L143) | `Network()` / `convertBitmapToByteBuffer()` | `L75-L113` / `L126-L143` | 加载 `.tflite` 到 CPU/GPU/NNAPI 解释器，并把 `Bitmap` 逐像素喂入输入缓冲 `imgData` |
| [tflite/Autopilot.java](../robot/android/app/src/main/java/org/openbot/app/robot/tflite/Autopilot.java#L40-L118) | `Autopilot()` / `getCropRect()` / `addPixelValue()` | `L40-L59`, `L104-L106`, `L114-L118` | 解析双输入张量（图像 `img_input` + 导航意图 `cmd_input`），裁掉顶部 1/3 无关天空/天花板，像素除以 `255` 归一化 |
| [tflite/Autopilot.java](../robot/android/app/src/main/java/org/openbot/app/robot/tflite/Autopilot.java#L61-L96) | `convertIndicatorToByteBuffer()` / `recognizeImage()` | `L61-L67` / `L69-L96` | 把图像和转向灯指令（`-1/0/1`）一起喂给 TFLite，**模型直接输出二维 `[left, right]`**（不是转向角+油门），再包装成 `Control` 返回 |
| [autopilot/AutopilotFragment.java](../robot/android/app/src/main/java/org/openbot/app/robot/autopilot/AutopilotFragment.java#L396-L453) | `setNetworkEnabled()` / `processFrame()` | `L396-L414` / `L419-L453` | 开启自动驾驶时自动切换高速档（`255`）；后台线程每帧调用 `autopilot.recognizeImage()` 驱动底盘 |

### 3.5 驾驶数据采集与手柄/遥控输入
| 类与相对路径 | 函数名 | 行号 | 一句话理解本质 |
| --- | --- | --- | --- |
| [main/MainActivity.java](../robot/android/app/src/main/java/org/openbot/app/robot/main/MainActivity.java#L210-L234) | `dispatchGenericMotionEvent()` / `dispatchKeyEvent()` | `L210-L219` / `L222-L234` | 在系统最顶层拦截蓝牙手柄的摇杆和按键消息，分发给当前活跃 Fragment |
| [env/GameController.java](../robot/android/app/src/main/java/org/openbot/app/robot/env/GameController.java#L51-L187) | `processJoystickInput()` / `processButtonInput()` | `L126-L187` / `L51-L124` | 过滤摇杆死区，支持双摇杆 / 赛车 / 单摇杆 3 种手感，以及十字键满速操控 |
| [env/PhoneController.java](../robot/android/app/src/main/java/org/openbot/app/robot/env/PhoneController.java#L106-L169) | `connect()` / `connectWebServer()` | `L106-L120` / `L122-L169` | 接收另一台手机或网页发来的远程控制 JSON，推入 `ControllerToBotEventBus` |
| [common/ControlsFragment.java](../robot/android/app/src/main/java/org/openbot/app/robot/common/ControlsFragment.java#L207-L333) | `processKeyEvent()` / `handleControllerEvent()` | `L207-L256` / `L273-L333` | 统一响应手柄键位（如 `A` 启停录制、`X/Y/B` 打转向灯、`R1` 启停 AI）和远程遥控指令 |
| [logging/LoggerFragment.java](../robot/android/app/src/main/java/org/openbot/app/robot/logging/LoggerFragment.java#L365-L697) | `startLogging()` / `stopLogging()` / `processFrame()` | `L365-L414`, `L655-L697` | 录制开关：保存每帧裁剪图 `<frameNum>_crop.jpeg`，并把操控量、转向灯和串口数据发给后台服务记入日志 |
| [logging/LogDataUtils.java](../robot/android/app/src/main/java/org/openbot/app/robot/logging/LogDataUtils.java#L9-L52) | `generate*Message()` | `L9-L52` | 给每条帧号/控制/传感器记录打上 `SystemClock.elapsedRealtimeNanos()` 纳秒级单调时间戳，确保后期对齐 |
| [logging/SensorService.java](../robot/android/app/src/main/java/org/openbot/app/robot/logging/SensorService.java#L109-L507) | `onStartCommand()` / `handleMessage()` / `appendLog()` | `L109-L247`, `L399-L439`, `L499-L507` | 后台写文件服务：在 `sensor_data/` 生成 `rgbFrames.txt`、`ctrlLog.txt`、`indicatorLog.txt` 及手机 IMU 等 CSV 文本 |

### Android Studio Debugger 调试指引
1. **如何连接荣耀 V20（重要提示）**：因为手机下方的 USB-C 口在实车上需要插 OTG 线连 Arduino Nano，建议在荣耀 V20 开发者选项开启 **无线调试（Android 11+）** 或先通过 USB 线 `adb tcpip 5555 && adb connect <手机IP>:5555`，再拔线插回 Nano，这样就能边跑实车边用 Android Studio **Attach Debugger to Android Process**。
2. **推荐的 4 个核心断点**：
   - `ControlsFragment.java` `L144`（收到 Nano 串口回传的第一站，能看到 `header` 和 `body` 原始文本）
   - `Vehicle.java` `L429`（观察发给 Nano 前的最终字符串 `"c..."`）
   - `MultiBoxTracker.java` `L172`（人物跟随调试：不要在 `CameraFragment.analyzeFrame` 常驻断点，否则每帧 30fps 连续卡住；把断点设在 `MultiBoxTracker.updateTarget` 结合条件断点 `trackedObjects.size() > 0` 最清晰）
   - `Autopilot.java` `L89`（看清 `predicted_ctrl[0][0]` 与 `predicted_ctrl[0][1]` 每次推理吐出的左右轮预测值）

---

## 四、自动驾驶训练层：Python 策略训练 `policy/openbot/`

### 核心数据流
```text
手机录制目录 (images/ + sensor_data/{rgbFrames.txt, ctrlLog.txt, indicatorLog.txt})
   └─► associate_frames.match_frame_session()  [按 1ms 窗口对齐时间戳 + 剔除静止帧]
         └─► tfrecord.convert_dataset() 或 dataloader  [标签除以 255 映射到 [-1, 1]]
               └─► data_augmentation  [色彩随机扰动 + 可选水平翻转/指令扰动]
                     └─► models.pilot_net + losses.sq_weighted_mse_angle ─► model.fit()
                           └─► utils.generate_tflite() ─► best.tflite (导出装回手机)
```

### 4.1 训练入口与主流程
| 相对路径 | 类 / 函数名 | 行号 | 一句话理解本质 |
| --- | --- | --- | --- |
| [train.py](../policy/openbot/train.py#L46-L88) | `Hyperparameters` | `L46-L88` | 超参数大管家：默认 `MODEL="pilot_net"`、`BATCH_SIZE=128`、`LR=0.0003`、`NUM_EPOCHS=100` |
| [train.py](../policy/openbot/train.py#L608-L630) | `start_train()` | `L608-L630` | **总调度函数**：依次完成“加载数据 → 生成训练集预览图 `train_preview.png` → 训练 `do_training` → 评估与导出 `do_evaluation`” |
| [train.py](../policy/openbot/train.py#L381-L492) | `do_training()` | `L381-L492` | 构建神经网络、绑定加权角度损失函数与 Adam 优化器、执行 `model.fit()` 训练循环 |
| [train.py](../policy/openbot/train.py#L495-L605) | `do_evaluation()` | `L495-L605` | 训练结束后画曲线图、把 3 个 checkpoint 转为 `.tflite`、测测试集误差并检验 TF 与 TFLite 一致性 |
| [train.py](../policy/openbot/train.py#L633-L734) | `create_tfrecord()` / CLI 入口 | `L633-L648` / `L651-L734` | 命令行入口：解析 `--model`、`--create_tf_record`、`--no_tf_record`、`--flip_aug` 等参数启动训练 |
| [server/api.py](../policy/openbot/server/api.py#L56-L211) | `upload` / `train` | `L56-L65` / `L180-L211` | 网页可视化训练后台（`python -m openbot.server`，端口 `8000`），接收手机一键上传的采集压缩包并触发训练 |

### 4.2 数据集对齐、加载与增强
| 相对路径 | 类 / 函数名 | 行号 | 一句话理解本质 |
| --- | --- | --- | --- |
| [associate_frames.py](../policy/openbot/associate_frames.py#L79-L107) | `associate()` | `L79-L107` | 核心时间戳对齐：图像帧和手柄控制是异步记录的，此函数为每帧找 1 ms 容差内最近的控制记录 |
| [associate_frames.py](../policy/openbot/associate_frames.py#L130-L259) | `match_frame_session()` | `L130-L259` | 把 `rgbFrames` + `ctrlLog` + `indicatorLog` 三表合一，默认剔除 `left==0 && right==0` 的原地发呆静止帧，产出 `matched_frame_ctrl_cmd_processed.txt` |
| [tfrecord.py](../policy/openbot/tfrecord.py#L81-L139) | `convert_dataset()` | `L81-L139` | 把散落的图片和标签打包成连续大文件 `train.tfrec` / `test.tfrec`，大幅加快训练读取速度 |
| [tfrecord_utils.py](../policy/openbot/tfrecord_utils.py#L36-L88) | `create_example_autopilot()` / `parse_tfrecord_fn_autopilot()` | `L76-L88` / `L36-L52` | 打包/解包单条样本：**将左右轮标签除以 `255.0` 归一化到 `[-1, 1]`**，图像像素归一化到 `[0, 1]` |
| [dataloader.py](../policy/openbot/dataloader.py#L8-L95) | `dataloader` 类 | `L8-L95` | 使用 `--no_tf_record` 不打包直接读图片时，用哈希表查图片对应标签并同样除以 `255.0` |
| [train.py](../policy/openbot/train.py#L197-L373) | `load_tfrecord()` / `load_data()` | `L197-L308` / `L311-L373` | 两条数据加载路径，自动从首张样本识别图像宽高，拼成 `((image, cmd), [left, right])` 数据流 |
| [data_augmentation.py](../policy/openbot/data_augmentation.py#L10-L52) | `augment_img()` / `augment_cmd()` / `flip_sample()` | `L10-L24`, `L27-L43`, `L46-L52` | 仅用于训练集：`augment_img` 默认调色相亮度抗光照变化；`flip_sample` 左右镜像图片的同时把指令取反、左右轮标签互换 |

### 4.3 神经网络模型结构
| 相对路径 | 函数名 | 行号 | 一句话理解本质 |
| --- | --- | --- | --- |
| [models.py](../policy/openbot/models.py#L10-L75) | `create_cnn()` / `create_mlp()` | `L10-L62` / `L65-L75` | 两个基础积木：CNN 提取路况画面特征，MLP 处理高层转向意图指令 |
| [models.py](../policy/openbot/models.py#L78-L113) | `pilot_net()` | `L78-L113` | **二期默认首选**：5 层卷积 + 全连接，在输出端多次残差拼接原始转向指令，防止视觉特征把“左转/右转指令”淹没，最终输出 `[left, right]` |
| [models.py](../policy/openbot/models.py#L116-L236) | `cil_mobile()` / `cil_mobile_fast()` / `cil()` | `L116-L155`, `L158-L196`, `L199-L236` | 其他可选模型架构（轻量高速版到重型基准版），输入输出格式完全一致 |

### 4.4 损失函数、评估指标与 TFLite 导出
| 相对路径 | 函数名 | 行号 | 一句话理解本质 |
| --- | --- | --- | --- |
| [losses.py](../policy/openbot/losses.py#L56-L63) | `sq_weighted_mse_angle()` | `L56-L63` | **关键巧思**：因为直行数据占多数，按 `(|right - left| + 0.05)^2` 加权，转弯越急错误惩罚越大，逼着模型学会转弯 |
| [metrics.py](../policy/openbot/metrics.py#L6-L17) | `angle_metric()` / `direction_metric()` | `L6-L9` / `L12-L17` | 评估转向差值是否小于 `0.1`，以及左右转方向判断对不对 |
| [callbacks.py](../policy/openbot/callbacks.py#L21-L78) | `checkpoint_best_val_cb` 等 | `L47-L57` | 自动保存验证集最优模型 `cp-best-val.ckpt`、最新断点 `cp-last.ckpt` 及 `log.csv` |
| [utils.py](../policy/openbot/utils.py#L117-L209) | `generate_tflite()` / `save_tflite()` / `compare_tf_tflite()` | `L117-L121`, `L124-L125`, `L141-L209` | 将模型转为带默认优化的 `.tflite`（产出 `best.tflite` 等），并用 `Interpreter` 校验转换前后误差不超过 10% |

### VS Code Python Debugger 调试指引
二期采回一小批数据后，不要一上来就跑 100 轮训练，可以用编辑器 Python Debugger 跑 **1 轮小数据**透视全流程：
1. 在 `.vscode/launch.json` 新建一条 `"type": "debugpy"`（或 Python）配置，启动 `policy/openbot/train.py`，传参：`--no_tf_record --num_epochs 1 --batch_size 8`（先跳过打包，直读图片方便断点进图里）。
2. **推荐 3 个断点**：
   - `associate_frames.py` `L156`（看 `rgbFrames` 和 `ctrlLog` 是怎么在 `match_frame_session` 里按时间对上的）
   - `data_augmentation.py` `L46`（若开了 `--flip_aug`，看左右翻转时标签 `[left, right]` 是如何同时互换的）
   - `utils.py` `L141`（在 `compare_tf_tflite` 里对比 Python Keras 原模型和手机即将加载的 `.tflite` 输出是否一致）

---

## 五、遥控端与本机测试工具速查

| 目录 / 文件 | 入口 | 适用场景 |
| --- | --- | --- |
| 蓝牙手柄（PS4 / Xbox） | 无需电脑代码，直接蓝牙配对荣耀 V20 | **一期/二期采数据首选**，手感最好，支持按键直接开关录制和打转向灯 |
| [controller/node-js/](../controller/node-js/README.md) | `npm start`（浏览器 `8081` 端口） | 同 Wi-Fi 下电脑浏览器键盘控车 + WebRTC 实时视频 |
| [controller/python/](../controller/python/README.md) | `keyboard-pygame.py` / `keyboard-click.py` | 适合在电脑上写 Python 脚本控制小车（支持 `--video` 看 RTSP 视频） |
| [controller/flutter/](../controller/flutter/README.md) | `lib/main.dart`（或装 Release APK） | 用另一台闲置手机充当带视频回传的无线遥控器 |
| [controller/web-server/](../controller/web-server/README.md) | `npm start` | 云端公网远程控车与视频信令转发 |
| [myprogram/firmware_sim/](firmware_sim/run.sh) | `bash myprogram/firmware_sim/run.sh` / `run.sh gdb` | **无需硬件**，在本地电脑用 `gdb` / VS Code F5 调试真实 `openbot.ino` 固件 |

---

## 六、按三阶段计划安排你的调试学习顺序

对照 [OpenBot三阶段复现与提升计划.md](OpenBot三阶段复现与提升计划.md)，你不需要一次性把几千行代码全看完，按阶段“用到哪段调哪段”最省力：

1. **W1–W2（当前阶段：跑通硬件与串口通信）**
   - 用本机 F5 调试完 [openbot.ino](../firmware/openbot/openbot.ino) 的 5 个断点实验，彻底吃透 `r`/`f`/`c`/`h` 协议；
   - 真板烧录后连荣耀 V20，对照 `UsbConnection.java` 和 `ControlsFragment.java` 确认双方握手通过。
2. **W5（一期收尾/二期起步：人物跟随）**
   - 在荣耀 V20 跑通 `Object Tracking`，顺便用 Android Studio 看一遍 `MultiBoxTracker.updateTarget()`（`L154-L202`）里那几十行左右差速与框面积减速代码——这是全项目最容易看懂的视觉控制闭环。
3. **W6–W8（二期核心：自采数据训练与自动驾驶）**
   - 录完第 1 段小视频后，用 Python Debugger 跑通 `associate_frames.py` → `train.py` → `utils.py` 导出 `best.tflite`；
   - 装回手机时对照 `Autopilot.java`（`L69-L96`）和 `AutopilotFragment.java`（`L419-L453`），体会电脑训练的 `[left, right]` 是如何在手机上实时驱动两个轮子的。
