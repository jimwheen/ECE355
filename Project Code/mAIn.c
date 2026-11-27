//
// This file is part of the GNU ARM Eclipse distribution.
// Copyright (c) 2014 Liviu Ionescu.
//

// ----------------------------------------------------------------------------

#include <stdio.h>
#include "diag/Trace.h"
#include <string.h>
#include "cmsis/cmsis_device.h"

// ----- main() ---------------------------------------------------------------

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wmissing-declarations"
#pragma GCC diagnostic ignored "-Wreturn-type"

volatile unsigned int Freq = 0;  // Measured frequency value (updated by EXTI2 ISR)
unsigned int Res = 0;            // Measured resistance value in ohm
volatile uint8_t CalibrationFactor; // Calibration factor for the ADC

/* Clock prescaler for TIM2 timer: no prescaling */
#define myTIM2_PRESCALER ((uint16_t)0x0000)

/* Maximum possible setting for overflow */
#define myTIM2_PERIOD ((uint32_t)0xFFFFFFFF)

/* Clock prescaler for TIM3 timer: 1 = 1ms. 48Mhz / 48000 - 1 = 1,000 ticks/sec */
#define myTIM3_PRESCALER ((uint16_t)47999)

/* Initial delay count for TIM3 timer, max value so delay is never bigger than overflow */
#define myTIM3_PERIOD ((uint32_t)0xFFFF)

/* Max resistance of the potentiometer in ohm */
#define POT_MAX_OHMS ((uint32_t)5000)

/* ADC max resolution */
#define ADC_MAX_VALUE ((uint32_t)4095)

// For OLED Screen
void oled_Write(unsigned char);
void oled_Write_Cmd(unsigned char);
void oled_Write_Data(unsigned char);
void oled_config(void);
void refresh_OLED(void);
void delay(uint32_t);

// GPIO & Timers & Interrupts
void myGPIOA_Init(void);
void myGPIOB_Init(void);
void myTIM2_Init(void);
void myTIM3_Init(void);
void myEXTI_Init(void);

// For DAC
void myDAC_Init(void);
void dac_Set_12Bit(uint16_t val);

// For ADC
void myADC_Init(void);
void myADC_Disable(void);
void myADC_Enable(void);
void myADC_Calibrate(void);
uint16_t myADC_Read(void);

SPI_HandleTypeDef SPI_Handle;

// Global variable for EXTI edge tracking
volatile uint16_t edgeCount = 0; // If 0, first edge not detected; if 1, first edge detected

//
// LED Display initialization commands
//
unsigned char oled_init_cmds[] =
{
    0xAE,
    0x20, 0x00,
    0x40,
    0xA0 | 0x01,
    0xA8, 0x40 - 1,
    0xC0 | 0x08,
    0xD3, 0x00,
    0xDA, 0x32,
    0xD5, 0x80,
    0xD9, 0x22,
    0xDB, 0x30,
    0x81, 0xFF,
    0xA4,
    0xA6,
    0xAD, 0x30,
    0x8D, 0x10,
    0xAE | 0x01,
    0xC0,
    0xA0
};

//
// Character specifications for LED Display (1 row = 8 bytes = 1 ASCII character)
//
unsigned char Characters[][8] = {
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // SPACE
    {0b00000000, 0b00000000, 0b01011111, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // !
    {0b00000000, 0b00000111, 0b00000000, 0b00000111, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // "
    {0b00010100, 0b01111111, 0b00010100, 0b01111111, 0b00010100,0b00000000, 0b00000000, 0b00000000},  // #
    {0b00100100, 0b00101010, 0b01111111, 0b00101010, 0b00010010,0b00000000, 0b00000000, 0b00000000},  // $
    {0b00100011, 0b00010011, 0b00001000, 0b01100100, 0b01100010,0b00000000, 0b00000000, 0b00000000},  // %
    {0b00110110, 0b01001001, 0b01010101, 0b00100010, 0b01010000,0b00000000, 0b00000000, 0b00000000},  // &
    {0b00000000, 0b00000101, 0b00000011, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // '
    {0b00000000, 0b00011100, 0b00100010, 0b01000001, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // (
    {0b00000000, 0b01000001, 0b00100010, 0b00011100, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // )
    {0b00010100, 0b00001000, 0b00111110, 0b00001000, 0b00010100,0b00000000, 0b00000000, 0b00000000},  // *
    {0b00001000, 0b00001000, 0b00111110, 0b00001000, 0b00001000,0b00000000, 0b00000000, 0b00000000},  // +
    {0b00000000, 0b01010000, 0b00110000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // ,
    {0b00001000, 0b00001000, 0b00001000, 0b00001000, 0b00001000,0b00000000, 0b00000000, 0b00000000},  // -
    {0b00000000, 0b01100000, 0b01100000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // .
    {0b00100000, 0b00010000, 0b00001000, 0b00000100, 0b00000010,0b00000000, 0b00000000, 0b00000000},  // /
    {0b00111110, 0b01010001, 0b01001001, 0b01000101, 0b00111110,0b00000000, 0b00000000, 0b00000000},  // 0
    {0b00000000, 0b01000010, 0b01111111, 0b01000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // 1
    {0b01000010, 0b01100001, 0b01010001, 0b01001001, 0b01000110,0b00000000, 0b00000000, 0b00000000},  // 2
    {0b00100001, 0b01000001, 0b01000101, 0b01001011, 0b00110001,0b00000000, 0b00000000, 0b00000000},  // 3
    {0b00011000, 0b00010100, 0b00010010, 0b01111111, 0b00010000,0b00000000, 0b00000000, 0b00000000},  // 4
    {0b00100111, 0b01000101, 0b01000101, 0b01000101, 0b00111001,0b00000000, 0b00000000, 0b00000000},  // 5
    {0b00111100, 0b01001010, 0b01001001, 0b01001001, 0b00110000,0b00000000, 0b00000000, 0b00000000},  // 6
    {0b00000011, 0b00000001, 0b01110001, 0b00001001, 0b00000111,0b00000000, 0b00000000, 0b00000000},  // 7
    {0b00110110, 0b01001001, 0b01001001, 0b01001001, 0b00110110,0b00000000, 0b00000000, 0b00000000},  // 8
    {0b00000110, 0b01001001, 0b01001001, 0b00101001, 0b00011110,0b00000000, 0b00000000, 0b00000000},  // 9
    {0b00000000, 0b00110110, 0b00110110, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // :
    {0b00000000, 0b01010110, 0b00110110, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // ;
    {0b00001000, 0b00010100, 0b00100010, 0b01000001, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // <
    {0b00010100, 0b00010100, 0b00010100, 0b00010100, 0b00010100,0b00000000, 0b00000000, 0b00000000},  // =
    {0b00000000, 0b01000001, 0b00100010, 0b00010100, 0b00001000,0b00000000, 0b00000000, 0b00000000},  // >
    {0b00000010, 0b00000001, 0b01010001, 0b00001001, 0b00000110,0b00000000, 0b00000000, 0b00000000},  // ?
    {0b00110010, 0b01001001, 0b01111001, 0b01000001, 0b00111110,0b00000000, 0b00000000, 0b00000000},  // @
    {0b01111110, 0b00010001, 0b00010001, 0b00010001, 0b01111110,0b00000000, 0b00000000, 0b00000000},  // A
    {0b01111111, 0b01001001, 0b01001001, 0b01001001, 0b00110110,0b00000000, 0b00000000, 0b00000000},  // B
    {0b00111110, 0b01000001, 0b01000001, 0b01000001, 0b00100010,0b00000000, 0b00000000, 0b00000000},  // C
    {0b01111111, 0b01000001, 0b01000001, 0b00100010, 0b00011100,0b00000000, 0b00000000, 0b00000000},  // D
    {0b01111111, 0b01001001, 0b01001001, 0b01001001, 0b01000001,0b00000000, 0b00000000, 0b00000000},  // E
    {0b01111111, 0b00001001, 0b00001001, 0b00001001, 0b00000001,0b00000000, 0b00000000, 0b00000000},  // F
    {0b00111110, 0b01000001, 0b01001001, 0b01001001, 0b01111010,0b00000000, 0b00000000, 0b00000000},  // G
    {0b01111111, 0b00001000, 0b00001000, 0b00001000, 0b01111111,0b00000000, 0b00000000, 0b00000000},  // H
    {0b01000000, 0b01000001, 0b01111111, 0b01000001, 0b01000000,0b00000000, 0b00000000, 0b00000000},  // I
    {0b00100000, 0b01000000, 0b01000001, 0b00111111, 0b00000001,0b00000000, 0b00000000, 0b00000000},  // J
    {0b01111111, 0b00001000, 0b00010100, 0b00100010, 0b01000001,0b00000000, 0b00000000, 0b00000000},  // K
    {0b01111111, 0b01000000, 0b01000000, 0b01000000, 0b01000000,0b00000000, 0b00000000, 0b00000000},  // L
    {0b01111111, 0b00000010, 0b00001100, 0b00000010, 0b01111111,0b00000000, 0b00000000, 0b00000000},  // M
    {0b01111111, 0b00000100, 0b00001000, 0b00010000, 0b01111111,0b00000000, 0b00000000, 0b00000000},  // N
    {0b00111110, 0b01000001, 0b01000001, 0b01000001, 0b00111110,0b00000000, 0b00000000, 0b00000000},  // O
    {0b01111111, 0b00001001, 0b00001001, 0b00001001, 0b00000110,0b00000000, 0b00000000, 0b00000000},  // P
    {0b00111110, 0b01000001, 0b01010001, 0b00100001, 0b01011110,0b00000000, 0b00000000, 0b00000000},  // Q
    {0b01111111, 0b00001001, 0b00011001, 0b00101001, 0b01000110,0b00000000, 0b00000000, 0b00000000},  // R
    {0b01000110, 0b01001001, 0b01001001, 0b01001001, 0b00110001,0b00000000, 0b00000000, 0b00000000},  // S
    {0b00000001, 0b00000001, 0b01111111, 0b00000001, 0b00000001,0b00000000, 0b00000000, 0b00000000},  // T
    {0b00111111, 0b01000000, 0b01000000, 0b01000000, 0b00111111,0b00000000, 0b00000000, 0b00000000},  // U
    {0b00011111, 0b00100000, 0b01000000, 0b00100000, 0b00011111,0b00000000, 0b00000000, 0b00000000},  // V
    {0b00111111, 0b01000000, 0b00111000, 0b01000000, 0b00111111,0b00000000, 0b00000000, 0b00000000},  // W
    {0b01100011, 0b00010100, 0b00001000, 0b00010100, 0b01100011,0b00000000, 0b00000000, 0b00000000},  // X
    {0b00000111, 0b00001000, 0b01110000, 0b00001000, 0b00000111,0b00000000, 0b00000000, 0b00000000},  // Y
    {0b01100001, 0b01010001, 0b01001001, 0b01000101, 0b01000011,0b00000000, 0b00000000, 0b00000000},  // Z
    {0b01111111, 0b01000001, 0b00000000, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // [
    {0b00010101, 0b00010110, 0b01111100, 0b00010110, 0b00010101,0b00000000, 0b00000000, 0b00000000},  // back slash
    {0b00000000, 0b00000000, 0b00000000, 0b01000001, 0b01111111,0b00000000, 0b00000000, 0b00000000},  // ]
    {0b00000100, 0b00000010, 0b00000001, 0b00000010, 0b00000100,0b00000000, 0b00000000, 0b00000000},  // ^
    {0b01000000, 0b01000000, 0b01000000, 0b01000000, 0b01000000,0b00000000, 0b00000000, 0b00000000},  // _
    {0b00000000, 0b00000001, 0b00000010, 0b00000100, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // `
    {0b00100000, 0b01010100, 0b01010100, 0b01010100, 0b01111000,0b00000000, 0b00000000, 0b00000000},  // a
    {0b01111111, 0b01001000, 0b01000100, 0b01000100, 0b00111000,0b00000000, 0b00000000, 0b00000000},  // b
    {0b00111000, 0b01000100, 0b01000100, 0b01000100, 0b00100000,0b00000000, 0b00000000, 0b00000000},  // c
    {0b00111000, 0b01000100, 0b01000100, 0b01001000, 0b01111111,0b00000000, 0b00000000, 0b00000000},  // d
    {0b00111000, 0b01010100, 0b01010100, 0b01010100, 0b00011000,0b00000000, 0b00000000, 0b00000000},  // e
    {0b00001000, 0b01111110, 0b00001001, 0b00000001, 0b00000010,0b00000000, 0b00000000, 0b00000000},  // f
    {0b00001100, 0b01010010, 0b01010010, 0b01010010, 0b00111110,0b00000000, 0b00000000, 0b00000000},  // g
    {0b01111111, 0b00001000, 0b00000100, 0b00000100, 0b01111000,0b00000000, 0b00000000, 0b00000000},  // h
    {0b00000000, 0b01000100, 0b01111101, 0b01000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // i
    {0b00100000, 0b01000000, 0b01000100, 0b00111101, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // j
    {0b01111111, 0b00010000, 0b00101000, 0b01000100, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // k
    {0b00000000, 0b01000001, 0b01111111, 0b01000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // l
    {0b01111100, 0b00000100, 0b00011000, 0b00000100, 0b01111000,0b00000000, 0b00000000, 0b00000000},  // m
    {0b01111100, 0b00001000, 0b00000100, 0b00000100, 0b01111000,0b00000000, 0b00000000, 0b00000000},  // n
    {0b00111000, 0b01000100, 0b01000100, 0b01000100, 0b00111000,0b00000000, 0b00000000, 0b00000000},  // o
    {0b01111100, 0b00010100, 0b00010100, 0b00010100, 0b00001000,0b00000000, 0b00000000, 0b00000000},  // p
    {0b00001000, 0b00010100, 0b00010100, 0b00011000, 0b01111100,0b00000000, 0b00000000, 0b00000000},  // q
    {0b01111100, 0b00001000, 0b00000100, 0b00000100, 0b00001000,0b00000000, 0b00000000, 0b00000000},  // r
    {0b01001000, 0b01010100, 0b01010100, 0b01010100, 0b00100000,0b00000000, 0b00000000, 0b00000000},  // s
    {0b00000100, 0b00111111, 0b01000100, 0b01000000, 0b00100000,0b00000000, 0b00000000, 0b00000000},  // t
    {0b00111100, 0b01000000, 0b01000000, 0b00100000, 0b01111100,0b00000000, 0b00000000, 0b00000000},  // u
    {0b00011100, 0b00100000, 0b01000000, 0b00100000, 0b00011100,0b00000000, 0b00000000, 0b00000000},  // v
    {0b00111100, 0b01000000, 0b00111000, 0b01000000, 0b00111100,0b00000000, 0b00000000, 0b00000000},  // w
    {0b01000100, 0b00101000, 0b00010000, 0b00101000, 0b01000100,0b00000000, 0b00000000, 0b00000000},  // x
    {0b00001100, 0b01010000, 0b01010000, 0b01010000, 0b00111100,0b00000000, 0b00000000, 0b00000000},  // y
    {0b01000100, 0b01100100, 0b01010100, 0b01001100, 0b01000100,0b00000000, 0b00000000, 0b00000000},  // z
    {0b00000000, 0b00001000, 0b00110110, 0b01000001, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // {
    {0b00000000, 0b00000000, 0b01111111, 0b00000000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // |
    {0b00000000, 0b01000001, 0b00110110, 0b00001000, 0b00000000,0b00000000, 0b00000000, 0b00000000},  // }
    {0b00001000, 0b00001000, 0b00101010, 0b00011100, 0b00001000,0b00000000, 0b00000000, 0b00000000},  // ~
    {0b00001000, 0b00011100, 0b00101010, 0b00001000, 0b00001000,0b00000000, 0b00000000, 0b00000000}   // <-
};

void SystemClock48MHz( void )
{
    // Disable the PLL
    RCC->CR &= ~(RCC_CR_PLLON);

    // Wait for the PLL to unlock
    while (( RCC->CR & RCC_CR_PLLRDY ) != 0 );

    // Configure the PLL for a 48MHz system clock
    RCC->CFGR = 0x00280000;

    // Enable the PLL
    RCC->CR |= RCC_CR_PLLON;

    // Wait for the PLL to lock
    while (( RCC->CR & RCC_CR_PLLRDY ) != RCC_CR_PLLRDY );

    // Switch the processor to the PLL clock source
    RCC->CFGR = ( RCC->CFGR & (~RCC_CFGR_SW_Msk)) | RCC_CFGR_SW_PLL;

    // Update the system with the new clock frequency
    SystemCoreClockUpdate();
}

int main(int argc, char* argv[])
{
    SystemClock48MHz(); /* Speed up System Clock to 48Mhz */

    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGCOMPEN; /* Enable SYSCFG clock for EXTI */

    myTIM2_Init();  /* Initialize TIM2 for frequency capture */
    myTIM3_Init();  /* Initialize TIM3 for delays */
    myGPIOA_Init(); /* Initialize GPIOA */
    myGPIOB_Init(); /* Initialize GPIOB */
    myEXTI_Init();  /* Initialize EXTI2 on PB2 */
    oled_config();  /* Initialize OLED Configurations */

    myDAC_Init();
    myADC_Init();

    // 4095 is max voltage so 3.3V
    dac_Set_12Bit(4095);

    while (1)
    {
        /* Convert latest 12-bit ADC reading (0..4095) to ohms (0..POT_MAX_OHMS) */
        Res = (unsigned int)(((uint32_t)myADC_Read() * POT_MAX_OHMS) / ADC_MAX_VALUE);

        refresh_OLED(); /* Refresh Screen continuously */
    }
}

//
// TIM2 Frequency Capture & Interrupt Functions
//
void myTIM2_Init(void)
{
    /* Enable clock for TIM2 peripheral */
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    /* Configure TIM2: buffer auto-reload, count up, stop on overflow,
     * enable update events, interrupt on overflow only */
    TIM2->CR1 = ((uint16_t)0x008C);

    /* Set clock prescaler value */
    TIM2->PSC = myTIM2_PRESCALER;

    /* Set auto-reloaded delay */
    TIM2->ARR = myTIM2_PERIOD;

    /* Update timer registers */
    TIM2->EGR = ((uint16_t)0x0001);

    /* Assign TIM2 interrupt priority = 0 in NVIC */
    NVIC_SetPriority(TIM2_IRQn, 0);

    /* Enable TIM2 interrupts in NVIC */
    NVIC_EnableIRQ(TIM2_IRQn);

    /* Enable update interrupt generation */
    TIM2->DIER |= TIM_DIER_UIE;
}

void myEXTI_Init(void)
{
    /* Map EXTI2 line to PB2 */
    SYSCFG->EXTICR[0] = SYSCFG_EXTICR1_EXTI2_PB;

    /* EXTI2 line interrupts: set rising-edge trigger */
    EXTI->RTSR |= EXTI_RTSR_TR2;

    /* Unmask interrupts from EXTI2 line */
    EXTI->IMR |= EXTI_IMR_MR2;

    /* Assign EXTI2 interrupt priority = 0 in NVIC */
    NVIC_SetPriority(EXTI2_3_IRQn, 0);

    /* Enable EXTI2 interrupts in NVIC */
    NVIC_EnableIRQ(EXTI2_3_IRQn);
}

void TIM2_IRQHandler(void)
{
    /* Check if update interrupt flag is indeed set */
    if ((TIM2->SR & TIM_SR_UIF) != 0)
    {
        /* Clear update interrupt flag */
        TIM2->SR &= ~TIM_SR_UIF;

        /* Restart stopped timer */
        TIM2->CR1 |= TIM_CR1_CEN;
    }
}

void EXTI2_3_IRQHandler(void)
{
    uint32_t edgeClock = 0;

    /* Check if EXTI2 interrupt pending flag is indeed set */
    if ((EXTI->PR & EXTI_PR_PR2) != 0)
    {
        // 1. If this is the first edge:
        if (edgeCount == 0)
        {
            // Clear count register (TIM2->CNT)
            TIM2->CNT &= ~TIM_CNT_CNT;

            // Start timer (TIM2->CR1)
            TIM2->CR1 |= TIM_CR1_CEN;

            edgeCount++;
        }
        // Else (this is the second edge):
        else
        {
            // Stop timer (TIM2->CR1)
            TIM2->CR1 &= ~(TIM_CR1_CEN);

            // Read out count register (TIM2->CNT)
            edgeClock = TIM2->CNT;

            // Update global Freq variable for the OLED display (avoid division by 0)
            if (edgeClock > 0)
            {
                Freq = (unsigned int)(SystemCoreClock / edgeClock);
            }

            edgeCount = 0;
        }

        // 2. Clear EXTI2 interrupt pending flag (EXTI->PR)
        EXTI->PR |= EXTI_PR_PR2;
    }
}

//
// TIM3 Delay Functions
//
void myTIM3_Init( void )
{
    /* Enable clock for TIM3 peripheral */
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;

    /* Configure TIM3: buffer auto-reload, count up, stop on overflow,
     * enable update events, no interrupts */
    TIM3->CR1 = ((uint16_t)0x008C);

    /* Set clock pre-scaler value (1 clock = 1ms) */
    TIM3->PSC = myTIM3_PRESCALER;

    /* Set auto-reloaded delay */
    TIM3->ARR = myTIM3_PERIOD;

    /* Update timer registers */
    TIM3->EGR = ((uint16_t)0x0001);
}

void delay(uint32_t delayMS)
{
    /* Stop timer */
    TIM3->CR1 &= ~(TIM_CR1_CEN);

    /* Reset timer count to 0 */
    TIM3->CNT = 0;

    /* Start counting timer pulses (1ms increments) */
    TIM3->CR1 |= TIM_CR1_CEN;

    /* Wait until delay is reached */
    while(TIM3->CNT < delayMS);

    /* Stop timer */
    TIM3->CR1 &= ~(TIM_CR1_CEN);
}

//
// LED Display Functions
//
void refresh_OLED( void )
{
    // Buffer size = at most 16 characters per PAGE + terminating '\0'
    unsigned char Buffer[17];

    snprintf( (char *)Buffer, sizeof( Buffer ), "Example Values:");

    /* Select page 0 (ie display row 0) */
    oled_Write_Cmd(0xB0);

    /* Select starting SEG (column) */
    int current_col = 5;

    for( int i=0; Buffer[i] != '\0'; i++)
    {
        unsigned int c = Buffer[i];
        for ( int col = 0; col < 8; col++)
        {
            oled_Write_Cmd(0x00 | (current_col & 0x0F));
            oled_Write_Cmd(0x10 | (current_col >> 4 & 0x0F));
            oled_Write_Data(Characters[c][col]);
            current_col++;
        }
    }

    snprintf( (char *)Buffer, sizeof( Buffer ), "R: %5u Ohms", Res );
    oled_Write_Cmd(0xB2);
    current_col = 5;
    for( int i=0; Buffer[i] != '\0'; i++)
    {
        unsigned int c = Buffer[i];
        for ( int col = 0; col < 8; col++)
        {
            oled_Write_Cmd(0x00 | (current_col & 0x0F));
            oled_Write_Cmd(0x10 | (current_col >> 4 & 0x0F));
            oled_Write_Data(Characters[c][col]);
            current_col++;
        }
    }

    snprintf( (char *)Buffer, sizeof( Buffer ), "F: %5u Hz", Freq );
    oled_Write_Cmd(0xB3);
    current_col = 5;
    for( int i=0; Buffer[i] != '\0'; i++)
    {
        unsigned int c = Buffer[i];
        for ( int col = 0; col < 8; col++)
        {
            oled_Write_Cmd(0x00 | (current_col & 0x0F));
            oled_Write_Cmd(0x10 | (current_col >> 4 & 0x0F));
            oled_Write_Data(Characters[c][col]);
            current_col++;
        }
    }

    /* Wait for ~100 ms to get ~10 frames/sec refresh rate */
    delay(100);
}

void oled_Write_Cmd( unsigned char cmd )
{
    GPIOB->BSRR = GPIO_BSRR_BS_8;
    GPIOB->BSRR = GPIO_BSRR_BR_9;
    GPIOB->BSRR = GPIO_BSRR_BR_8;
    oled_Write( cmd );
    GPIOB->BSRR = GPIO_BSRR_BS_8;
}

void oled_Write_Data( unsigned char data )
{
    GPIOB->BSRR = GPIO_BSRR_BS_8;
    GPIOB->BSRR = GPIO_BSRR_BS_9;
    GPIOB->BSRR = GPIO_BSRR_BR_8;
    oled_Write( data );
    GPIOB->BSRR = GPIO_BSRR_BS_8;
}

void oled_Write( unsigned char Value )
{
    while((SPI2->SR & SPI_SR_TXE) == 0);
    HAL_SPI_Transmit( &SPI_Handle, &Value, 1, HAL_MAX_DELAY );
    while((SPI2->SR & SPI_SR_TXE) == 0);
}

void myGPIOA_Init( void )
{
    /* Enable clock for GPIOA peripheral registers */
    RCC->AHBENR |= RCC_AHBENR_GPIOAEN;

    /* Clear the MODER register for PA1 */
    GPIOA->MODER &= ~(GPIO_MODER_MODER1);

    /* Configure PA1 as analog (moder=11) */
    GPIOA->MODER |= (GPIO_MODER_MODER1);

    /* Ensure push-pull mode selected for PA1 */
    GPIOA->OTYPER &= ~(GPIO_OTYPER_OT_1);

    /* Ensure no pull-up/pull-down for PA1 */
    GPIOA->PUPDR &= ~(GPIO_PUPDR_PUPDR1);
}

void myGPIOB_Init( void )
{
    /* Enable clock for GPIOB peripheral */
    RCC->AHBENR |= RCC_AHBENR_GPIOBEN;

    /* Clear MODER registers for PB2 (input) and PB8, PB9, PB11, PB13, PB15 */
    GPIOB->MODER &= ~(GPIO_MODER_MODER2 | GPIO_MODER_MODER8 | GPIO_MODER_MODER9 | GPIO_MODER_MODER11 | GPIO_MODER_MODER13 | GPIO_MODER_MODER15);

    /* Configure PB8, PB9 and PB11 as outputs & PB13 and PB15 as Alternate Functions (PB2 remains 00 = input) */
    GPIOB->MODER |= (GPIO_MODER_MODER8_0 | GPIO_MODER_MODER9_0 | GPIO_MODER_MODER11_0 | GPIO_MODER_MODER13_1 | GPIO_MODER_MODER15_1);

    /* Ensure push-pull mode selected for PB8, PB9, PB11, PB13 and PB15 */
    GPIOB->OTYPER &= ~(GPIO_OTYPER_OT_8 | GPIO_OTYPER_OT_9 | GPIO_OTYPER_OT_11 | GPIO_OTYPER_OT_13 | GPIO_OTYPER_OT_15);

    /* Setting high-speed mode for PB8, PB9, PB11, PB13 and PB15 */
    GPIOB->OSPEEDR |= (GPIO_OSPEEDER_OSPEEDR8 | GPIO_OSPEEDER_OSPEEDR9 | GPIO_OSPEEDER_OSPEEDR11 | GPIO_OSPEEDER_OSPEEDR13 | GPIO_OSPEEDER_OSPEEDR15);

    /* Ensure no pull-up/pull-down for PB2, PB8, PB9, PB11, PB13 and PB15 */
    GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPDR2 | GPIO_PUPDR_PUPDR8 | GPIO_PUPDR_PUPDR9 | GPIO_PUPDR_PUPDR11 | GPIO_PUPDR_PUPDR13 | GPIO_PUPDR_PUPDR15);

    /* Pins 8-15 use the high register (AFR[1]), set to AF0 */
    GPIOB->AFR[1] &= ~(GPIO_AFRH_AFSEL13);
    GPIOB->AFR[1] &= ~(GPIO_AFRH_AFSEL15);
}

void oled_config( void )
{
    RCC->APB1ENR |= RCC_APB1ENR_SPI2EN;

    SPI_Handle.Instance = SPI2;
    SPI_Handle.Init.Direction = SPI_DIRECTION_1LINE;
    SPI_Handle.Init.Mode = SPI_MODE_MASTER;
    SPI_Handle.Init.DataSize = SPI_DATASIZE_8BIT;
    SPI_Handle.Init.CLKPolarity = SPI_POLARITY_LOW;
    SPI_Handle.Init.CLKPhase = SPI_PHASE_1EDGE;
    SPI_Handle.Init.NSS = SPI_NSS_SOFT;
    SPI_Handle.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_256;
    SPI_Handle.Init.FirstBit = SPI_FIRSTBIT_MSB;
    SPI_Handle.Init.CRCPolynomial = 7;

    HAL_SPI_Init( &SPI_Handle );
    __HAL_SPI_ENABLE( &SPI_Handle );

    /* Reset LED Display (RES# = PB11) */
    GPIOB->BSRR = GPIO_BSRR_BR_11;
    delay(10);
    GPIOB->BSRR = GPIO_BSRR_BS_11;
    delay(10);

    for ( unsigned int i = 0; i < sizeof( oled_init_cmds ); i++ )
    {
        oled_Write_Cmd( oled_init_cmds[i] );
    }

    for ( uint8_t page = 0xB0; page <= 0xB7; page++ )
    {
        oled_Write_Cmd(page);
        for ( uint8_t seg = 0; seg < 128; seg++)
        {
            oled_Write_Cmd(0x00 | (seg & 0x0F));
            oled_Write_Cmd(0x10 | (seg >> 4 & 0x0F));
            oled_Write_Data(0x00);
        }
    }
}

void myDAC_Init( void )
{
    /* Enable clock for GPIOA peripheral */
    RCC->AHBENR |= RCC_AHBENR_GPIOAEN;
    GPIOA->MODER &= ~GPIO_MODER_MODER4;
    /* Set PA4 to Analog mode (11) */
    GPIOA->MODER |= (GPIO_MODER_MODER4_0 | GPIO_MODER_MODER4_1);
    /* Ensure no pull-up/pull-down for PA4 */
    GPIOA->PUPDR &= ~GPIO_PUPDR_PUPDR4;

    RCC->APB1ENR |= RCC_APB1ENR_DACEN;
    DAC->CR |= DAC_CR_EN1;
}

void dac_Set_12Bit( uint16_t val )
{
    if (val > 4095U)
    {
        val = 4095U;
    }
    DAC->DHR12R1 = val;
}

void myADC_Init( void )
{
    /* Enable clock for ADC registers */
    RCC->APB2ENR |= RCC_APB2ENR_ADCEN;

    /* Enable asynchronous clock for ADC */
    ADC1->CFGR2 &= ~(ADC_CFGR2_CKMODE);
    RCC->CR2 |= RCC_CR2_HSI14ON;
    while ((RCC->CR2 & RCC_CR2_HSI14RDY) == 0);

    myADC_Disable();
    myADC_Calibrate();

    /* Configuration */
    ADC1->CFGR1 &= ~(ADC_CFGR1_RES);
    ADC1->CFGR1 &= ~(ADC_CFGR1_ALIGN);
    ADC1->CFGR1 |= ADC_CFGR1_OVRMOD;
    ADC1->CFGR1 |= ADC_CFGR1_CONT;
    ADC1->CHSELR = ADC_CHSELR_CHSEL1;
    ADC1->SMPR |= ADC_SMPR_SMP;

    myADC_Enable();
    ADC1->CR |= ADC_CR_ADSTART;
}

void myADC_Disable( void )
{
    if((ADC1->CR & ADC_CR_ADEN)!= 0)
    {
        if ((ADC1->CR & ADC_CR_ADSTART) != 0)
        {
            ADC1->CR |= ADC_CR_ADSTP;
            while ((ADC1->CR & ADC_CR_ADSTP) !=0);
        }

        ADC1->CR |= ADC_CR_ADDIS;
        while((ADC1->CR & ADC_CR_ADEN) != 0);
    }
}

void myADC_Calibrate( void )
{
    if ((ADC1->CR & ADC_CR_ADEN) != 0)
    {
        myADC_Disable();
    }

    ADC1->CR |= ADC_CR_ADCAL;
    while((ADC1->CR & ADC_CR_ADCAL) != 0);

    CalibrationFactor = (ADC1->DR & 0x7F);
}

void myADC_Enable( void )
{
    ADC1->CR |= ADC_CR_ADEN;
    while((ADC1->ISR & ADC_ISR_ADRDY) == 0);
}

uint16_t myADC_Read(void)
{
    while((ADC1->ISR & ADC_ISR_EOC) == 0);
    return(uint16_t)(ADC1->DR & 0x0FFF);
}

#pragma GCC diagnostic pop
