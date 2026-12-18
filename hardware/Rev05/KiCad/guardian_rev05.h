#pragma once
// Rev 0.5 board map for ESP32-C3. GPIO numbers, not module pad numbers.
// Leave R18 unpopulated until the display supplier confirms LED ratings.
namespace guardian_rev05 {
constexpr bool ECG_POPULATED = false;
constexpr int ECG_ADC = 0;
constexpr int BUZZER_DRIVER = 1;
constexpr int PPG_INT = 3;
constexpr int TFT_SCLK = 4;
constexpr int TFT_MOSI = 5;
constexpr int TFT_CS = 6;
constexpr int TFT_DC = 7;
constexpr int TFT_BL = 8; // boot strap, pulled high. Set low after reset.
constexpr int BOOT_BUTTON = 9;
constexpr int TFT_RST = 10;
constexpr int USB_DM = 18;
constexpr int USB_DP = 19;
constexpr int I2C_SDA = 20; // UART0 RX
constexpr int I2C_SCL = 21; // UART0 TX
constexpr int TFT_WIDTH = 240;
constexpr int TFT_HEIGHT = 240;
constexpr int LOGIC_MV = 3180;
constexpr bool BACKLIGHT_POPULATED = false;
}
