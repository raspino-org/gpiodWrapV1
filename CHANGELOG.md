## Changelog gpiodWrapV1
### Autor: Kay Donau

All notable changes to `gpiodWrapV1` will be documented in this file.


## 2026-12-14

> **License Change:** Switched to **MIT**
> 
> **Major Release: Full `gpiodWrap` (v2) Feature Parity & Software Debouncing**

`gpiodWrapV1` reaches v1.0.0 with complete API and feature parity with `gpiodWrap` (`libgpiod` v2)—including deterministic software debouncing—with the sole exception of hardware event clock selection, which is unsupported by the `libgpiod` v1.6.x kernel ABI.

### ⚠️ Breaking Changes
- **Split `PinMode` into `OutputMode` and `InputMode`:** Replaced the unified `PinMode` enum with separate, type-safe `OutputMode` and `InputMode` enums and corresponding `configurePin()` overloads to prevent invalid direction/bias combinations at compile time.

### Added
- **State Management & Dynamic Reconfiguration:**
  - `reconfigurePin()`: Stops active workers on a pin, releases any existing request, and re-requests the line with updated `PinConfig`, `InputMode`, or `OutputMode` settings while preserving the previous consumer name when omitted.
  - `resetPin()`: Resets a pin's configuration and active worker state back to defaults.
  - `releasePin()`: Explicitly releases a requested GPIO line back to the kernel.
- **Software PWM & Pulse Generation:**
  - `pulsePin()`: Generates queued high/low timing pulses (`high_duration`, `low_duration`) or updates worker behavior dynamically via `PinFlags`.
  - `pwmPin()`: Generates software-timed PWM signals by duty cycle (`0.0f–100.0f%`) and frequency (`Hz`) with live queue updates and `PinFlags` configuration.
- **Asynchronous Edge Interrupts:**
  - `interruptPin()`: Monitors configured GPIO lines asynchronously for edge events and invokes flexible user callbacks (`void()`, `void(int)`, `void(int, PinEdgeLevel)`, `void(int, uint64_t)`, or `void(int, PinEdgeLevel, uint64_t)`) with configurable `TimeUnit`, event buffer size, and poll timeout.
  - `interruptPin(pin, const PinFlags&)`: Updates runtime worker control flags (`RUN`, `PAUSE`, `STOP`, idle duration, run mode, and spin priority) without restarting or re-registering the callback.
- **Software Debouncing:**
  - Added deterministic software-level debouncing to reliably filter mechanical switch bounce on hardware/kernel setups where native v1 kernel debouncing is unavailable or unsupported.
- **Worker, Timing & Jitter Control API:**
  - Added `PinFlags` builder methods and direct per-pin setters: `setWorker()`, `setRunMode()`, `setUnitMode()`, `setInvertMode()`, `setIdleUnit()`, `setIdleDuration()`, `setSpinMode()`, `setSpinLatency()`, `setSpinPriority()`, and `setJitterOffset()`.
- **Pin Lifecycle:**
  - `setCycleCount()` & `getCycleCount()`: Configures and queries the number of execution cycles for queued `PulseThread`, `PwmThread`, or `InterruptThread` workers.
- **Diagnostics:**
  - `getDebugMsg()`: Prints human-readable `[APP]` and `[GPIOD]` diagnostic messages for negative API error codes to `std::cerr`.
- **Full `gpiodWrap` (v2) Feature Parity:** All remaining utilities, timing helpers, and safety mechanisms from `gpiodWrap` v2 are now natively supported on `libgpiod` v1.6.x (excluding hardware clock selection due to v1 kernel ABI limitations).

### Fixed
- **C++17 Overload Resolution in `interruptPin()`:** Constrained the callback template via `std::enable_if_t` so passing non-`const` `PinFlags` selects the `const PinFlags&` overload instead of triggering the callback `static_assert`, and aligned the `(int, uint64_t)` callback check.
- **Request Flags & Initial Output Level in `lineRequest()`:** Prevented `GPIOD_LINE_REQUEST_DIRECTION_AS_IS` from being ORed into `config.flags` (which collided with the open-drain flag bit), stored the consumer string safely per line, and forwarded `initial_val` to `gpiod_line_request()`.
- **Teardown Safety in `safeStateLine()`:** Restricted `gpiod_line_set_direction_input()` to standard push-pull outputs and avoided duplicate `gpiod_line_release()` calls during cleanup.
- **Interrupt Event Draining in `interruptWorker()`:** Drained stale kernel edge events and synced initial debounce state before signaling `ready`, after timed and untimed `PAUSE` intervals, and on worker exit.

---

## 2026-11-08

> **Hotfix & Stability Patch for Thread Synchronization and Lifecycle Management**

Focus areas: Constructor, destructor, signal handling, and the watchdog thread.

### Fixed
- **Watchdog Thread (Resolved Exit Deadlock):** Fixed a logic bug in the watchdog's `while` loop where the thread was not properly bound to its `running` flag, causing normally exiting programs to hang in the background after `main()` returned.
- **Shutdown Race Condition:** Synchronized the main thread (destructor) and background thread (watchdog) to guarantee system-wide that `closeChip()` cannot be executed concurrently or twice. Duplicate cleanup execution is completely eliminated.

### Optimized
- **Constructor Structure:** The watchdog thread now remains completely inactive when signal handling is disabled. Prepared the architecture for future versions where the watchdog will handle additional monitoring tasks and run by default.
- **Destructor & Signal Lifecycle:**
  - *Scenario A (Normal Exit):* When a program runs to completion, the destructor cleanly stops the watchdog and executes `closeChip()`.
  - *Scenario B (Interruption via Ctrl+C):* On hard interruption, the watchdog intercepts the signal, immediately transitions all lines into a safe state (`Safe-by-Default`), and cleanly forwards the signal (`^C`) back to the OS via POSIX `raise()`.
  - *Note:* When signal handling is disabled, GPIO lines cannot be automatically reset to a safe `INPUT` state upon hard termination.

---

## 2026-11-07

> **Hotfix & Stability Patch for Edge Detection and API Safety**

### Fixed
- **`getPinChange()`:** Fixed an initialization bug where starting the application falsely reported an initial state transition even when the pin remained stable at its default level. The function now silently synchronizes with the pin's current hardware state on its very first call and only fires an event upon an actual subsequent level change.
- **System-Wide API Guarding:** Enforced the `validRequest()` guard clause across all I/O paths (`setPin`, `getPin`, `getPinChange`, `configurePin`). Invalid pin offsets are caught immediately upon entry, preventing segmentation faults and undefined behavior.
- **CMakeLists:** Structured binary output generation into a dedicated output directory.

### Optimized
- **Compact State Tracking (`LineChange`):** Introduced a state-tracking struct using C++ bitfields. Both the current pin state (`current`) and the initialization flag (`received`) occupy **only 2 bits** of memory combined. As a result, the entire `line_change` array for all available GPIO lines requires just a few bytes of RAM, maximizing CPU cache efficiency with zero heap overhead.

---

## 2026-11-06

Initial release (`v0.1.0`) of the `libgpiod` v1 wrapper.
Tailored for maximum performance and stability on legacy Linux systems and single-core hardware such as the Raspberry Pi 1 (ARMv6) running Debian Bookworm (`libgpiod` v1.6.3).

### Features & Optimizations
- **Static Data Structures over Maps:** Each GPIO line uses a dedicated, fixed memory block (`static_line_data`) laid out for optimal CPU cache locality.
- **ARMv6 Lock-Free Signal Handling:** Signal flags utilize `std::atomic<uint32_t>` to guarantee true lock-free operations via `LDREX`/`STREX` instructions on older Pi 1 (ARMv6) CPUs instead of expensive mutex locks.
- **Compact `PinMode` Design:** Combines logical direction and physical hardware resistors (pull-up/pull-down) into a single, self-explanatory enum (e.g., `PULLUP`, `OPEN_DRAIN`).
- **Native Kernel Debouncing:** Utilizes the kernel's native `gpiod_line_set_config()` interface with microsecond (µs) precision.
- **Centralized Build Output:** Configured CMake so all compiled example binaries are placed into a central `/bin` directory.

### Added (API v0.1.0)
- `configurePin()`: Configures a GPIO pin (offset) with a combined `PinMode` and optional debounce period (in ms).
- `setPin()`: Sets the logical output level (`HIGH`/`LOW`) directly on the v1 `gpiod_line` handle with minimal overhead.
- `getPin()`: Reads the current hardware logic level of a pin.
- `getPinChange()`: State monitor that returns a value (`std::optional`) only when an actual level transition has occurred.
- `findChip()`: Automatically scans `/dev` for known Raspberry Pi GPIO chips (`pinctrl-rp1`, `rp1-gpio`, `pcm2712`, etc.) by driver label.
- `closeChip()`: Safely closes the chip, stops the watchdog, and resets all active pins to a high-impedance, safe `INPUT` state via `safeStateLine()`.

### Signal Handling
- Integrated watchdog thread and signal handler (`SIGINT`, `SIGTERM`) for automatic resource cleanup on termination. Can be completely disabled at compile time via the `GPIODWRAPV1_DISABLE_SIGNALS` CMake flag.








Alle signifikanten Änderungen am gpiodWrapV1 werden hier dokumentiert.


## [0.1.2] 2026-11-08

> **Hotfix & Stabilitäts-Patch für Thread-Synchronisation und Lebenszyklus**

Heutige Schwerpunkte: Konstruktor, Destruktor, Signal-Handling und der Watchdog-Thread.

### Fixed
- **Watchdog-Thread (Programmende-Blockade gelöst):** Ein Logikfehler in der `while`-Schleife des Watchdogs wurde behoben. Der Thread war nicht korrekt mit seinem `running`-Flag verknüpft, was dazu führte, dass sich regulär auslaufende Programme am Ende von `main()` im Hintergrund aufgehängt haben. 
- **Race Condition beim Beenden behoben:** Hauptthread (Destruktor) und Hintergrundthread (Watchdog) wurden sauber synchronisiert. Es ist nun systemweit ausgeschlossen, dass beide Instanzen gleichzeitig oder nacheinander `closeChip()` ausführen. Das doppelte Ausführen der Aufräum-Logik ist damit vollständig behoben.

### Optimized
- **Konstruktor-Struktur:** Der Watchdog-Thread ist bei deaktiviertem Signal-Handling nun vollständig inaktiv. Für zukünftige Versionen ist vorbereitet, dass der Watchdog weitere Kontrollaufgaben übernimmt und dann standardmäßig aktiv sein wird.
- **Destruktor & Signal-Lebenszyklus:** 
  - *Szenario A (Reguläres Ende):* Läuft ein Programm bis zum Ende durch, deaktiviert der Destruktor den Watchdog kontrolliert und führt `closeChip()` aus. 
  - *Szenario B (Abbruch via Strg+C):* Wird das Programm hart unterbrochen, fängt der Watchdog das Signal ab, versetzt alle Leitungen augenblicklich in den sicheren Zustand (`Safe-by-Default`) und gibt das Signal via POSIX-`raise()` (^C) sauber an das Betriebssystem zurück.
  - *Wichtiger Hinweis:* Ohne Signal-Handler können die GPIO-Lines bei einem harten Abbruch nicht in den sicheren Input-Zustand zurückgesetzt werden.

---
## [0.1.1] 2026-11-07

> **Hotfix & Stabilitäts-Patch für die Flankenerkennung und API-Sicherheit**

### Fixed
- **`getPinChange()`:** Initialisierungs-Bug behoben: Beim Starten der Anwendung wird nicht mehr fälschlicherweise ein initialer Pegelwechsel signalisiert, wenn der Pin stabil auf seinem Standard-Level liegt. Die Funktion synchronisiert sich nun beim allerersten Aufruf unsichtbar mit dem aktuellen Hardware-Zustand des Pins. Erst bei einer tatsächlichen Pegeländerung nach dem Start wird ein Event gefeuert.
- **Systemweite API-Absicherung:** Die validRequest()-Guard-Clause wurde nun konsequent in allen I/O-Pfaden (setPin, getPin, getPinChange, configurePin) aktiv geschaltet. Ungültige Pin-Offsets werden sofort am Funktionseingang abgefangen, wodurch Speicherzugriffsfehler (Segfaults) und undefiniertes Verhalten systemweit ausgeschlossen sind.
- **CMakeLists:** Strukturierte generierung der Binärdateien im Ausgabeordner.

### Optimized
- **Kompaktes Zustands-Tracking (`LineChange`):** 
  Einführung einer Struktur zur Verfolgung von Pegeländerungen mittels C++ Bitfields. Der aktuelle Zustand (`current`) und das Initialisierungs-Flag (`received`) belegen zusammen **nur 2 Bits** im Speicher. 
  Das gesamte `line_change`-Array für alle verfügbaren GPIO-Lines belegt dadurch nur minimale Bytes im RAM, was maximale CPU-Cache-Effizienz garantiert und jeglichen Heap-Overhead ausschließt.

---
## [0.1.0] 2026-11-06

Initiales Release (v0.1.0) der libgpiod V1-Erweiterung.
Maßgeschneidert auf maximale Performance und Stabilität für ältere Linux-Systeme 
und Single-Core-Hardware wie den Raspberry Pi 1 (ARMv6) unter Bookworm (libgpiod v1.6.3).

### Features und Optimierungen
- **Feste Datenstrukturen statt Maps:** Jede GPIO-Line hat ihren eigenen, festen Speicherbereich (`static_line_data`). Das Layout wurde so optimiert, dass die Settings ideal in den CPU-Cache geladen werden können.
- **ARMv6 Lock-Free Signal-Handling:** Die Signal-Flags verwenden `std::atomic<uint32_t>`, um auf dem alten Pi 1 (ARMv6) garantiert über `LDREX`/`STREX` echte Lock-Free-Operationen zu nutzen, anstatt teure Mutex-Sperren zu erzwingen.
- **Kompaktes PinMode-Design:** Vereint logische Richtung und physikalische Hardware-Widerstände (Pull-Up/Pull-Down) in einer einzigen, selbsterklärenden Enum-Kombination (z. B. `PULLUP`, `OPEN_DRAIN`).
- **Natives Kernel-Debouncing:** Die Entprellung nutzt die native `gpiod_line_set_config()`-Funktion des Kernels in Mikrosekunden-Präzision (µs).
- **Zentraler Build-Ausgabeordner:** Das CMake-System wurde so optimiert, dass alle kompilierten Binärdateien der Beispiele automatisch in einem zentralen `/bin`-Ordner landen.

### Added (API v0.1.0)
- `configurePin()`: Richtet einen GPIO-Pin (Offset) mit kombiniertem `PinMode` und optionaler Entprellzeit (Debounce in ms) ein.
- `setPin()`: Setzt den logischen Pegel eines Ausgangs-Pins (`HIGH`/`LOW`) hocheffizient direkt auf dem V1 `gpiod_line`-Handle.
- `getPin()`: Liest den aktuellen Hardware-Zustand eines Pins aus.
- `getPinChange()`: Zustandsüberwachung, die nur dann anschlägt und einen Wert zurückgibt (`std::optional`), wenn ein tatsächlicher Pegelwechsel stattgefunden hat.
- `findChip()`: Automatischer Suchlauf im `/dev`-Verzeichnis nach bekannten Pi-GPIO-Chips (`pinctrl-rp1`, `rp1-gpio`, `pcm2712` etc.) anhand ihrer Driver-Label.
- `closeChip()`: Schließt den Chip sicher, beendet den Watchdog und versetzt alle aktiven Pins über `safeStateLine()` automatisch in einen hochohmigen, sicheren `INPUT`-Zustand zurück.

### Signal Handling
- Integrierter Watchdog-Thread und Signal-Handler (`SIGINT`, `SIGTERM`) zur automatischen Ressourcenfreigabe bei Programmabbruch. Kann über das CMake-Flag `GPIODWRAPV1_DISABLE_SIGNALS` vor dem Kompilieren komplett deaktiviert werden.
