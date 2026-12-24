<div style="display: flex; gap: 16px;" align="center">
<img src="https://www.raspino.org/views/view_status.php?rp=gpiodWrapV1&type=release" alt="Release">
<img src="https://www.raspino.org/views/view_status.php?rp=gpiodWrapV1&type=stars" alt="Stars">
<img src="https://www.raspino.org/views/view_status.php?rp=gpiodWrapV1" alt="Views">
</div>  

<div align="center">
  <img src="/resources/images/gwv1.png" alt="gpiodWrapV1 Logo" width="260">
  <br><br>
  Modern C++ on the Raspberry Pi, as easy as Arduino. 
  <br>Engineered for real-time determinism designed to make GPIO access on Linux and Raspberry Pi simple, readable, and intuitive.  
</div>
<br>
<br>

#### Also available for libgpiod V2 (v2.x) <a href="https://github.com/raspino-org/gpiodWrap">gpiodWrap</a>

---

  
`gpiodWrapV1` is a header-only C++17 wrapper and part of the **[Raspino Initiative](https://www.raspino.org)** (external link). It is a highly efficient, lightweight, and thread-safe C++17 wrapper library for **libgpiod V1** (version 1.6.0 or later recommended). It replaces the complexity of direct kernel "character device" APIs with clear, Arduino-inspired functions. Furthermore, it provides support for multi-threaded pulse generation, software PWM, hardware-based edge interrupts, and jitter compensation calibrated using an oscilloscope.

📖 **[Read the Full HTML Documentation](https://www.raspino.org/projects/gpiodwrap/index.php)**  (External link) *(or open `docs/...`)*  

📊 **[Explore benchmarks & measurement results](https://www.raspino.org/projects/gpiodwrap/benchmarks.php)**  (External link)  

---

  
## 🚀 Features

✔️  **Header-Only Interface:** Minimalistic architecture for effortless integration into your CMake projects.  
✔️  **Arduino-Style Simplicity:** Familiar, readable calls with sensible defaults.  
✔️  **Real-Time Fine-Tuning (`PinFlags`):** Control spin wait strategies (`OFF`, `YIELD`, `NOP`, `BUSY`).  
✔️  **IDLE-JitterOffset:** Board specific jitter offsets measured with a Rigol oscilloscope.  
✔️  **Combined Pin Modes:** Physical pull resistors are configured in a single, intuitive step.  
✔️  **Non-Blocking Background Workers:** Dedicated per pin worker threads handle without blocking `main()`.  
✔️  **Safe-Signal & Watchdog-Handling:** Builtin lock-free POSIX signal handling safe state pins on exit.  
✔️  **SoftWare-Debounce:**  Input pin debouncing – easy to configure  
✔️  **GPIO Wrapper:** Works with libgpiod >=1.6.0 

---

  
## 🚀 Quick Start: Button & LED  

All public functions expect the **BCM GPIO pin number** (e.g., `17` for GPIO17). – No more confusion!

```cpp

#include <chrono>
#include <thread>

#include "gpiodWrapV1.hpp"

gpiodWrapV1 gpio; // Chip auto detection active

constexpr int button = 27;
constexpr int led    = 17;

int main() {
    // Recommended: import convenience aliases inside local function scope
    using namespace gpiodwrapv1;

    gpio.configurePin(button, PULLUP);
    gpio.configurePin(led, OUTPUT);

    while (true) {
        if (gpio.getPin(button) == LOW) {
            gpio.setPin(led, HIGH);
        } else {
            gpio.setPin(led, LOW);
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}
```

---

  
## ✨ System Requirements
- Linux kernel with an active GPIO character device subsystem.
- `libgpiod-dev` >= 1.6.0 (fully tested with v1.6.3 on Raspberry Pi OS Bookworm).
- C++17 compatible compiler (e.g., `g++`).
- CMake >= 3.16.

---

  
## 🔧 Installation

```bash
sudo apt update && sudo apt install libgpiod-dev build-essential cmake


# CMake Build (output directory bin)
cd gpiodWrapV1
mkdir build && cd build
cmake ..
make -j4


# Or Compile in a shared folder
g++ -std=c++17 -O2 main.cpp -o app -lgpiod -pthread

# Run
./app
```

---  


## 👮🏼‍♂️ No Root Required

```bash
//Check the gpio group
  groups 

//if it doesn't show up, keep going (don't forget the 'a').
  sudo usermod -aG gpio username

//Log in again
  exit

```

---

  
## 📚 Documentation Overview

The complete API reference, parameter tables, and code examples are available in the [`docs/`](/docs) directory:

1. **[Overview & Architecture](docs/api.md)** - Namespace design, BCM numbering, and module overview.
2. **[Quick Start & Basic I/O](docs/api.md#1-chip-initialization--lifecycle)** - `openChip`, `closeChip`, Watchdog/Signal handling, `PinConfig`, `setPin`, `getPin`, `getPinChange`.
3. **[Pulse & Software PWM](docs/api.md#4-asynchronous-pulse--software-pwm)** - `pulsePin`, `pwmPin`, command queues (`LOOP` vs. `SEQUENCE`), and `setCycleCount`.
4. **[Asynchronous Interrupts](docs/api.md#5-asynchronous-edge-interrupts)** - `interruptPin`, lambda callbacks, software debouncing, and clock sources.
5. **[PinFlags & Real-Time Tuning](docs/pinflags.md)** - All 3 configuration styles, spin modes, thread priorities, and Raspberry Pi jitter offset table.
6. **[CycleCount](docs/api.md#6-cycle-counters--live-runtime-control-pinflags)** - `setCycleCount` `getCycleCount` Sets the number of execution cycles (`0` = infinite) for all worker types per line.
7. **[JitterOffset](docs/pinflags.md#7-idle-duration--jitter-offset-setidleduration-setjitteroffset)** - Compensates kernel wakeup latency in microsecond mode (`0` to `140 µs` in `20 µs` steps).
8. **[Return & Error Codes](docs/api.md#8-return--error-codes).** - Readable terminal output of API error codes.


---

  
## 🚨 Hardware Safety & Signal Handling (Safe-by-Default)

Uncontrolled program termination (e.g., via `Ctrl + C` / `SIGINT or SIGTERM`) can be hazardous in hardware control applications if outputs connected to motors, relays, or heating elements remain active in an undefined state.

`gpiodWrapV1` addresses this by adhering to the **Safe-by-Default** principle:

* **Automatic Fail-Safe:**

    Upon receiving `SIGINT or SIGTERM`, all active output pins are automatically reverted to a safe, high-impedance input state (`INPUT`) before the GPIO chip is released.

* **Decoupled Watchdog Thread:**

    The POSIX signal handler exclusively modifies atomic flags (100% `async-signal-safe`). Hardware cleanup is executed asynchronously in a separate watchdog thread—completely free from C library locks or deadlock risks.

---

  
## 🛠️ Disabling Signal Handling
If your application logic manages OS signals independently, the built-in signal interception mechanism and its watchdog thread can be disabled entirely with zero runtime overhead via CMake:

```bash
cmake -DNO_SIGNAL_HANDLING=ON ..
```
In C++ Source Code:
```
#define NO_SIGNAL_HANDLING
#include "gpiodWrapV1.hpp"
```

---

## 🤝 Contributions

Pull requests and improvements are welcome.  
Feel free to fork, enhance, or suggest features.  


⭐ If this wrapper helps your project consider starring it on GitHub!  

---
  
## 📄 License: MIT

You are free to use, modify, and distribute this project.  

---

### ⚖️ Legal & Disclaimer

Copyright (C) 2025-2026 Raspino is a trademark of Raspino Projekt <dev@raspino.org>  


*Raspino is an independent open-source project and is not affiliated with, sponsored, or endorsed by the Raspberry Pi Foundation or Arduino AG. All trademarks belong to their respective owners. Software is provided "as is" without warranty of any kind. More information at [www.raspino.org](https://www.raspino.org).*
