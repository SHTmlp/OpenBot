// Stage 1 settings for OpenBot Arduino Nano (bare board test).
// Matches firmware/openbot/openbot.ino settings section; git-ignored via firmware/.gitignore.

// 1. Robot body
#define OPENBOT DIY

// 2. Driving
#define NO_PHONE_MODE 0  // drive without a phone; needs a sonar, else it drives straight ahead!
#define HAS_GAMEPAD 0    // Bluetooth gamepad in no phone mode (ESP32, esp32_bluepad32 board package)
#define GAMEPAD_DRIVE_MODE GAMEPAD_GAME  // GAMEPAD_GAME, GAMEPAD_JOYSTICK, GAMEPAD_DUAL
#define COAST_MODE 1     // with no control, the motors coast (1) or brake (0)
#define DEBUG 0          // debug output on the Serial Monitor (1,0)

// 3. Parts: all optional peripherals disabled for Stage 1 bare-board verification
#define HAS_VOLTAGE_DIVIDER 0
#define HAS_INDICATORS 0
#define HAS_SONAR 0
#define SONAR_MEDIAN 0
#define HAS_BUMPER 0
#define HAS_SPEED_SENSORS_FRONT 0
#define HAS_SPEED_SENSORS_BACK 0
#define HAS_SPEED_SENSORS_MIDDLE 0
#define HAS_LEDS_FRONT 0
#define HAS_LEDS_BACK 0
#define HAS_LEDS_STATUS 0
#define HAS_OLED 0
#define HAS_BLUETOOTH 0
#define BLE_NAME ""  // Bluetooth name in the app: up to 20 letters, digits, spaces, - or _

// 4. Battery: empty / full voltage of the app's battery gauge, or the body's default
#define VOLTAGE_LOW DEFAULT_VOLTAGE_LOW
#define VOLTAGE_MAX DEFAULT_VOLTAGE_MAX
#define VOLTAGE_MIN DEFAULT_VOLTAGE_MIN
#define VOLTAGE_DIVIDER_FACTOR DEFAULT_VOLTAGE_DIVIDER_FACTOR
