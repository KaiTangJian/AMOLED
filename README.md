# AMOLED

Header-only LibXR module for a CO5300-based QSPI AMOLED panel on ESP-IDF.

This repository is meant to be copied or added as a submodule under
`Modules/AMOLED`, then included directly from application code with
`#include "AMOLED.hpp"`.

## Public API

- `AMOLED`
- `AMOLED::HardwareConfig`
- `AMOLED::PanelPins`

## Default Panel Setup

- Resolution: `410x502`
- X gap: `22`
- SPI host: `SPI2_HOST`
- Pins:
  - `RST=8`
  - `CS=10`
  - `SCLK=12`
  - `D0=11`
  - `D1=13`
  - `D2=14`
  - `D3=9`

## Constructor Arguments

None

## Depends

- `libxr`
- `esp_lcd`
- `esp_lcd_co5300`
- `esp_driver_spi`
- `esp_driver_gpio`

## Add To A Project

```bash
git submodule add <repo-url> Modules/AMOLED
```

Keep the normal module scan in your application `CMakeLists.txt`:

```cmake
idf_component_register(SRCS "main.cpp"
                       INCLUDE_DIRS ".")

set(XROBOT_MODULES_DIR "${CMAKE_CURRENT_LIST_DIR}/../Modules")
set(LIBXR_DRIVER esp)
include("${CMAKE_CURRENT_LIST_DIR}/../libxr/CMake/esp32.cmake")
```

Declare the managed display dependency in your app `idf_component.yml`:

```yaml
dependencies:
  idf:
    version: ">=4.1.0"
  espressif/esp_lcd_co5300: "*"
```

Add `espressif/esp_lvgl_adapter` only if your application uses LVGL on top of
the panel handles exposed by this module.

## Minimal Use

```cpp
#include "AMOLED.hpp"
#include "esp_timebase.hpp"
#include "libxr_system.hpp"

static AMOLED::HardwareConfig amoled_hw{};
static LibXR::ESP32Timebase timebase;
static LibXR::HardwareContainer hw{
    LibXR::Entry<AMOLED::HardwareConfig>{amoled_hw, {"amoled", "AMOLED", "lcd_qspi"}}
};
static LibXR::ApplicationManager app;
static AMOLED amoled(hw, app);

LibXR::PlatformInit();
app.Register(amoled);

if (!amoled.IsReady()) {
    // Handle panel init failure in your app.
}
```

## Notes

- The module is header-only. Do not add an `AMOLED.cpp` implementation file.
- For LVGL or other UI stacks, use `GetPanelHandle()` and `GetPanelIoHandle()`
  after `IsReady()` returns `true`.
