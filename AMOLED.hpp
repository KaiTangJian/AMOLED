#pragma once

// clang-format off
/* === MODULE MANIFEST V2 ===
module_description: QSPI AMOLED display module for CO5300-based panels
constructor_args: []
template_args: []
required_hardware: amoled/AMOLED/lcd_qspi
depends: []
=== END MANIFEST === */
// clang-format on

#include <algorithm>
#include <cstdint>
#include <cstdio>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_lcd_co5300.h"
#include "app_framework.hpp"
#include "esp_log.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"

class AMOLED : public LibXR::Application {
public:
  struct PanelPins
  {
    const char *name = "user-mapping";
    int reset = 8;
    int cs = 10;
    int sclk = 12;
    int data0 = 11;
    int data1 = 13;
    int data2 = 14;
    int data3 = 9;
  };

  struct HardwareConfig
  {
    spi_host_device_t host = SPI2_HOST;
    PanelPins pins = {};
    int width = 410;
    int height = 502;
    int x_gap = 22;
    int y_gap = 0;
    int chunk_lines = 12;
    int brightness_percent = 100;
    uint32_t pclk_hz = 40U * 1000U * 1000U;
    uint32_t qspi_read_opcode = 0x03;
    uint8_t bits_per_pixel = 16;
    lcd_rgb_element_order_t rgb_order = LCD_RGB_ELEMENT_ORDER_BGR;
    const co5300_lcd_init_cmd_t *init_cmds = kDefaultInitCmds;
    size_t init_cmd_count = sizeof(kDefaultInitCmds) / sizeof(kDefaultInitCmds[0]);
  };

  AMOLED(LibXR::HardwareContainer &hw, LibXR::ApplicationManager &app)
      : config_(*hw.FindOrExit<HardwareConfig>({"amoled", "AMOLED", "lcd_qspi"}))
  {
    (void)hw;
    (void)app;

    InitPanel();
  }

  void OnMonitor() override {}

  esp_lcd_panel_handle_t GetPanelHandle() const { return panel_handle_; }
  esp_lcd_panel_io_handle_t GetPanelIoHandle() const { return io_handle_; }
  int GetWidth() const { return config_.width; }
  int GetHeight() const { return config_.height; }
  bool IsReady() const
  {
    return panel_handle_ != nullptr && io_handle_ != nullptr;
  }

private:
  static constexpr const char *kTag = "AMOLED";

  static constexpr uint8_t kCmd00[] = {0x00};
  static constexpr uint8_t kCmdC4[] = {0x80};
  static constexpr uint8_t kCmd3A[] = {0x55};
  static constexpr uint8_t kCmd53[] = {0x20};
  static constexpr uint8_t kCmd51[] = {0xFF};
  static constexpr uint8_t kCmd58[] = {0x07};
  static constexpr uint8_t kCmd63[] = {0xFF};
  static constexpr uint8_t kCmd2A[] = {0x00, 0x16, 0x01, 0xAF};
  static constexpr uint8_t kCmd2B[] = {0x00, 0x00, 0x01, 0xF5};

  static constexpr co5300_lcd_init_cmd_t kDefaultInitCmds[] = {
      {0xFE, kCmd00, sizeof(kCmd00), 0},
      {0x11, nullptr, 0, 120},
      {0xFE, kCmd00, sizeof(kCmd00), 0},
      {0xC4, kCmdC4, sizeof(kCmdC4), 0},
      {0x3A, kCmd3A, sizeof(kCmd3A), 0},
      {0x53, kCmd53, sizeof(kCmd53), 0},
      {0x63, kCmd63, sizeof(kCmd63), 0},
      {0x2A, kCmd2A, sizeof(kCmd2A), 0},
      {0x2B, kCmd2B, sizeof(kCmd2B), 0},
      {0x29, nullptr, 0, 60},
      {0x51, kCmd51, sizeof(kCmd51), 0},
      {0x58, kCmd58, sizeof(kCmd58), 10},
  };

  uint32_t ComposeQspiReadCommand(uint8_t reg) const
  {
    return (config_.qspi_read_opcode << 24) | (static_cast<uint32_t>(reg) << 8);
  }

  bool LogPanelProbe(esp_lcd_panel_io_handle_t io_handle, const char *label,
                     uint8_t reg, size_t size) const
  {
    uint8_t buffer[4] = {};
    if (size == 0 || size > sizeof(buffer))
    {
      ESP_LOGW(kTag, "skip invalid probe %s for reg=0x%02X size=%u", label, reg,
               static_cast<unsigned>(size));
      return false;
    }

    const esp_err_t ret = esp_lcd_panel_io_rx_param(
        io_handle, ComposeQspiReadCommand(reg), buffer, size);
    if (ret != ESP_OK)
    {
      ESP_LOGW(kTag, "panel probe %s reg=0x%02X failed: %s", label, reg,
               esp_err_to_name(ret));
      return false;
    }

    char bytes[3 * sizeof(buffer) + 1] = {};
    size_t offset = 0;
    bool all_zero = true;
    bool all_ff = true;
    for (size_t i = 0; i < size; ++i)
    {
      offset += std::snprintf(bytes + offset, sizeof(bytes) - offset, "%02X%s",
                              buffer[i], (i + 1 == size) ? "" : " ");
      all_zero = all_zero && (buffer[i] == 0x00);
      all_ff = all_ff && (buffer[i] == 0xFF);
    }

    ESP_LOGI(kTag, "panel probe %s reg=0x%02X -> %s", label, reg, bytes);
    if (all_zero || all_ff)
    {
      ESP_LOGW(kTag,
               "probe %s returned only %s; this usually means the panel is "
               "not actually responding on the QSPI bus",
               label, all_zero ? "0x00" : "0xFF");
    }
    return !all_zero && !all_ff;
  }

  bool RunPanelProbes(esp_lcd_panel_io_handle_t io_handle) const
  {
    bool responsive = false;
    responsive |= LogPanelProbe(io_handle, "read-id", 0x04, 3);
    responsive |= LogPanelProbe(io_handle, "display-status", 0x09, 4);
    responsive |= LogPanelProbe(io_handle, "power-mode", 0x0A, 1);
    responsive |= LogPanelProbe(io_handle, "madctl", 0x0B, 1);
    responsive |= LogPanelProbe(io_handle, "pixel-format", 0x0C, 1);
    responsive |= LogPanelProbe(io_handle, "self-diagnostic", 0x0F, 1);
    responsive |= LogPanelProbe(io_handle, "brightness", 0x52, 1);
    return responsive;
  }

  static uint16_t ColorForLine(int y)
  {
    (void)y;
    return 0xF800;
  }

  void InitPanel();
  void DrawTestPattern();

  const HardwareConfig &config_;
  esp_lcd_panel_io_handle_t io_handle_ = nullptr;
  esp_lcd_panel_handle_t panel_handle_ = nullptr;
};

inline void AMOLED::InitPanel()
{
  auto cleanup_panel = [this]() {
    if (panel_handle_ != nullptr)
    {
      esp_lcd_panel_del(panel_handle_);
      panel_handle_ = nullptr;
    }
    if (io_handle_ != nullptr)
    {
      esp_lcd_panel_io_del(io_handle_);
      io_handle_ = nullptr;
    }

    const esp_err_t ret = spi_bus_free(config_.host);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE)
    {
      ESP_LOGW(kTag, "spi_bus_free failed during cleanup: %s",
               esp_err_to_name(ret));
    }
  };

  cleanup_panel();
  spi_bus_config_t bus_config = {};
  bus_config.sclk_io_num = config_.pins.sclk;
  bus_config.data0_io_num = config_.pins.data0;
  bus_config.data1_io_num = config_.pins.data1;
  bus_config.data2_io_num = config_.pins.data2;
  bus_config.data3_io_num = config_.pins.data3;
  bus_config.max_transfer_sz =
      config_.width * config_.height * sizeof(uint16_t) + 8;

  esp_err_t ret = spi_bus_initialize(config_.host, &bus_config, SPI_DMA_CH_AUTO);
  if (ret != ESP_OK)
  {
    ESP_LOGE(kTag, "spi_bus_initialize failed: %s", esp_err_to_name(ret));
    cleanup_panel();
    return;
  }

  ESP_LOGI(kTag,
           "initializing %s: %dx%d, gap=(%d,%d), pins rst=%d cs=%d sclk=%d "
           "d0=%d d1=%d d2=%d d3=%d",
           config_.pins.name, config_.width, config_.height, config_.x_gap,
           config_.y_gap, config_.pins.reset, config_.pins.cs,
           config_.pins.sclk, config_.pins.data0, config_.pins.data1,
           config_.pins.data2, config_.pins.data3);

  esp_lcd_panel_io_spi_config_t io_config = {};
  io_config.cs_gpio_num = static_cast<gpio_num_t>(config_.pins.cs);
  io_config.dc_gpio_num = static_cast<gpio_num_t>(-1);
  io_config.spi_mode = 0;
  io_config.pclk_hz = config_.pclk_hz;
  io_config.trans_queue_depth = 1;
  io_config.lcd_cmd_bits = 32;
  io_config.lcd_param_bits = 8;
  io_config.flags.quad_mode = 1;

  ret = esp_lcd_new_panel_io_spi(
      static_cast<esp_lcd_spi_bus_handle_t>(config_.host), &io_config,
      &io_handle_);
  if (ret != ESP_OK)
  {
    ESP_LOGE(kTag, "esp_lcd_new_panel_io_spi failed: %s", esp_err_to_name(ret));
    cleanup_panel();
    return;
  }

  co5300_vendor_config_t vendor_config = {};
  vendor_config.init_cmds = config_.init_cmds;
  vendor_config.init_cmds_size = config_.init_cmd_count;
  vendor_config.flags.use_qspi_interface = 1;

  esp_lcd_panel_dev_config_t panel_config = {};
  panel_config.reset_gpio_num = static_cast<gpio_num_t>(config_.pins.reset);
  panel_config.rgb_ele_order = config_.rgb_order;
  panel_config.bits_per_pixel = config_.bits_per_pixel;
  panel_config.vendor_config = &vendor_config;

  ret = esp_lcd_new_panel_co5300(io_handle_, &panel_config, &panel_handle_);
  if (ret != ESP_OK)
  {
    ESP_LOGE(kTag, "esp_lcd_new_panel_co5300 failed: %s", esp_err_to_name(ret));
    cleanup_panel();
    return;
  }

  ret = esp_lcd_panel_reset(panel_handle_);
  if (ret != ESP_OK)
  {
    ESP_LOGE(kTag, "esp_lcd_panel_reset failed: %s", esp_err_to_name(ret));
    cleanup_panel();
    return;
  }

  ret = esp_lcd_panel_init(panel_handle_);
  if (ret != ESP_OK)
  {
    ESP_LOGE(kTag, "esp_lcd_panel_init failed: %s", esp_err_to_name(ret));
    cleanup_panel();
    return;
  }

  ret = esp_lcd_panel_set_gap(panel_handle_, config_.x_gap, config_.y_gap);
  if (ret != ESP_OK)
  {
    ESP_LOGE(kTag, "esp_lcd_panel_set_gap failed: %s", esp_err_to_name(ret));
    cleanup_panel();
    return;
  }

  ret = esp_lcd_panel_disp_on_off(panel_handle_, true);
  if (ret != ESP_OK)
  {
    ESP_LOGE(kTag, "esp_lcd_panel_disp_on_off failed: %s",
             esp_err_to_name(ret));
    cleanup_panel();
    return;
  }

  ret = esp_lcd_panel_co5300_set_brightness(panel_handle_,
                                            config_.brightness_percent);
  if (ret != ESP_OK)
  {
    ESP_LOGE(kTag, "esp_lcd_panel_co5300_set_brightness failed: %s",
             esp_err_to_name(ret));
    cleanup_panel();
    return;
  }

  if (!RunPanelProbes(io_handle_))
  {
    ESP_LOGW(kTag,
             "panel probes were not readable; continuing because this QSPI "
             "read path is best-effort only");
  }

  ESP_LOGI(kTag, "panel initialized with reference reset/init sequence");
}

inline void AMOLED::DrawTestPattern()
{
  if (panel_handle_ == nullptr)
  {
    ESP_LOGE(kTag, "skip test pattern because no responsive panel was found");
    return;
  }

  auto *line_buffer = static_cast<uint16_t *>(heap_caps_malloc(
      config_.width * config_.chunk_lines * sizeof(uint16_t),
      MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
  ESP_ERROR_CHECK(line_buffer ? ESP_OK : ESP_ERR_NO_MEM);

  for (int y = 0; y < config_.height; y += config_.chunk_lines)
  {
    const int lines = std::min(config_.chunk_lines, config_.height - y);
    for (int line = 0; line < lines; ++line)
    {
      const uint16_t color = ColorForLine(y + line);
      uint16_t *dst = line_buffer + (line * config_.width);
      for (int x = 0; x < config_.width; ++x)
      {
        dst[x] = color;
      }
    }

    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel_handle_, 0, y, config_.width,
                                              y + lines, line_buffer));
  }

  heap_caps_free(line_buffer);
  ESP_LOGI(kTag, "test pattern drawn");
}
