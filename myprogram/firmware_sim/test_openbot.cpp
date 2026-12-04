// OpenBot 固件本地仿真与 GDB 调试测试程序
// 直接包含真实的 firmware/openbot/openbot.ino，不修改原固件一字。
// 编译目标：DIY 车身 + Arduino Nano (__AVR_ATmega328P__)

#include "Arduino.h"

// Arduino IDE 在编译 .ino 前会自动生成函数原型；标准 g++ 需要先提供前向声明
void apply_live_settings();
bool part_on(uint8_t part);
void print_item(const __FlashStringHelper *item, bool &first);
void print_config();
void on_serial_rx();
void process_header(char inChar);
void process_body(char inChar);
void parse_msg();
void update_explore();
void stop_at_obstacle();
void update_vehicle();
void update_left_motors();
void stop_left_motors();
void coast_left_motors();
void update_right_motors();
void stop_right_motors();
void coast_right_motors();
void set_indicator_leds(int left, int right);
float get_voltage();
void send_voltage_reading();
void send_wheel_reading(long duration);
void update_indicator();
void send_sonar_reading();
void send_ping();
void update_distance_estimate();
void sendData(String data);
void start_timer();
void stop_timer();
void update_speed_lf();
void update_speed_rf();
void process_ctrl_msg();
void process_heartbeat_msg();
void process_indicator_msg();
void process_sonar_msg();
void process_voltage_msg();
void process_wheel_msg();
void process_feature_msg();
void process_live_settings_msg();

// 引入真实固件源码，使 gdb 断点可直接落在 firmware/openbot/openbot.ino
#include "openbot.ino"

namespace {

int g_pass_count = 0;
int g_fail_count = 0;

void assert_check(bool cond, const char *desc) {
  if (cond) {
    ++g_pass_count;
    std::cout << "  [PASS] " << desc << '\n';
  } else {
    ++g_fail_count;
    std::cerr << "  [FAIL] " << desc << '\n';
  }
}

bool tx_contains(const std::string &needle) {
  for (const auto &line : Serial.tx_lines) {
    if (line.find(needle) != std::string::npos) {
      return true;
    }
  }
  return false;
}

bool tx_equals(const std::string &exact) {
  for (const auto &line : Serial.tx_lines) {
    if (line == exact) {
      return true;
    }
  }
  return false;
}

// 注入串口命令并反复运行 loop() 直到串口缓冲消费完毕
void feed_command_and_run(const std::string &cmd) {
  Serial.inject_rx(cmd);
  while (Serial.available() > 0) {
    loop();
  }
  // 再多跑一轮确保状态机（例如 update_vehicle / stop_at_obstacle）完成生效
  loop();
}

void print_banner(const char *title) {
  std::cout << "\n========================================\n"
            << title << "\n"
            << "========================================\n";
}

// 场景 1：开机初始化与协议握手（推荐断点：setup, load_live_settings, process_feature_msg）
void scenario_1_boot_and_features() {
  print_banner("场景 1: 开机初始化 (setup) 与协议握手 (f)");
  sim_hw.reset();
  EEPROM.reset();
  Serial.clear_tx();

  setup();

  assert_check(tx_equals("r"), "开机发送就绪信号 'r'");
  assert_check(tx_contains("OpenBot DIY (Nano): voltage, indicators, sonar, speed sensors front"),
               "串口打印默认启用的 DIY 部件列表");

  Serial.clear_tx();
  feed_command_and_run("f\n");
  assert_check(tx_equals("fDIY:v:i:s:wf:"),
               "发送 'f\\n' 返回特征串 'fDIY:v:i:s:wf:'");
}

// 场景 2：电机控制指令与差速 PWM 输出（推荐断点：parse_msg, process_ctrl_msg, update_left_motors）
void scenario_2_motor_pwm_control() {
  print_banner("场景 2: 电机控制指令 (c180,-120 -> c0,0)");
  Serial.clear_tx();

  feed_command_and_run("c180,-120\n");
  assert_check(ctrl_left == 180 && ctrl_right == -120,
               "ctrl_left=180, ctrl_right=-120 解析正确");
  assert_check(sim_hw.pwm_val[PIN_PWM_L1] == 0 && sim_hw.pwm_val[PIN_PWM_L2] == 180,
               "左轮正转: L1=0, L2=180");
  assert_check(sim_hw.pwm_val[PIN_PWM_R1] == 120 && sim_hw.pwm_val[PIN_PWM_R2] == 0,
               "右轮反转: R1=120, R2=0");

  feed_command_and_run("c0,0\n");
  assert_check(sim_hw.pwm_val[PIN_PWM_L1] == 0 && sim_hw.pwm_val[PIN_PWM_L2] == 0 &&
                   sim_hw.pwm_val[PIN_PWM_R1] == 0 && sim_hw.pwm_val[PIN_PWM_R2] == 0,
               "发送 'c0,0\\n' 后四路 PWM 全部归 0 (滑行模式)");
}

// 场景 3：心跳看门狗断连保护（推荐断点：process_heartbeat_msg, loop）
void scenario_3_heartbeat_watchdog() {
  print_banner("场景 3: 心跳看门狗断连停车 (h500)");
  Serial.clear_tx();

  feed_command_and_run("h500\n");
  feed_command_and_run("c150,150\n");

  sim_hw.advance_ms(300);
  loop();
  assert_check(ctrl_left == 150 && ctrl_right == 150,
               "300 ms (< 500 ms) 内未超时，保持运行状态");

  sim_hw.advance_ms(250);  // 累计 550 ms >= 500 ms
  loop();
  assert_check(ctrl_left == 0 && ctrl_right == 0,
               "超过 500 ms 未续心跳，ctrl_left/right 自动清零");
  assert_check(sim_hw.pwm_val[PIN_PWM_L1] == 0 && sim_hw.pwm_val[PIN_PWM_L2] == 0 &&
                   sim_hw.pwm_val[PIN_PWM_R1] == 0 && sim_hw.pwm_val[PIN_PWM_R2] == 0,
               "超时后四路电机 PWM 全部归 0");

  // 放宽心跳间隔，避免影响后续独立场景测试
  feed_command_and_run("h60000\n");
}

// 场景 4：电池分压采集与滑动平均（推荐断点：process_voltage_msg, get_voltage, send_voltage_reading）
void scenario_4_voltage_divider() {
  print_banner("场景 4: 电池电压采集与分压上报 (v1000)");
  Serial.clear_tx();

  sim_hw.analog_in[PIN_VIN] = 760;  // 760 * (5.0 / 1023) * 3 = 11.1437V -> 11.14
  feed_command_and_run("v1000\n");

  assert_check(tx_equals("vmin:2.50") && tx_equals("vlow:9.00") && tx_equals("vmax:12.60"),
               "收到 'v1000\\n' 后立即回报 vmin/vlow/vmax 阈值");

  Serial.clear_tx();
  for (int i = 0; i < 10; ++i) {
    loop();
  }
  sim_hw.advance_ms(1000);
  loop();
  assert_check(tx_equals("v11.14"),
               "填满 10 次滑动平均并推进 1000 ms 后，串口上报 'v11.14'");
}

// 场景 5：前轮光电测速中断与 RPM 计算（推荐断点：update_speed_lf, update_speed_rf, send_wheel_reading）
void scenario_5_wheel_speed_isr() {
  print_banner("场景 5: 轮速中断与 RPM 计算 (w)");
  Serial.clear_tx();

  // 先将 wheel_time 对齐到当前时间，清空此前累积计数
  sim_hw.advance_ms(1000);
  loop();
  Serial.clear_tx();

  // 必须先让左右轮目标速度 > 0，否则 ISR 中 ctrl_left/right == 0 不会增减计数
  feed_command_and_run("c150,150\n");

  for (int i = 0; i < 20; ++i) {
    sim_hw.trigger_pin_edge(PIN_SPEED_LF, RISING);
  }
  for (int i = 0; i < 10; ++i) {
    sim_hw.trigger_pin_edge(PIN_SPEED_RF, RISING);
  }

  sim_hw.advance_ms(1000);
  loop();
  // TICKS_PER_REV = 20, duration = 1000 ms -> 20 ticks = 60.00 RPM, 10 ticks = 30.00 RPM
  assert_check(tx_equals("w60.00,30.00"),
               "左轮 20 脉冲/右轮 10 脉冲 (1s) 精确算出 'w60.00,30.00'");
}

// 场景 6：超声波中断测距与避障拦截（推荐断点：send_ping, start_timer, stop_timer, stop_at_obstacle）
void scenario_6_sonar_and_obstacle_stop() {
  print_banner("场景 6: 超声波测距中断 (s) 与 10 cm 避障保护");
  Serial.clear_tx();

  // 先推进 1000 ms 触发一次 send_ping()
  sim_hw.advance_ms(1000);
  loop();
  Serial.clear_tx();

  // 模拟 HC-SR04 Echo 引脚先升后降，脉冲宽度 466 us (~7.99 cm)
  sim_hw.trigger_pin_edge(PIN_ECHO, RISING);
  sim_hw.advance_us(466);
  sim_hw.trigger_pin_edge(PIN_ECHO, FALLING);

  loop();
  assert_check(tx_equals("s7") || tx_equals("s8"),
               "466 us 回波脉冲在下一轮 loop 上报约 7~8 cm ('s7'/'s8')");
  assert_check(distance_estimate <= STOP_DISTANCE,
               "distance_estimate <= STOP_DISTANCE (10 cm)");

  // 障碍物近在眼前时发前进指令：应被 stop_at_obstacle() 拦截并停车
  feed_command_and_run("c150,150\n");
  assert_check(ctrl_left == 0 && ctrl_right == 0,
               "前方有障碍物时前进指令 'c150,150' 被 stop_at_obstacle() 清零拦截");
  assert_check(sim_hw.pwm_val[PIN_PWM_L1] == 0 && sim_hw.pwm_val[PIN_PWM_L2] == 0 &&
                   sim_hw.pwm_val[PIN_PWM_R1] == 0 && sim_hw.pwm_val[PIN_PWM_R2] == 0,
               "拦截后四路电机 PWM 保持为 0");

  // 障碍物在前方时允许倒车脱困
  feed_command_and_run("c-120,-120\n");
  assert_check(ctrl_left == -120 && ctrl_right == -120,
               "前方有障碍物时仍允许执行倒车指令 'c-120,-120'");
  assert_check(sim_hw.pwm_val[PIN_PWM_L1] == 120 && sim_hw.pwm_val[PIN_PWM_R1] == 120,
               "倒车 PWM 正常输出 (L1=120, R1=120)");
}

// 场景 7：在线参数配置与 EEPROM 持久化（推荐断点：process_live_settings_msg, load_live_settings）
void scenario_7_live_settings_eeprom() {
  print_banner("场景 7: 在线修改部件并持久化到 EEPROM (poff:4)");
  Serial.clear_tx();

  // PART_SONAR = 2 -> bit(2) = 4
  feed_command_and_run("poff:4\n");
  assert_check(tx_contains("pboard:nano:have:") && tx_contains(":off:4:"),
               "返回 pboard:nano:...:off:4:... 在线配置回执");
  assert_check(!part_on(PART_SONAR),
               "运行中 PART_SONAR 已关闭");

  // 模拟重启：重置运行态并从 EEPROM 重新加载配置
  Serial.clear_tx();
  load_live_settings();
  feed_command_and_run("f\n");
  assert_check(tx_equals("fDIY:v:i:wf:"),
               "模拟重启读取 EEPROM 后，'f' 特征串已不含 's:' ('fDIY:v:i:wf:')");
}

}  // namespace

int main() {
  std::cout << "OpenBot 固件仿真测试启动 (OPENBOT=DIY, MCU=NANO)\n";

  scenario_1_boot_and_features();
  scenario_2_motor_pwm_control();
  scenario_3_heartbeat_watchdog();
  scenario_4_voltage_divider();
  scenario_5_wheel_speed_isr();
  scenario_6_sonar_and_obstacle_stop();
  scenario_7_live_settings_eeprom();

  std::cout << "\n========================================\n"
            << "测试总结: PASS=" << g_pass_count << ", FAIL=" << g_fail_count << '\n'
            << "========================================\n";
  return (g_fail_count == 0) ? 0 : 1;
}
