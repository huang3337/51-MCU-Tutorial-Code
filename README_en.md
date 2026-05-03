<div align="right">
  <a href="./README.md">简体中文</a> | <strong>English</strong>
</div>

# 🚀 51 MCU Learning Project Collection

> STC89C52RC | Puzhong Technology A2 Development Board | 江协科技 Tutorial

![Platform](https://img.shields.io/badge/Platform-51%20MCU-blue)
![Chip](https://img.shields.io/badge/Chip-STC89C52RC-green)
![IDE](https://img.shields.io/badge/IDE-Keil%20uVision%20C51-orange)
![License](https://img.shields.io/badge/License-MIT-yellow)

---

## 📖 Introduction

This repository contains all of the lab exercises and integrated projects that I wrote, debugged, and verified on the **Puzhong Technology A2 Development Board (STC89C52RC)** while following the **"51 MCU Beginner Tutorial" by 江协科技**.

From lighting up the first LED to implementing a cooperative RTOS scheduler, this repo documents a complete embedded learning journey.

---

## 🙏 Acknowledgments

```
📺 Video Tutorial: 江协科技 · 51 MCU Beginner Tutorial
   https://space.bilibili.com/383400717
   (formerly 江科大自化协) — Thanks to 江协科技 for the clear explanations and open-source spirit!

🛠️ Hardware Platform: Puzhong Technology A2 Development Board (STC89C52RC)
    Board resource pack and tutorial source code are available for download from 江协科技's Bilibili channel or Puzhong Technology's official website

🔧 Development Tools: Keil uVision C51, STC-ISP Programmer, Proteus Simulation
```

---

## 🗺️ Project Navigation

### 🔵 Basic Peripherals

| Project | Description | Key Concepts |
|---------|------------|--------------|
| `第0次_proteus模拟LED常亮` | Proteus simulation: lighting up an LED | Proteus usage, GPIO output |
| `第1次_LED流水灯/从右往左` | LED chaser (right to left) | GPIO shifting, loops |
| `第1次_LED流水灯/从左往右` | LED chaser (left to right) | GPIO shifting, loops |
| `第2次_独立按键控制LED/按下亮松开灭` | Press to turn on, release to turn off | Key debouncing, level detection |
| `第2次_独立按键控制LED/每按一次改变LED状态` | Toggle LED state on each press | Key debouncing, state toggling |
| `第3次_静态数码管显示` | Static seven-segment display | Segment code table, digit selection decoding |
| `第4次_动态数码管显示` | Dynamic scanning of seven-segment display | Dynamic scanning, persistence of vision |
| `第5次_矩阵按键/数码管调试` | Matrix keypad + seven-segment display | Matrix keypad scanning principle |
| `第5次_矩阵按键/LCD调试` | Matrix keypad + LCD1602 display | LCD1602 driver |

### 🟣 Interrupts & Timers

| Project | Description | Key Concepts |
|---------|------------|--------------|
| `第8次_定时器控制LED闪烁` | Timer0 interrupt drives LED blinking | Timer mode 1, ISR |
| `第9次_按键控制LED_流水灯（定时器触发）` | Switch LED chaser modes via key press (timer-driven) | Timer + key state machine |
| `第10次_数码管_0-99_循环计数（定时器驱动）` | Timer-driven seven-segment stopwatch | Timer prescaling, display refresh |
| `第11次_综合练习：定时器+按键+LED+数码管联动` | Four-peripheral cooperative operation | Multi-peripheral integration, start/stop control |

### 🟠 Communication Protocols

| Project | Description | Key Concepts |
|---------|------------|--------------|
| `第12次_单片机循环发送_指令控制LED_亮灭` | UART serial communication controlling LEDs | UART initialization, interrupt reception, command parsing |

### 🔴 Comprehensive Projects

| Project | Description | Key Concepts | Difficulty |
|---------|------------|--------------|:----------:|
| `第6次_矩阵键盘密码锁` | 4-digit password lock (matrix keypad + seven-segment display) | Password comparison, state machine | ⭐⭐⭐ |
| `第7次_矩阵键盘数码管显示键值` | Matrix keypad displaying 0~F | Key value mapping | ⭐⭐ |
| `第13次_十秒挑战` | Timing challenge game (seven-segment + LED matrix + S/A/F rating + UART output) | Dual-screen time-division multiplexing, precision timing, rating algorithm | ⭐⭐⭐⭐ |
| `第14次_蜂鸣器播放音乐` | Buzzer playing 8 songs (play/pause/skip/speed control) | Timer PWM, music encoding, key control | ⭐⭐⭐⭐⭐ |
| `第15次_i2c存储数据掉电读数据` | UART + I2C EEPROM + LCD1602 power-off data retention | I2C bus, AT24C02 read/write | ⭐⭐⭐⭐ |
| `第16次_简易RTOS` | Cooperative multi-task scheduler | Task stack switching, scheduling algorithm | ⭐⭐⭐⭐⭐ |

---

## 🧩 Driver Library

The `Drivers/` folder in the repository root provides 江协科技 standard modules, ready to be integrated into new projects:

| Module | Function | Dependencies |
|--------|----------|-------------|
| `Delay.c/.h` | Millisecond delay (@11.0592MHz) | `intrins.h` |
| `Timer0.c/.h` | Timer0 initialization (1ms@11.0592MHz) | - |
| `UART.c/.h` | UART initialization + transmission (9600bps) | - |
| `Key.c/.h` | Independent key scanning (with debouncing, returns 1~4) | Delay |
| `Nixie.c/.h` | Seven-segment display dynamic scanning | - |
| `MatrixKey.c/.h` | 4×4 matrix keypad scanning (returns 1~16) | Delay |
| `MatrixLED.c/.h` | 8×8 LED matrix driver (74HC595) | Delay |
| `LCD1602.c/.h` | LCD1602 character LCD driver | - |
| `I2C.c/.h` | I2C bus protocol (software bit-banging) | - |
| `AT24C02.c/.h` | EEPROM read/write (based on I2C wrapper) | I2C |
| `Buzzer.c/.h` | Buzzer music library (8 songs with note frequencies) | Timer0 |

---

## 🛠️ Environment Setup

### Software Requirements
1. **IDE**: Keil uVision C51 (V9.60 or later recommended)
2. **Programmer**: STC-ISP (official download)
3. **Serial Terminal**: SSCOM, PuTTY, or any terminal tool

### Quick Start Guide
```bash
# 1. Clone this repository
git clone https://github.com/your-username/your-repo.git

# 2. Open any .uvproj project file with Keil
# 3. Click "Rebuild All Target Files" to compile
# 4. Use STC-ISP to flash the generated .hex file
# 5. Power on and enjoy! 🎉
```

---

## 📚 Recommended Learning Path

A suggested learning order for beginners (based on this repository's projects):

### 📖 Stage 1: GPIO Basics
→ `第0次` ~ `第2次`
- Understanding GPIO push-pull output, high/low logic levels
- Mechanical switch debouncing principles

### 📖 Stage 2: Seven-Segment Displays
→ `第3次` ~ `第4次`
- Dynamic scanning principle, persistence of vision (POV)
- Decoder/latch coordination

### 📖 Stage 3: Complex Input
→ `第5次` ~ `第7次`
- Matrix keypad row-column scanning principle
- LCD1602 timing and initialization

### 📖 Stage 4: Interrupts & Timers
→ `第8次` ~ `第11次`
- Timer operating modes (focus on TMOD/TH/TL configuration)
- Interrupt priority and nesting

### 📖 Stage 5: Communication Protocols
→ `第12次`
- UART asynchronous serial communication principles
- Baud rate calculation

### 📖 Stage 6: Comprehensive Practice
→ `第13次`, `Buzzer Music Player`, `I2C EEPROM`
- Multi-peripheral coordination, state machine design
- I2C bus timing analysis

### 📖 Stage 7: Operating System Concepts
→ `RTOS Scheduler`
- The essence of task stack switching (forced modification of SP/PC)
- Understanding the underlying implementation of "concurrency"

---

## 📄 License

This project is licensed under the **MIT License**. Fork, Star, PR, and Issues are all welcome.

### ⚠️ Notes
- All code has been tested and verified on the **Puzhong Technology A2 Development Board (STC89C52RC)**
- If using a different development board, adjust the pin mapping according to your schematic
- This repository contains only original personal code. The official tutorial source code and board resource pack are available for download from 江协科技's Bilibili channel or Puzhong Technology's official website
- Personal homework and comprehensive projects are located in their respective folders — feel free to reference them for learning
