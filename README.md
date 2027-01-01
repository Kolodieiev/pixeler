# Pixeler

Modular C++20 graphics, UI, and firmware framework for **ESP32**, **ESP32-S3**, **ESP32-S31**, and **ESP32-P4** microcontrollers (Arduino / pioarduino on FreeRTOS).

[![License](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](LICENSE)
[![Version](https://img.shields.io/badge/version-1.1.2-informational.svg)](library.json)
[![Targets](https://img.shields.io/badge/targets-ESP32%20%7C%20S3%20%7C%20S31%20%7C%20P4-4c566a.svg)](examples/)

[English](#english) | [Українська](#українська) | [Documentation](docs/) | [Examples](examples/) | [PC Simulator (pixeler4pc)](https://github.com/Kolodieiev/pixeler4pc)

---

### Showcase

| Animated Menu UI | System Settings | Text Input & Virtual Keyboard |
| :---: | :---: | :---: |
| ![Pixeler ESP32 Animated Menu GUI](examples/ESP32S3/Perfect-Devboard/image/screenshot/menu.gif) | ![Pixeler ESP32 Settings UI Screen](examples/ESP32S3/Perfect-Devboard/image/screenshot/settings.png) | ![Pixeler ESP32 Textbox and Keyboard Widget](examples/ESP32S3/Perfect-Devboard/image/screenshot/textbox.png) |
| **Lua Scripting Context** | **2D RPG Game Engine Demo** | **Chess Game on ESP32-S3** |
| ![Pixeler ESP32 Lua Scripting Context](examples/ESP32S3/Perfect-Devboard/image/screenshot/context_lua.png) | ![Pixeler ESP32 2D RPG Game Demo](examples/ESP32S3/Perfect-Devboard/image/screenshot/rpg.png) | ![Pixeler ESP32 Chess Game UI](examples/ESP32S3/Perfect-Devboard/image/screenshot/chess1.png) |

---

## English

Pixeler provides an application architecture and hardware abstraction layer for building embedded firmware, graphical user interfaces, and games on Espressif MCUs. It handles display output (built on a heavily reworked and optimized `Arduino_GFX` fork), screen lifecycle management, input devices, filesystems, audio, and resource management so application code stays focused on logic.

### Core Capabilities

* **Context-based lifecycle (`IContext`):** Screens, apps, and games run as isolated contexts (inspired by Android's `Activity` model). Resources are allocated only for the active context and released on transition.
* **UI widget toolkit:** Pre-built widgets for menus, scrollable lists, settings screens, dialogs, progress indicators, textboxes, and on-screen keyboards.
* **2D and 3D game engines (`src/lib/game/`):**
  * **2D:** Scene and object management, sprite templates, tilemaps, triggers, collisions, and HUD overlay.
  * **3D:** Software tiled Z-buffer rasterizer (`32x32` SRAM tiles), textured/flat/Gouraud shading, heightmap terrain, animated translucent water, vertex keyframe animation, spatial 3D audio, and a Blender/Blockbench `.glb` asset pipeline.
* **Lua scripting (`src/lib/lua/`):** Execute user scripts and dynamic UI contexts from storage without reflashing the device.
* **Peripheral and middleware modules (`src/driver/`, `src/lib/`):** Unified abstractions for displays, touchscreens, buttons, keyboards, I2C GPIO expanders, SD/LittleFS storage, I2S audio/WAV/synth, camera, GPS, LoRa, RTC, USB MSC, and local file servers.
* **Desktop UI prototyping ([pixeler4pc](https://github.com/Kolodieiev/pixeler4pc)):** Develop and test graphical layouts on a PC before flashing to hardware.

### Supported Targets and Reference Examples

| MCU Family | Example Projects | Directory |
| :--- | :--- | :--- |
| **ESP32** | TTGO, 3248S035, ESP32-CAM | [`examples/ESP32`](examples/ESP32) |
| **ESP32-S3** | Perfect-Devboard, Lilka v2, JC3248W535C | [`examples/ESP32S3`](examples/ESP32S3) |
| **ESP32-S31** | WeActESP32S31A | [`examples/ESP32S31`](examples/ESP32S31) |
| **ESP32-P4** | EV-Board, WT9932P4 | [`examples/ESP32P4`](examples/ESP32P4) |

### Repository Layout

```text
src/
├── bus/        # SPI, I2C, and peripheral bus wrappers
├── context/    # IContext lifecycle and screen switching
├── driver/     # Display, graphics (reworked Arduino_GFX fork), input, and touch drivers
├── lib/        # Optional modules: 2D/3D game engines, Lua, audio, J2ME, sensors, servers
├── manager/    # Filesystem, resource (BMP/PNG/JPG/WAV), settings, and Wi-Fi managers
├── util/       # Image, math, and helper utilities
└── widget/     # UI widgets (menus, lists, keyboards, textboxes, layouts)
docs/           # Sphinx documentation sources
examples/       # Board-specific firmware projects for ESP32 / S3 / S31 / P4
```

### Getting Started

#### Requirements
* **PlatformIO** with **pioarduino** (`platform-espressif32`)
* **Arduino framework** with **C++20** (`-std=gnu++20`)

#### Adding to a Project

Reference Pixeler in your `platformio.ini`:

```ini
[env:esp32s3]
platform = https://github.com/pioarduino/platform-espressif32/releases/download/61.04.00/platform-espressif32.zip
framework = arduino
build_flags =
    -std=gnu++20
lib_deps =
    https://github.com/Kolodieiev/pixeler.git
```

For a complete hardware setup (pinouts, display configuration, partition tables, and working contexts), start from the projects in [`examples/`](examples/). The most complete and up-to-date reference firmwares are [Perfect-Devboard](examples/ESP32S3/Perfect-Devboard) and [Lilka v2](examples/ESP32S3/Lilka_v2).

### Documentation and Conventions

* Full documentation (setup, drivers, widgets, Lua API, 2D and 3D game engines) is located in [`docs/`](docs/).
* Project coding style, memory constraints, and architectural rules are documented in [`AGENTS.md`](AGENTS.md).

---

## Українська

Pixeler — це модульний C++20 фреймворк для розробки прошивок, графічних інтерфейсів (GUI) та ігор під мікроконтролери **ESP32**, **ESP32-S3**, **ESP32-S31** та **ESP32-P4** на базі Arduino / pioarduino та FreeRTOS. Фреймворк бере на себе вивід графіки (на базі суттєво переробленого й оптимізованого форку `Arduino_GFX`), життєвий цикл екранів, роботу з вводом, файловою системою, ресурсами та звуком, залишаючи розробнику логіку застосунків.

### Основні можливості

* **Контекстна архітектура (`IContext`):** Кожен екран, застосунок чи гра реалізується як ізольований контекст (аналогічно до `Activity` в Android). Пам'ять виділяється лише під активний контекст і звільняється при перемиканні.
* **Набір UI-віджетів:** Готові компоненти для меню, списків, налаштувань, діалогів, текстових полів та екранної клавіатури.
* **2D та 3D ігрові рушії (`src/lib/game/`):**
  * **2D:** сцени, об'єкти, шаблони спрайтів, тайлові карти, тригери, колізії та HUD.
  * **3D:** програмний тайловий растеризатор із Z-буфером (`32x32` у SRAM), текстурування, плоске та Гуро-затінення, ландшафти по карті висот, анімована напівпрозора вода, вершинна анімація, просторовий 3D-звук і пайплайн експорту з Blender / Blockbench (`.glb`).
* **Підтримка Lua (`src/lib/lua/`):** Запуск користувацьких скриптів і динамічних контекстів із носія без перепрошивки мікроконтролера.
* **Драйвери та додаткові модулі (`src/driver/`, `src/lib/`):** Дисплеї, тачскріни, кнопки, клавіатури, I2C-експандери, SD-карти, аудіо/WAV/синтезатор, камера, GPS, LoRa, RTC, USB MSC, файлові сервери тощо.
* **Прототипування на ПК ([pixeler4pc](https://github.com/Kolodieiev/pixeler4pc)):** Порт GUI-частини для швидкої верстки й налагодження інтерфейсів без прошивки плати.

### Підтримувані чіпи та приклади

| Сімейство MCU | Готові приклади | Каталог |
| :--- | :--- | :--- |
| **ESP32** | TTGO, 3248S035, ESP32-CAM | [`examples/ESP32`](examples/ESP32) |
| **ESP32-S3** | Perfect-Devboard, Lilka v2, JC3248W535C | [`examples/ESP32S3`](examples/ESP32S3) |
| **ESP32-S31** | WeActESP32S31A | [`examples/ESP32S31`](examples/ESP32S31) |
| **ESP32-P4** | EV-Board, WT9932P4 | [`examples/ESP32P4`](examples/ESP32P4) |

### З чого почати

1. Ознайомтеся з готовими проєктами у [`examples/`](examples/) — вони містять робочі конфігурації пінів, дисплеїв, таблиць розділів та прикладних контекстів. Найповніші та найактуальніші приклади містять прошивки [Perfect-Devboard](examples/ESP32S3/Perfect-Devboard) та [Lilka v2](examples/ESP32S3/Lilka_v2).
2. Перегляньте документацію в [`docs/`](docs/) — налаштування драйверів, створення контекстів, робота з віджетами, Lua, 2D та 3D ігровими рушіями.
3. Правила стилю коду, роботи з пам'яттю та архітектурні угоди описані у [`AGENTS.md`](AGENTS.md).

---

## License

Licensed under the [Apache License 2.0](LICENSE).
