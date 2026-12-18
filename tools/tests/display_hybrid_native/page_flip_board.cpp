#include <Arduino.h>
#define DISPLAY_RGB_WIDTH 800
#define DISPLAY_RGB_HEIGHT 480
#include "../../benchmarks/RgbTrialPageFlip.h"

bool ofe_check_page_flip_board(esp_lcd_panel_handle_t panel, void* front, uint16_t*& back) {
  RgbTrialPageFlip flip;
  if (!flip.attach(panel)) return false;
  flip.begin(front);
  flip.damage(0, 0, DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT);
  const bool result = flip.present(panel, back);
  flip.report();
  return result;
}
