#pragma once
using esp_err_t = int;
using esp_lcd_panel_handle_t = void*;
struct esp_lcd_rgb_panel_event_data_t {};
using esp_lcd_rgb_panel_frame_buf_complete_cb_t = bool(*)(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*, void*);
struct esp_lcd_rgb_panel_event_callbacks_t { esp_lcd_rgb_panel_frame_buf_complete_cb_t on_frame_buf_complete = nullptr; };
constexpr int ESP_OK = 0, ESP_ERR_TIMEOUT = 0x107;
esp_err_t esp_lcd_rgb_panel_register_event_callbacks(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_callbacks_t*, void*);
