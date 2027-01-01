/**
 * @file lora_wt_config.h
 * @brief Конфігурація вибору радіомодуля LoRa, пінів та параметрів аудіо для плати-модуля ESP32.
 * @details Для вибору типу LoRa розкоментуйте один із макросів або передайте його через build_flags у platformio.ini.
 */
#pragma once

#include <stdint.h>

// Вибір підключеного модуля LoRa:
#if !defined(LORA_MODULE_E22M) && !defined(LORA_MODULE_E220T) && !defined(LORA_MODULE_E32)
#define LORA_MODULE_E22M
// #define LORA_MODULE_E220T
// #define LORA_MODULE_E32
#endif

// Кнопка PTT (Push-To-Talk)
#define PIN_WT_PTT_BTN 13
#define WT_PTT_ACTIVE_LEVEL LOW

// Підсилення сигналу з цифрового мікрофона перед AGC (дБ)
#define WT_MIC_PREGAIN_DB 12

// Піни для SPI-модуля E22-400M30S (SX1268)
#define PIN_LORA_SPI_SCK 18
#define PIN_LORA_SPI_MISO 19
#define PIN_LORA_SPI_MOSI 23
#define PIN_LORA_SPI_CS 5
#define PIN_LORA_SPI_RST 16
#define PIN_LORA_SPI_BUSY 17
#define PIN_LORA_SPI_DIO1 21
#define PIN_LORA_SPI_RXEN 22
#define PIN_LORA_SPI_TXEN -1  // -1: керування TXEN через DIO2; або вкажіть GPIO

// Піни для UART-модулів E220-400T22D / E32-433T33D
#define PIN_LORA_UART_RX 16   // RX ESP32 -> TXD LoRa
#define PIN_LORA_UART_TX 17   // TX ESP32 -> RXD LoRa
#define PIN_LORA_UART_M0 18
#define PIN_LORA_UART_M1 19
#define PIN_LORA_UART_AUX 21
