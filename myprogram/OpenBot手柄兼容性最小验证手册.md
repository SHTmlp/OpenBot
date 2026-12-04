# OpenBot 手柄兼容性最小验证手册

> **适用对象**：已有《双人成行》一拖二接收器无线手柄（确认能否直连车载手机 **荣耀 V20**）  
> **测试所需时间**：5–10 分钟（**无需等待小车、电池或 Arduino Nano 到货**）  
> **源码映射依据**：[`ControlsFragment.java`](../robot/android/app/src/main/java/org/openbot/app/robot/common/ControlsFragment.java)、[`GameController.java`](../robot/android/app/src/main/java/org/openbot/app/robot/env/GameController.java)、[`ControllerMappingFragment.java`](../robot/android/app/src/main/java/org/openbot/app/robot/controller/ControllerMappingFragment.java)

---

## 一、测试目的与核心前提

装车运行时，荣耀 V20 唯一的 USB-C 接口**必须通过 OTG 转接头连接 Arduino Nano**。因此：

- 手柄如果想**直接控制车上的荣耀 V20**，就**必须能够脱离 USB 无线接收器**，通过手机**标准蓝牙**直接配对。
- “一个接收器带两个手柄”的套装大多数采用 **2.4 GHz 私有无线协议**（并不一定包含标准蓝牙模块），少数双模手柄才支持无接收器直连手机。
- 本手册通过 3 步最小实验，帮你今晚到家后快速得出“能直接用”或“改用替代控制方案”的明确结论。

---

## 二、测试前准备（1 分钟）

- [ ] **给手柄充好电 / 确认电池有电**（只需先拿 1 号手柄做测试）。
- [ ] **收起那个 USB 无线接收器**（测试蓝牙时**不要**插到手机上，也不要插在电脑上）。
- [ ] **手机准备**：确认荣耀 V20 已安装 **OpenBot Robot App**。
- [ ] **抄录手柄铭牌信息**（方便判断模式按键或后续留档）：
  - 手柄品牌 / 背面型号：__________________________
  - 背面是否有印刷模式说明（如 XInput / Android / Switch / BT）：__________________________

---

## 三、三步最小验证流程

### 步骤 1：裸蓝牙配对测试（决定性关卡）

1. 打开荣耀 V20 的 **设置 → 蓝牙**，开启蓝牙并点击搜索新设备。
2. 在**不插接收器**的前提下，拿起手柄依次尝试以下常见蓝牙配对触发组合（每次长按 **3–5 秒**，观察手柄指示灯是否出现快闪）：
   - [ ] 长按 **`Home` 键**（或中间电源/配对小圆点键）
   - [ ] 组合长按 **`Home + X`**（常见 Android / XInput 标准蓝牙模式）
   - [ ] 组合长按 **`Home + A`** / **`Home + B`** / **`Home + Y`**
   - [ ] 组合长按 **`Share + Home`**（部分兼容 PS4 协议的手柄）
3. **观察并判定结果**：
   - **情况 1（通过）**：荣耀 V20 搜到类似 `Xbox Wireless Controller`、`Gamepad`、`Wireless Controller` 或手柄型号蓝牙名，且成功完成配对 → **继续执行步骤 2**。
   - **情况 2（不通过）**：尝试完所有模式组合后手机仍完全搜不到，或背面/说明书明确只支持 2.4G 接收器 → **判定为纯 2.4 GHz 私有协议手柄，不能直连车上 V20**。此时无需继续步骤 2–3，直接跳到**第五节替代方案**。
     - *（可选 2 分钟加测，为方案 C 留底）*：把 USB 接收器插到电脑上，在 Windows 按 `Win + R` 运行 `joy.cpl`（或浏览器打开 Gamepad Tester），确认电脑能否正常识别出两支手柄的摇杆与按键。

---

### 步骤 2：Robot App 内置控制器映射测试（Controller Mapping）

1. 蓝牙配对成功后，打开荣耀 V20 上的 **OpenBot Robot App**。
2. 进入 **控制器映射（Controller Mapping）** 页面（对应源码 [`ControllerMappingFragment.java`](../robot/android/app/src/main/java/org/openbot/app/robot/controller/ControllerMappingFragment.java)）。
3. 逐项拨动摇杆与按键，核对屏幕上的手柄图示是否同步高亮/移动：
   - [ ] **左摇杆（Left Stick）**：上下左右推动时，屏幕左摇杆圆点顺滑跟随，松手回中。
   - [ ] **右摇杆（Right Stick）**：上下左右推动时，屏幕右摇杆圆点顺滑跟随，松手回中。
   - [ ] **L2 / R2 扳机键**：按压时屏幕对应指示高亮（若扳机只有开关量无线性值或无反应，可在步骤 3 切用 `JOYSTICK` 或 `DUAL` 模式绕过）。
   - [ ] **功能按键**：对照下表重点检查 `A`、`L1`、`R1`、`L3/R3`、`X/B/Y`、`Start` 是否一一对应无错位：

| 手柄物理按键（Xbox / PS） | OpenBot App 内部功能（严格核对自 `ControlsFragment.java`） | 实际用途 |
| --- | --- | --- |
| **`A`**（PS `×`） | `CMD_LOGS` | **开始 / 停止数据采集与日志录制** |
| **`L1`** | `CMD_DRIVE_MODE` | **切换驾驶模式**（`GAME` → `JOYSTICK` → `DUAL`） |
| **`R1`** | `handleNetworkCommand()` | **开启 / 关闭神经网络自动驾驶** |
| **`L3` / `R3`**（按压左/右摇杆） | `CMD_SPEED_DOWN` / `CMD_SPEED_UP` | **降低 / 提高速度档位** |
| **`X`**（PS `□`） | `CMD_INDICATOR_LEFT` | **左转向灯**开关 |
| **`B`**（PS `○`） | `CMD_INDICATOR_RIGHT` | **右转向灯**开关 |
| **`Y`**（PS `△`） | `CMD_INDICATOR_STOP` | **关闭转向灯** |
| **`Start`**（PS `Options`） | `CMD_NOISE` | **开启 / 关闭采集噪声注入** |
| **`R2` / `L2`**（`GAME` 模式） | 油门前进 / 刹车倒车 | `GAME` 模式下配合左摇杆转向 |

> **按键错位处理**：如果按 `A` 却亮了 `B` 或摇杆轴不对，先在 V20 蓝牙里“取消配对”，换用步骤 1 中的另一组模式键（重点试 **`Home + X`** 切标准 Android/XInput 模式）重新配对再测。

---

### 步骤 3：Free Roam / Data Collection 实时控制值与回零验证

1. 在 Robot App 中进入 **Free Roam（自由行驶）** 或 **Data Collection（数据采集）** 界面。
2. 将控制方式（Control Mode）切换为 **手柄（Gamepad）**。
3. 依次测试 3 项实际驾驶动作：
   - [ ] **驾驶模式切换**：按 **`L1`**，能听到/看到驾驶模式在 `GAME`、`JOYSTICK`、`DUAL` 间正常切换。
   - [ ] **摇杆与油门回零（防漂移检查）**：在自己顺手的模式下推动摇杆/扳机，界面上的**左右轮控制输出值**应平滑连续变化；**彻底松手后必须准确回到 `0`（不自行微动或卡在非零数值）**。
   - [ ] **录制触发**：按 **`A`** 键（PS `×`），能够正常响应录制启停（需要权限时先授予存储权限）。

**通过判定**：步骤 1–3 全部打勾，即可确认这副手柄**可直接用于 OpenBot 实车遥控与数据采集**，无需再额外购买新手柄。

---

## 四、测试结果记录表（今晚测完填写）

| 记录项 | 填写内容 |
| --- | --- |
| 测试日期 | 2026-12-__ |
| 手柄型号 / 模式说明 | |
| **步骤 1（裸蓝牙）** | `[ ] 通过` / `[ ] 不通过`；触发组合键：________；蓝牙设备名：________ |
| **步骤 2（映射界面）** | `[ ] 正常` / `[ ] 异常`；异常按键或缺失扳机情况：________ |
| **步骤 3（回零与功能）** | `[ ] 归零稳定` / `[ ] 有漂移`；推荐驾驶模式：`[ ] GAME` `[ ] JOYSTICK` `[ ] DUAL` |
| **（可选）电脑插接收器** | `[ ] joy.cpl 识别正常` / `[ ] 无法识别` / `[ ] 未测` |
| **最终结论** | `[ ] 直连 V20 可用` / `[ ] 改走方案 A（Turbo 3）` / `[ ] 改走方案 B/C（电脑端）` |

---

## 五、若步骤 1 不通过（纯 2.4G 手柄）的 3 个零成本替代方案

即使确认这副手柄无法蓝牙直连手机，结合你手头已有设备也**不需要急着买新手柄**：

1. **方案 A：用「小米 Turbo 3」作为遥控器（最省事，推荐一期首选）**
   - 在小米 Turbo 3 上安装官方 **OpenBot Controller（Flutter）** 应用，参考 [controller/README.zh-CN.md](../controller/README.zh-CN.md)。
   - 两台手机连入同一 Wi-Fi（或由 Turbo 3 开热点给荣耀 V20 连），即可实现双摇杆触屏遥控 + 实时视频图传，完全不占用车上 V20 的 USB-C 口。
2. **方案 B：用电脑键盘 Wi-Fi 遥控**
   - 直接运行仓库自带的 [Python 控制器](../controller/python/README.md)（`keyboard-pygame.py` 或 `keyboard-click.py`）或 [Node.js 控制器](../controller/README.zh-CN.md)，用 `WASD` 在同一局域网下遥控并采集数据。
3. **方案 C：曲线复用你的 2.4G 手柄（想保留实体手柄手感时）**
   - 把 USB 接收器插在**电脑**上（前提是步骤 1 末尾的 `joy.cpl` 能识别到摇杆），后续基于 [`controller/python/keyboard-pygame.py`](../controller/python/keyboard-pygame.py) 用 `pygame.joystick` 读取 2.4G 手柄信号，再通过 Wi-Fi 转发给车上的荣耀 V20。这样既能用上现有手柄，又不占用车上手机唯一的 USB-C 口。
