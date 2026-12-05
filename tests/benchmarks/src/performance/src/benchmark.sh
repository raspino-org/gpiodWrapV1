#!/bin/bash

script_end() {
    if [ -f "$BENCH_FLAG" ]; then
        rm -f "$BENCH_FLAG"
    fi
    exit 0
}

if [ "$EUID" -ne 0 ]; then
  echo "This script requires root privileges. Restart with sudo..."
  exec sudo "$0" "$@"
fi

CHIP=(/sys/kernel/debug/gpio-mockup/*)
CHIP_DIR="${CHIP[0]}"
CHIP_NUM="${CHIP_DIR##*gpiochip}"
BENCH_FLAG="/dev/shm/wp_gpio_bench"

echo "$CHIP_NUM" > "$BENCH_FLAG"

if [ ! -d "$CHIP_DIR" ] || [ "$CHIP_DIR" = "/sys/kernel/debug/gpio-mockup/*" ]; then
    echo "GPIO-Mockup not found!"
    echo "Please run: sudo modprobe gpio-mockup gpio_mockup_ranges=-1,30"
    exit 1
fi

echo "Found GPIO Mockup at: $CHIP_DIR"

trap script_end SIGINT EXIT TERM

echo "Start Stress-Test raspberry pi gpio"
echo "Press [CTRL+C] to exit."

while true; do
    echo 0 > "$CHIP_DIR/17"
    echo 1 > "$CHIP_DIR/17"
    echo 0 > "$CHIP_DIR/27"
    echo 1 > "$CHIP_DIR/27"
    echo 0 > "$CHIP_DIR/2"
    echo 1 > "$CHIP_DIR/2"
    echo 0 > "$CHIP_DIR/18"
    echo 1 > "$CHIP_DIR/18"
    echo 0 > "$CHIP_DIR/25"
    echo 1 > "$CHIP_DIR/25"

    read -t 0.001 -s -r -p "" || true
done