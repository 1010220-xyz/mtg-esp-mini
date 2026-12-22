/* The CrowPanel 7" screen and touch (DIS08070H, hardware V2 and V3).
   Settings and start-up order are from MTG-ESP's scr_crow70.h, where
   they work on this board. */
#ifndef TABLE7_PANEL_H
#define TABLE7_PANEL_H
#include <Arduino.h>
#include <Wire.h>
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>

#define BACKLIGHT_PIN 2

class panel_t : public lgfx::LGFX_Device {
    lgfx::Bus_RGB bus;
    lgfx::Panel_RGB rgb;
    lgfx::Touch_GT911 touch;

public:
    panel_t(void)
    {
        {
            auto c = rgb.config();
            c.memory_width = c.panel_width = 800;
            c.memory_height = c.panel_height = 480;
            c.offset_x = c.offset_y = 0;
            rgb.config(c);
        }
        {
            auto c = rgb.config_detail();
            c.use_psram = 1;
            rgb.config_detail(c);
        }
        {
            auto c = bus.config();
            c.panel = &rgb;
            c.pin_d0 = GPIO_NUM_15; c.pin_d1 = GPIO_NUM_7; c.pin_d2 = GPIO_NUM_6; c.pin_d3 = GPIO_NUM_5; c.pin_d4 = GPIO_NUM_4;       /* blue */
            c.pin_d5 = GPIO_NUM_9; c.pin_d6 = GPIO_NUM_46; c.pin_d7 = GPIO_NUM_3; c.pin_d8 = GPIO_NUM_8; c.pin_d9 = GPIO_NUM_16; c.pin_d10 = GPIO_NUM_1;   /* green */
            c.pin_d11 = GPIO_NUM_14; c.pin_d12 = GPIO_NUM_21; c.pin_d13 = GPIO_NUM_47; c.pin_d14 = GPIO_NUM_48; c.pin_d15 = GPIO_NUM_45; /* red */
            c.pin_henable = GPIO_NUM_41;
            c.pin_vsync = GPIO_NUM_40;
            c.pin_hsync = GPIO_NUM_39;
            c.pin_pclk = GPIO_NUM_0;
            c.freq_write = 12000000;
            c.hsync_polarity = 0;
            c.hsync_front_porch = 40;
            c.hsync_pulse_width = 48;
            c.hsync_back_porch = 40;
            c.vsync_polarity = 0;
            c.vsync_front_porch = 1;
            c.vsync_pulse_width = 31;
            c.vsync_back_porch = 13;
            c.pclk_active_neg = 1;
            c.de_idle_high = 0;
            c.pclk_idle_high = 0;
            bus.config(c);
            rgb.setBus(&bus);
        }
        {
            auto c = touch.config();
            c.x_min = 0;
            c.x_max = 799;
            c.y_min = 0;
            c.y_max = 479;
            c.pin_int = -1;
            c.pin_rst = -1;
            c.bus_shared = false;
            c.offset_rotation = 0;
            c.i2c_port = I2C_NUM_1;
            c.pin_sda = GPIO_NUM_19;
            c.pin_scl = GPIO_NUM_20;
            c.freq = 400000;
            c.i2c_addr = 0x14;                   /* LovyanGFX falls back to 0x5D */
            touch.config(c);
            rgb.setTouch(&touch);
        }
        setPanel(&rgb);
    }

    /* Elecrow's start-up: these pins low, then (V3 boards) reset the touch
       chip through the PCA9557. V2 boards have no PCA9557 and ignore it. */
    void start(void)
    {
        static const uint8_t low[] = {38, 17, 18, 42};
        for (int i = 0; i < 4; i++) { pinMode(low[i], OUTPUT); digitalWrite(low[i], LOW); }
        Wire.begin(19, 20);
        expander(0x02, 0x00);
        expander(0x03, 0x00);
        expander(0x01, 0x00);
        delay(20);
        expander(0x01, 0x01);
        delay(100);
        expander(0x03, 0x02);
        Wire.end();
        ledcAttach(BACKLIGHT_PIN, 5000, 10);
        ledcWrite(BACKLIGHT_PIN, 0);
        init();
        fillScreen(0);
    }
    void backlight(int percent) { ledcWrite(BACKLIGHT_PIN, (uint32_t)percent * 1023 / 100); }

private:
    static void expander(uint8_t reg, uint8_t val)
    {
        Wire.beginTransmission(0x18);
        Wire.write(reg);
        Wire.write(val);
        Wire.endTransmission();
    }
};
#endif
