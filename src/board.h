// Brochage du MaTouch ESP32-S3 Rotary 2.1" (MTE21RO), d'après le schéma v1.1 et les exemples Makerfabs.
#pragma once

#define PIN_I2C_SDA 17   // connecteur J1 : tactile CST826 (0x15) et horloge DS3231 (0x68)
#define PIN_I2C_SCL 18
#define PIN_BACKLIGHT 38
#define PIN_ENC_CLK 13
#define PIN_ENC_DT 10
#define PIN_BUTTON 14
#define PIN_RING 44      // RX du connecteur J2, via 74AHCT125 vers l'anneau alimenté en 5 V
#define PIN_SPARE 43     // TX du connecteur J2

#define SCREEN_SIZE 480
