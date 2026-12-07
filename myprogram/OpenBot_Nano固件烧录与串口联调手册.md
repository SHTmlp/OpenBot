# OpenBot Nano 固件烧录与串口联调手册

> **适用目标**：将 OpenBot 固件烧录至 **Arduino Nano（ATmega328P / CH340）**，完成电脑端串口握手自检，并打通 **「蓝牙手柄 → 荣耀 V20 → USB-C OTG → Nano」** 全链路通信。  
> **参考依据**：[openbot.ino](../firmware/openbot/openbot.ino)、[openbot_settings.h](../firmware/openbot/openbot_settings.h)、[官方固件中文说明](../firmware/README.zh-CN.md)、[OpenBot硬件接线手册](OpenBot硬件接线手册.md)

---

## 一、适用环境与前置检查

### 1.1 硬件清单（本阶段仅需桌面裸板）
- **Arduino Nano** 一块（ATmega328P，5V 逻辑；常见国产板 USB 转串口芯片为 CH340）。
- **USB 数据线** 一根（对应你手头 Nano 的 Mini-USB / Micro-USB / Type-C 接口）。
- **电脑** 一台（Windows / Linux / macOS 均可，用于烧录与串口自检）。
- **荣耀 V20 + USB-C OTG 转接头 + 已配对 HID 模式的蓝牙手柄**（用于第 6 节联调）。

### 1.2 安全与连线铁律
- **不接电池与电机**：阶段 1 做固件烧录和串口联调时，**不要接 18650 电池、不要接 L298N 驱动板、不要插任何杜邦线**，仅用一根 USB 数据线供电即可。
- **绝不外接 5V 防反灌**：后续装车后，只要手机 OTG 或电脑 USB 连着 Nano，**Nano 的 `5V` 引脚必须保持悬空**（仅接 `GND` 共地），详见 [OpenBot硬件接线手册](OpenBot硬件接线手册.md#22-必须遵守的-4-条电气安全铁律)。
- **先排除“纯充电线”**：只带供电芯的线插上电脑后 Nano 电源灯会亮，但电脑完全不会出现串口设备。若插上没新串口，优先换一根明确能传手机/相机数据的线。

---

## 二、驱动与串口权限准备

| 电脑系统 | 操作步骤 | 确认方法 |
| --- | --- | --- |
| **Windows** | 若使用国产 CH340 克隆 Nano，先安装官网 [WCH340 驱动](http://www.wch.cn/downloads/CH341SER_EXE.html)（原厂 FT232/CP2102 免装或自动安装） | 右键开始菜单 → **设备管理器** → 展开 **端口 (COM 和 LPT)**，插拔 Nano 时应看到如 `USB-SERIAL CH340 (COM5)` 的新增端口号 |
| **Linux** | Ubuntu/Debian 主流内核已内置 `ch341` 驱动，但普通用户需要串口读写权限：`sudo usermod -aG dialout $USER`（执行后需注销重登生效） | 插拔 Nano 后运行 `ls -l /dev/ttyUSB*`（或 `/dev/ttyACM*`），确认设备节点存在 |
| **macOS** | 新版 macOS 通常自带 CH34x 驱动；若未识别可安装 [WCH340 Mac 驱动](http://www.wch.cn/download/CH341SER_MAC_ZIP.html) | 终端运行 `ls /dev/cu.*`，插拔对比找出 `/dev/cu.usbserial-*` 或 `/dev/cu.wchusbserial*` |

---

## 三、烧录方式 A（推荐）：Arduino IDE 本地编译烧录

仓库已在 `firmware/openbot/` 下预创建阶段 1 配置文件 [openbot_settings.h](../firmware/openbot/openbot_settings.h)：
- `firmware/.gitignore` 已忽略该文件，不会污染原始 [openbot.ino](../firmware/openbot/openbot.ino) 或 git 提交记录。
- 阶段 1 配置把电压分压、超声波、测速、LED、OLED 等外设全部设为 `0`，避免空引脚干扰串口输出。

### 3.1 安装依赖库
1. 打开 **Arduino IDE** → 顶部菜单 **`工具 (Tools)` → `管理库 (Manage Libraries...)`**。
2. 搜索 **`PinChangeInterrupt`**（作者：**Nico Hood**），点击安装最新版。
   - *说明*：阶段 1 传感器全关时源码不会触发 `#include "PinChangeInterrupt.h"`，但提前装好后，后续阶段 4/5 打开超声波和测速开关时可直接编译通过。
   - *提示*：首轮不接 OLED 时，无需安装 `Adafruit_SSD1306` / `Adafruit_GFX`。

### 3.2 打开工程与板卡设置
1. 用 Arduino IDE 打开：`firmware/openbot/openbot.ino`（IDE 会自动识别同目录下的 `openbot_settings.h`）。
2. 在顶部 **`工具 (Tools)`** 菜单确认以下 3 项：
   - **开发板 (Board)**：`Arduino AVR Boards` → **`Arduino Nano`**
   - **处理器 (Processor)**：先选 **`ATmega328P (Old Bootloader)`**（绝大多数国产 Nano 为旧版引导程序；如果上传报错超时，再改选 **`ATmega328P`** 重试）
   - **端口 (Port)**：选择第二步中确认的 Nano 串口（如 `COM5` 或 `/dev/ttyUSB0`）

### 3.3 编译并上传
1. 点击左上角 **「✓ 验证 (Verify)」** 确认编译无误。
2. 点击 **「→ 上传 (Upload)」**，等待底部控制台显示 **`上传成功 (Done uploading)`**（同时可见 Nano 板载 TX/RX LED 快速闪烁数秒）。

---queren

## 四、烧录方式 B（免环境备选）：官方网页端一键烧录

如果暂时不想在电脑上装 Arduino IDE，可使用官方提供的浏览器在线工具：

1. 使用桌面版 **Chrome** 或 **Edge** 打开：[tools.openbot.org/firmware](https://tools.openbot.org/firmware/)。
2. 在页面中选择：
   - 车型：**`DIY`**，MCU：**`Arduino Nano`**
   - 部件开关：按当前阶段取消勾选尚未连接的传感器（阶段 1 全部取消勾选）。
3. 点击刷写按钮，在浏览器弹窗中选择 Nano 对应的串口完成烧录。
4. **后续增量改开关技巧**：以后接上新传感器后，不需要重新编译上传固件，只需连上同一个网页点击 **`Update settings only`**，即可将新启用的外设配置写入 Nano 的 EEPROM（由 `openbot.ino` 中的 `load_live_settings()` 读取生效）。

---

## 五、电脑端串口监视器自检

固件上传成功后，立即在电脑端做串口协议握手确认：

1. 点击 Arduino IDE 右上角放大镜图标打开 **串口监视器 (Serial Monitor)**（打开前确保没有其他串口助手占用端口）。
2. **检查右下角两个关键参数**（缺一不可）：
   - **波特率**：选 **`115200 baud`**
   - **行尾结束符**：**必须选 `换行符 (Newline)` / `LF`**  
     > **关键原因**：在 [openbot.ino](../firmware/openbot/openbot.ino#L683) 中，消息结束符固定为 `char endChar = '\n'`。如果保持默认的“无行尾 (No line ending)”，发送 `f` 后固件会一直等待换行符，**不会有任何返回**。
3. 按一下 Nano 板载白色/红色 **RESET（复位）** 小按钮，观察窗口是否打印出以下三行（阶段 1 配置精确输出）：
   ```text
   r
   OpenBot DIY (Nano): none
   OpenBot settings: openbot_settings.h
   ```
   - `r`：表示固件已启动并就绪。
   - `OpenBot DIY (Nano): none`：表示已识别为 DIY 车型且阶段 1 暂时关闭了全部可选传感器。
   - `OpenBot settings: openbot_settings.h`：确认配置确实来自你新建的 `openbot_settings.h`（而非默认全开的 `openbot.ino`）。
4. 在串口监视器顶部输入框输入 **`f`** 并回车发送，确认立即返回：
   ```text
   fDIY:
   ```
   看到 `fDIY:` 即证明 **Nano 固件运行与串口双向收发 100% 正常**。

### 常用串口调试指令速查（选 `115200` + `Newline`）

| 指令 | 格式示例 | 作用 | 阶段 1–2 验证用途 |
| --- | --- | --- | --- |
| **`f`** | `f` | 查询车型与已启用功能特征串 | 阶段 1 握手确认返回 `fDIY:` |
| **`c`** | `c128,128` / `c0,0` | 设置左右轮目标 PWM（范围 `-255` ~ `255`） | 阶段 2 架空测试电机转向与停止 |
| **`h`** | `h500` | 心跳看门狗超时毫秒数（`-1` 关闭） | 断连保护：超时无新指令自动停车 |
| **`v`** | `v1000` | 设置电压上报间隔（ms）并回传阈值 | 阶段 3 接分压电阻后校验电池电压 |
| **`s`** | `s1000` | 设置超声波测量间隔（ms） | 阶段 4 接 HC-SR04 后校验测距 |
| **`w`** | `w1000` | 设置轮速 RPM 上报间隔（ms） | 阶段 5 接前轮测速后校验码盘计数 |

---

## 六、荣耀 V20 USB OTG + 蓝牙手柄全链路联调

电脑串口自检通过后，**关闭 Arduino IDE 串口监视器并拔掉电脑 USB**，在桌面上提前跑通软件与通信全链路：

1. **物理连接**：
   `荣耀 V20` → `USB-C OTG 转接头` → `刚才那根 Nano USB 数据线` → `Arduino Nano`
   - *交叉排查技巧*：如果接上后 V20 完全没反应，可先拔掉 Nano，把普通 **USB 鼠标**插到这个 OTG 转接头上——如果手机屏幕能出现鼠标指针，说明 V20 和 OTG 转接头均正常，重点查 Nano 接口或数据线。
2. **App 授权与握手**：
   - 打开手机上的 **OpenBot Robot App**。
   - 弹出「是否允许 OpenBot 访问该 USB 设备」时点击 **确定/允许**（若未弹窗，进 App 的 **USB** 页面手动点连接，波特率保持 **`115200`**）。
   - 进入 **Robot Info（机器人信息）** 页面，确认车型已识别并显示为 **`DIY`**（若仍显示未连接，尝试重新插拔一次 OTG 转接头）。
3. **串联蓝牙手柄闭环测试**：
   - 打开手机蓝牙，连接已切到 **HID 模式**的手柄（不要用 `GAMEPAD V3` 触屏模式）。
   - 进入 App 的 **Free Roam（自由行驶）** 页面，将控制方式（Control Mode）切换为 **Gamepad**。
   - 推动手柄摇杆/扳机，观察屏幕左右轮控制值变化的同时，低头看 **Nano 板上的 `RX`（接收）指示灯**——若随摇杆推动高频闪烁，即证明：
     **`蓝牙手柄 → 荣耀 V20 (Robot App) → USB OTG → Arduino Nano 串口指令接收`** 整条通信控制链路已完全跑通！

---

## 七、后续硬件阶段 `openbot_settings.h` 修改对照表

每完成一阶段接线与万用表检查后，按下面对照修改 [openbot_settings.h](../firmware/openbot/openbot_settings.h) 并重新上传（`1` 为开启，`0` 为关闭）：

| 硬件阶段 | 本阶段新增硬件 | 需要改为 `1` 的宏 | 串口 `f` 命令预期返回 |
| --- | --- | --- | --- |
| **阶段 1（当前）** | 仅 Nano 裸板 | 全保持 `0` | `fDIY:` |
| **阶段 2** | 电源开关 + L298N + 4 颗电机 | 仍全保持 `0`（PWM 控制无须开关） | `fDIY:` |
| **阶段 3** | 20 kΩ + 10 kΩ 分压电阻接 `A7` | `#define HAS_VOLTAGE_DIVIDER 1` | `fDIY:v:` |
| **阶段 4** | 超声波 HC-SR04（`Trig->D12`, `Echo->D11`） | `#define HAS_SONAR 1` | `fDIY:v:s:` |
| **阶段 5** | 前轮光电测速（`D2`, `D3`）+ 20 孔码盘 | `#define HAS_SPEED_SENSORS_FRONT 1` | `fDIY:v:s:wf:` |

> **说明**：如果阶段 1–5 全部接齐（除了首轮未采购的转向灯 LED 和 OLED），`HAS_INDICATORS` 和 `HAS_OLED` 继续保持 `0` 即可，最终 `f` 返回 `fDIY:v:s:wf:`。

---

## 八、高频报错排错表与本地仿真注意事项

| 现象 / 报错信息 | 常见原因 | 解决办法 |
| --- | --- | --- |
| `avrdude: stk500_recv(): programmer is not responding` / 上传超时 | 1. 处理器选错 Bootloader<br>2. 串口被其他软件占用<br>3. 线缆接触不良 | 1. 在 `工具 → 处理器` 切换 `ATmega328P (Old Bootloader)` 与 `ATmega328P` 重试<br>2. 关闭串口调试助手/网页烧录页<br>3. 换 USB 口或短一点的数据线 |
| `工具 → 端口` 里找不到新串口（灰显或只有 COM1） | 1. 未装 CH340 驱动<br>2. 使用了纯充电线<br>3. Linux 无 `dialout` 权限 | 1. 安装 CH340 驱动并重启电脑<br>2. 更换确定带数据线芯的 USB 线<br>3. Linux 执行 `sudo usermod -aG dialout $USER` 并重新登录 |
| 编译报错 `PinChangeInterrupt.h: No such file or directory` | 开启了超声波或测速，但未安装中断库 | 在 Arduino IDE `管理库` 搜索并安装 Nico Hood 的 `PinChangeInterrupt` |
| 串口监视器满屏乱码 | 波特率不是 `115200` | 将串口监视器右下角波特率改回 **`115200`** |
| 发 `f` 没有任何反应 | 串口监视器行尾选了“无行尾” | 将右下角行尾改为 **`换行符 (Newline)`** |
| 手机插 OTG 后 App 不弹窗也不显示 `DIY` | OTG 供电/通信异常或部分手机需手开 OTG | 1. 用 USB 鼠标验证 OTG 转接头<br>2. 检查手机设置里是否有“OTG 连接”开关<br>3. 确认未误把 L298N `5V` 接到 Nano `5V` |

### ⚠️ 给开发调试的特别提示（与 `firmware_sim` 仿真脚本的关系）
- 本目录下有一套本地固件仿真测试 [firmware_sim/run.sh](firmware_sim/run.sh)，它同样直接包含 `firmware/openbot/openbot.ino`。
- 该仿真脚本的场景 1、4、5、6、7 断言依赖 **DIY 默认全开启传感器**（`fDIY:v:i:s:wf:`）。
- 当 `firmware/openbot/openbot_settings.h` 存在且把传感器设为 `0` 时，运行 `run.sh` 会因为配置不同而断言失败。**如果后续需要重新跑桌面仿真或 GDB 单步调试**，只需先将 `openbot_settings.h` 临时改名为 `openbot_settings.h.bak`，测完再改回即可。

---

## 九、阶段 1 验收记录表

| 检查项 | 状态 | 备注 / 实测记录 |
| --- | --- | --- |
| 电脑端识别 Nano 串口 | `[ ] 通过` | 端口号（如 COM5 / /dev/ttyUSB0）：________；Bootloader：`[ ] Old` / `[ ] New` |
| Arduino IDE 成功烧录 `openbot.ino` + `openbot_settings.h` | `[ ] 通过` | 烧录方式：`[ ] Arduino IDE` / `[ ] 网页版` |
| 串口监视器（`115200` + `Newline`）自检 | `[ ] 通过` | 复位输出 `OpenBot settings: openbot_settings.h`，发 `f` 返回 `fDIY:` |
| 荣耀 V20 OTG + Robot App 握手 | `[ ] 通过` | Robot Info 显示车型 `DIY` |
| 蓝牙手柄 → 手机 → OTG → Nano 联动 | `[ ] 通过` | Free Roam 推摇杆时 Nano 板载 RX 灯同步闪烁 |
