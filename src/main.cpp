#include <M5Dial.h>

void setup() {
    auto cfg = M5.config();
    M5Dial.begin(cfg, true, false);  // Encoder an, RFID aus
    M5Dial.Display.fillScreen(TFT_BLACK);
}

void loop() {
    M5Dial.update();
}
