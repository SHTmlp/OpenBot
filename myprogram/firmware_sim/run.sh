#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
SRC="${SCRIPT_DIR}/test_openbot.cpp"
BIN="${SCRIPT_DIR}/test_openbot"
MOCK_DIR="${SCRIPT_DIR}/mock"
FW_DIR="${REPO_ROOT}/firmware/openbot"

echo "[1/2] 编译 OpenBot 固件仿真程序 (含 -g -O0 调试符号)..."
g++ -std=c++17 -g -O0 \
  -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare \
  -D__AVR_ATmega328P__ \
  -I"${MOCK_DIR}" \
  -I"${FW_DIR}" \
  "${SRC}" -o "${BIN}"

if [[ "${1:-}" == "gdb" ]]; then
  echo "[2/2] 启动 GDB 调试器（已预设固件核心断点）..."
  exec gdb -q \
    -ex "b setup" \
    -ex "b parse_msg" \
    -ex "b process_ctrl_msg" \
    -ex "b update_left_motors" \
    -ex "b stop_at_obstacle" \
    -ex "b send_wheel_reading" \
    "${BIN}"
else
  echo "[2/2] 运行全部仿真测试场景..."
  "${BIN}"
fi
