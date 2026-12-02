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

// Sample pragmas to cope with warnings. Please note the related line at
// the end of this function, used to pop the compiler diagnostics status.

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wmissing-declarations"
#pragma GCC diagnostic ignored "-Wreturn-type"


volatile unsigned int Freq = 0;  // Measured Frequency value

volatile unsigned int Res = 0;   // Measured resistance value in ohm

volatile uint8_t CalibrationFactor; // Not displayed, but calibration factor for the ADC

volatile uint16_t edgeCount = 0; //If 0, first edge not detected, if 1, first edge detected

volatile uint16_t lastpress = 0;

volatile uint8_t activeChannel = 0;

/* Clock prescaler for TIM3 timer: This makes it so 1 = 1ms. 48Mhz cpu clock / 48 000 - 1 = 1,000 ticks per second (-1 for 0 indexing) */
#define myTIM3_PRESCALER ((uint16_t)47999)

/* Clock prescaler for TIM2 timer: no prescaling */
#define myTIM2_PRESCALER ((uint16_t)0x0000)

/* Clock prescaler for TIM6 timer: no prescaling */
#define myTIM6_PRESCALER ((uint16_t)47999)

/* Initial delay count for TIM3 timer, max value so delay is never bigger than overflow*/
#define myTIM3_PERIOD ((uint32_t)0xFFFFFFFF)

/* Maximum possible setting for overflow */
#define myTIM2_PERIOD ((uint32_t)0xFFFFFFFF)

/* Maximum possible setting for overflow */
#define myTIM6_PERIOD ((uint16_t)0xFFFF)

/* Max resistance of the potentiometer in ohm */
#define POT_MAX_OHMS ((uint32_t)5000)

/* ADC max resolution */
#define ADC_MAX_VALUE ((uint32_t)4095)

/* Display Functions */
void oled_Write(unsigned char);
void oled_Write_Cmd(unsigned char);
void oled_Write_Data(unsigned char);
void oled_config(void);
void refresh_OLED(void);
void delay(uint32_t);

/* GPIO & Timer Inits */
void myGPIOA_Init(void);
void myGPIOB_Init(void);

void myTIM2_Init(void);
void myTIM3_Init(void);
void myTIM6_Init(void);

/* DAC Functions */
void myDAC_Init(void);
void dac_Set_12Bit(uint16_t val);

/* ADC Functions */
void myADC_Init(void);
void myADC_Disable(void);
void myADC_Enable(void);
void myADC_Calibrate(void);
uint16_t myADC_Read(void);

/* EXTI Inits */
void myEXTI_Init(void);


SPI_HandleTypeDef SPI_Handle;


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
// Example: to display '4', retrieve 8 data bytes stored in Characters[52][X] row
//          (where X = 0, 1, ..., 7) and send them one by one to LED Display.
// Row number = character ASCII code (e.g., ASCII code of '4' is 0x34 = 52)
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
//
// Disable the PLL
//
    RCC->CR &= ~(RCC_CR_PLLON);
//
// Wait for the PLL to unlock
//
    while (( RCC->CR & RCC_CR_PLLRDY ) != 0 );
//
// Configure the PLL for a 48MHz system clock
//
    RCC->CFGR = 0x00280000;
//
// Enable the PLL
//
    RCC->CR |= RCC_CR_PLLON;
//
// Wait for the PLL to lock
//
    while (( RCC->CR & RCC_CR_PLLRDY ) != RCC_CR_PLLRDY );
//
// Switch the processor to the PLL clock source
//
    RCC->CFGR = ( RCC->CFGR & (~RCC_CFGR_SW_Msk)) | RCC_CFGR_SW_PLL;
//
// Update the system with the new clock frequency
//
    SystemCoreClockUpdate();
}



int main(int argc, char* argv[])
{
	SystemClock48MHz(); /* Speed up System Clock to 48Mhz */

    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGCOMPEN; /* Enable system config clock for EXTI */

	myTIM2_Init();  /* Initialize timer TIM2 */
	myTIM3_Init(); 	/* Initialize TIM3 */
    myTIM6_Init(); 	/* Initialize TIM6 */
	myGPIOA_Init(); /* Initialize GPIOA */
	myGPIOB_Init(); /* Initialize GPIOB */
	oled_config();	/* Initialize OLED Configurations */

	myDAC_Init();	/* Initialize DAC */
	myADC_Init();	/* ADC */
	myEXTI_Init(); 	/* Initialize EXTI */

	// 4095 is max voltage so 3.3V
	dac_Set_12Bit(4095);


	while (1)
	{
        uint32_t ADC_val = myADC_Read();
		/* Convert latest 12-bit ADC reading (0..4095) to ohms (0..POT_MAX_OHMS) */
		Res =  (unsigned int)((ADC_val * POT_MAX_OHMS) / ADC_MAX_VALUE);
		dac_Set_12Bit(ADC_val);

		refresh_OLED(); /* Refresh Screen continuously */
	}
}


/** ------ Initialization Functions ------ **/
void myGPIOA_Init( void )
{
	/* Enable clock for GPIOA peripheral registers*/
	RCC->AHBENR |= RCC_AHBENR_GPIOAEN;

	/* Clear the MODER register for PA1 and set PA0 to input*/
	GPIOA->MODER &= ~(GPIO_MODER_MODER0 | GPIO_MODER_MODER1);

	/* Configure PA1 as analog (moder=11)*/
	GPIOA->MODER |= (GPIO_MODER_MODER1);

	/* Ensure push-pull mode selected for PA1 */
	GPIOA->OTYPER &= ~(GPIO_OTYPER_OT_1);

	/* Ensure no pull-up/pull-down for PA0 and PA1 */
	GPIOA->PUPDR &= ~(GPIO_PUPDR_PUPDR0 | GPIO_PUPDR_PUPDR1);

}

void myGPIOB_Init( void )
{
	/* Enable clock for GPIOB peripheral */
	RCC->AHBENR |= RCC_AHBENR_GPIOBEN;

	/* Clear all of the MODER registers*/
	GPIOB->MODER &= ~(GPIO_MODER_MODER2 | GPIO_MODER_MODER3 | GPIO_MODER_MODER8 | GPIO_MODER_MODER9 | GPIO_MODER_MODER11 | GPIO_MODER_MODER13 | GPIO_MODER_MODER15);

	/* Configure PB8, PB9 and PB11 as outputs & PB13 and PB15 as Alternate Functions and leave PB2 & PB3 as input*/
	GPIOB->MODER |= (GPIO_MODER_MODER8_0 | GPIO_MODER_MODER9_0 | GPIO_MODER_MODER11_0 | GPIO_MODER_MODER13_1 | GPIO_MODER_MODER15_1);

	/* Ensure push-pull mode selected for PB8, PB9, PB11, PB13 and PB15 */
	GPIOB->OTYPER &= ~(GPIO_OTYPER_OT_8 | GPIO_OTYPER_OT_9 | GPIO_OTYPER_OT_11 | GPIO_OTYPER_OT_13 | GPIO_OTYPER_OT_15);

	/* Setting high-speed mode for PB8, PB9, PB11, PB13 and PB15 : ie setting the speed register to 11*/
	GPIOB->OSPEEDR |= (GPIO_OSPEEDER_OSPEEDR8 | GPIO_OSPEEDER_OSPEEDR9 | GPIO_OSPEEDER_OSPEEDR11 | GPIO_OSPEEDER_OSPEEDR13 | GPIO_OSPEEDER_OSPEEDR15);

	/* Ensure no pull-up/pull-down for PB2, PB3, PB8, PB9, PB11, PB13 and PB15 */
	GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPDR2 | GPIO_PUPDR_PUPDR3 | GPIO_PUPDR_PUPDR8 | GPIO_PUPDR_PUPDR9 | GPIO_PUPDR_PUPDR11 | GPIO_PUPDR_PUPDR13 | GPIO_PUPDR_PUPDR15);

	//Pins 8-15 use the high register (AFR[1]), then it is set to 0, the basic value
	GPIOB->AFR[1] &= ~(GPIO_AFRH_AFSEL13);
	GPIOB->AFR[1] &= ~(GPIO_AFRH_AFSEL15);
}



void myTIM2_Init()

{

	/* Enable clock for TIM2 peripheral */
	RCC->APB1ENR |= RCC_APB1ENR_TIM2EN; //turns the clock on for the timer2

	/* Configure TIM2: buffer auto-reload, count up, stop on overflow,
	* enable update events, interrupt on overflow only */

	TIM2->CR1 = ((uint16_t)0x008C); //overwrites the whole register to a specific tim2 configuration
	//buffer auto-reload: enabled preload, meaning changes to the reload register will be buffered and transferred only at the next update
	//count up: Counts up
	//stop on overflow: Counter automatically stops, and then cleanrs the CEN Bit. (turns the counter off)
	//enable update events: Overflow will cause update event
	//interrupt on overflow only: When update occurs, and it was caused by overflow, send interrupt request

	/* Set clock prescaler value */
	TIM2->PSC = myTIM2_PRESCALER; //doesnt actually do anything in this code. Out prescale value is 0. But would be used to change counter frequency

	/* Set auto-reloaded delay */
	TIM2->ARR = myTIM2_PERIOD; //The max value tim2 counts upto before throwing an interrupt

	/* Update timer registers */
	TIM2->EGR = ((uint16_t)0x0001); //forces an update, ie will make the pre-loaded settings apply now, not after first update.

	/* Assign TIM2 interrupt priority = 0 in NVIC */
	NVIC_SetPriority(TIM2_IRQn, 0); //sets the highest priority for the tim2 overflow interrupt

	/* Enable TIM2 interrupts in NVIC */
	NVIC_EnableIRQ(TIM2_IRQn); //allow the cpu to actually see the tim2 overflow interrupt

	/* Enable update interrupt generation */
	TIM2->DIER |= TIM_DIER_UIE; //allows a signal from the peripheral to be sent to the NVIC
}

void myTIM3_Init( void )
{
	/* Enable clock for TIM3 peripheral */
	RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;

	/* Configure TIM3: buffer auto-reload, count up, stop on overflow, enable update events, no interrupts */
	TIM3->CR1 = ((uint16_t)0x008C);

	/* Set clock pre-scaler value (this is to make 1 clock = 1ms) */
	TIM3->PSC = myTIM3_PRESCALER;

	/* Set auto-reloaded delay (Set to max possible value so we wont reload before delay)*/
	TIM3->ARR = myTIM3_PERIOD;

	/* Update timer registers */
	TIM3->EGR = ((uint16_t)0x0001);
}

void myTIM6_Init( void )
{
	/* Enable clock for TIM6 peripheral */
	RCC->APB1ENR |= RCC_APB1ENR_TIM6EN;

	/* Configure TIM6: buffer auto-reload, count up, no stop on overflow, enable update events, no interrupts */
	TIM6->CR1 = TIM_CR1_CEN;

	/* Set clock pre-scaler value (this is to make 1 clock = 1ms) */
	TIM6->PSC = myTIM6_PRESCALER;

	/* Set auto-reloaded delay (Set to max possible value so we wont reload before delay)*/
	TIM6->ARR = myTIM6_PERIOD;

	/* Update timer registers */
	TIM6->EGR = ((uint16_t)0x0001);
}

void myEXTI_Init()
{
	/* Map EXTI0 line to PA0, EXTI2 line to PB2, EXTI3 line to PB3 */
	SYSCFG->EXTICR[0] = (SYSCFG_EXTICR1_EXTI0_PA | SYSCFG_EXTICR1_EXTI2_PB | SYSCFG_EXTICR1_EXTI3_PB);

	/* EXTI2 line interrupts: set rising-edge trigger */
	EXTI->RTSR |= (EXTI_RTSR_TR0 | EXTI_RTSR_TR2 | EXTI_RTSR_TR3);

	/* Unmask EXTI0 (button) and EXTI2 (PB2) initially; keep EXTI3 (PB3) masked. Basically blocking PB3 from going into NVIC */
	EXTI->IMR |= (EXTI_IMR_MR0 | EXTI_IMR_MR2);
	EXTI->IMR &= ~(EXTI_IMR_MR3);

	/* Assign EXTI0 interrupt priority = 1 in NVIC (note 0 and 1 are grouped, 2 and 3 are grouped, etc.) */
	NVIC_SetPriority(EXTI0_1_IRQn, 1);

    /* Assign EXTI2 interrupt priority = 0 in NVIC */
	NVIC_SetPriority(EXTI2_3_IRQn, 0);

    /* Enable EXTI0,1 interrupts in NVIC */
    NVIC_EnableIRQ(EXTI0_1_IRQn);

	/* Enable EXTI2,2 interrupts in NVIC */
	NVIC_EnableIRQ(EXTI2_3_IRQn);
}

void EXTI0_1_IRQHandler()
{
    /* Button Pressed */
	if ((EXTI->PR & EXTI_PR_PR0) != 0)
	{
        /* Current TIM6 value */
        uint16_t now = TIM6->CNT;

        /* De-bounce using TIM6 timer 20ms before next button press */
        if((uint16_t)(now - lastpress) >= 20){
            lastpress = now;

		/* Stop timer and reset edge measurement state */
			TIM2->CR1 &= ~TIM_CR1_CEN;
			TIM2->CNT  = 0;
			edgeCount  = 0;

			if (activeChannel == 0)
			{
				activeChannel = 1;
				EXTI->IMR &= ~EXTI_IMR_MR2; /* Mask PB2 ie dont allow it to get to NVIC (oscilliscope reading)*/
				EXTI->PR = EXTI_PR_PR3;		/* Clear pending flag for PB3 */
				EXTI->IMR |= EXTI_IMR_MR3;  /* Unmask PB3 */
			}
			else
			{
				activeChannel = 0;
				EXTI->IMR &= ~EXTI_IMR_MR3; /* Mask PB3 ie dont allow it to get to NVIC (555 timer reading)*/
				EXTI->PR = EXTI_PR_PR2;		/* Clear pending flag for PB2 */
				EXTI->IMR |= EXTI_IMR_MR2;  /* Unmask PB2 */
			}
        }
    }
	/* Clear EXTI0 pending flag by writing 1 directly */
	EXTI->PR = EXTI_PR_PR0;
}


void EXTI2_3_IRQHandler()
{
	float edgeClock = 0; //

	/* Check if EXTI2 or EXTI3 interrupt pending flag is indeed set */
	if ((EXTI->PR & (EXTI_PR_PR2 | EXTI_PR_PR3)) != 0)
	{
		/* First Clock Edge */
		if (edgeCount == 0) {

            TIM2->CNT &= ~TIM_CNT_CNT; //make sure all bits are 0
            TIM2->CR1 |= TIM_CR1_CEN; //start the timer
            edgeCount = 1; //we have hit the first edge
	    }

		/* Second Clock Edge */
        else{

            TIM2->CR1 &= ~(TIM_CR1_CEN); //disable/stop the timer
            edgeClock = TIM2->CNT; //move the count to a local variable
            Freq = SystemCoreClock / edgeClock; //calculating frequency of the measured time if s = 1/f, ie total ticks per second / ticks counted
            edgeCount = 0;
        }
	}

	// Clear EXTI2 interrupt pending flag (EXTI->PR) by writing 1
	EXTI->PR = (EXTI_PR_PR2 | EXTI_PR_PR3);
}

void TIM2_IRQHandler()
{
    /* Check if update interrupt flag is indeed set */
    if ((TIM2->SR & TIM_SR_UIF) != 0) //has tim2 generated an interrupt request and was it overflow
    {
        trace_printf("\n*** Overflow! ***\n");
        /* Clear update interrupt flag */
        TIM2->SR &= ~TIM_SR_UIF; //clears the tim 2 status register. Basically just writes 0 to only the first bit

        /* Restart stopped timer */
        TIM2->CR1 |= TIM_CR1_CEN; //re-enable the timer
    }
}

void delay(uint32_t delayMS)
{
	/* Stop timer */
	TIM3->CR1 &= ~(TIM_CR1_CEN);

	/* Reset timer count to 0 */
	TIM3 -> CNT = 0;

	/* Start counting timer pulses (1ms increments) */
	TIM3->CR1 |= TIM_CR1_CEN;

	/*Wait until delay is reached*/
	while(TIM3->CNT<delayMS);

	/* Stop timer*/
	TIM3->CR1 &= ~(TIM_CR1_CEN);
}



//
// Display Functions
//

void refresh_OLED( void )
{
    // Buffer size = at most 16 characters per PAGE + terminating '\0'
    unsigned char Buffer[17];

    /* Put the character ASCII codes for the LED Display into the Buffer */
    snprintf( Buffer, sizeof( Buffer ), "Values:");

    /* Select page 0 (ie display row 0)*/
    oled_Write_Cmd(0xB0);

    /* Select starting SEG (column) */
    int current_col = 5;

    /* Look through the buffer until we hit the \0 */
    for( int i=0; Buffer[i] != '\0'; i++)
    {
    	/* Pull the int value of the character in ASCII form */
        unsigned int c = Buffer[i];

        /* Draw the character on the LCD display */
        for ( int col = 0; col < 8; col++)
        {
            	oled_Write_Cmd(0x00 | (current_col & 0x0F));
            	oled_Write_Cmd(0x10 | (current_col >> 4 & 0x0F));
            	oled_Write_Data(Characters[c][col]);
            	current_col++;
        }
    }

    if(activeChannel == 0){
    	snprintf( (char *)Buffer, sizeof( Buffer ), "Reading: Osc" );
    }
    else{
    	snprintf( (char *)Buffer, sizeof( Buffer ), "Reading: 555" );
    }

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


    snprintf( (char *)Buffer, sizeof( Buffer ), "R: %5u Ohms", Res );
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

    snprintf( (char*) Buffer, sizeof( Buffer ), "F: %5u Hz", Freq );
    oled_Write_Cmd(0xB4);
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
    /* Wait for ~100 ms (for example) to get ~10 frames/sec refresh rate */
    delay(100);
}


void oled_Write_Cmd( unsigned char cmd )
{

     /* make PB8 = CS# = 1 : CS# = Active low Chip Select, setting high makes this device disabled on the bus */
	GPIOB->BSRR = GPIO_BSRR_BS_8;

	/* make PB9 = D/C# = 0 : DS# = Active low Data/Command, tells peripheral if incoming stuff is command (0) or data (1) */
	GPIOB->BSRR = GPIO_BSRR_BR_9;

	/* make PB8 = CS# = 0: ie now active on bus */
	GPIOB->BSRR = GPIO_BSRR_BR_8;

	/* send the command info */
	oled_Write( cmd );

    /* make PB8 = CS# = 1 : Disable device on bus */
    GPIOB->BSRR = GPIO_BSRR_BS_8;
}


void oled_Write_Data( unsigned char data )
{
     /* make PB8 = CS# = 1 : CS# = Active low Chip Select, setting high makes this device disabled on the bus */
	GPIOB->BSRR = GPIO_BSRR_BS_8;

	/* make PB9 = D/C# = 1 : DS = Data/Command, tells peripheral if incoming stuff is command (0) or data (1) */
	GPIOB->BSRR = GPIO_BSRR_BS_9;

	/* make PB8 = CS# = 0 : ie now active on bus */
	GPIOB->BSRR = GPIO_BSRR_BR_8;

	/* send the data info */
	oled_Write( data );

    /* make PB8 = CS# = 1 : Disable device on bus*/
	GPIOB->BSRR = GPIO_BSRR_BS_8;
}



void oled_Write( unsigned char Value )
{
    /* Wait until SPI2 is ready for writing (TXE = 1 in SPI2_SR) */
	while((SPI2->SR & SPI_SR_TXE) == 0);

    /* Send one 8-bit character:
       - This function also sets BIDIOE = 1 in SPI2_CR1
    */
    HAL_SPI_Transmit( &SPI_Handle, &Value, 1, HAL_MAX_DELAY );

    /* Wait until transmission is complete (TXE = 1 in SPI2_SR) */
	while((SPI2->SR & SPI_SR_TXE) == 0);
}


void oled_config( void )
{
	/* Enable SPI2 clock in RCC - line below */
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


//
// Initialize the SPI interface
//
    HAL_SPI_Init( &SPI_Handle );


//
// Enable the SPI
//
    __HAL_SPI_ENABLE( &SPI_Handle );

    /* Reset LED Display (RES# = PB11): RES# = Active Low Reset, setting to 0 resets the display */
    GPIOB->BSRR = GPIO_BSRR_BR_11;

    /* Delay here to let the system fully reset */
    delay(10);

    /* Re-enable the system */
    GPIOB->BSRR = GPIO_BSRR_BS_11; // setting the BSRR to 1

    /* Delay to fully initialize after reset */
    delay(10);


//
// Send initialization commands to LED Display
//

    for ( unsigned int i = 0; i < sizeof( oled_init_cmds ); i++ )
    {
        oled_Write_Cmd( oled_init_cmds[i] );
    }


    /*
    for ( uint8_t page = 0xB0; page <= 0xB7; page++ )
    {
    	oled_Write_Cmd(page);
    }
    	for ( uint8_t Useg = 0x10; Useg <= 0x17; Useg++ )
    	{
    		oled_Write_Cmd(Useg);
    	}
    		for ( uint8_t Lseg = 0x00; Lseg <= 0x0F; Lseg++ )
    		{
    			oled_Write_Cmd(Lseg);
    			oled_Write_Data(0x00);
    		}
	*/

    /* Fill LED Display data memory (GDDRAM) with zeros: */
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

void myADC_Init( void ){
    /* Enable clock for ADC registers*/
	RCC->APB2ENR |= RCC_APB2ENR_ADCEN;

    /* Enable asynchronous clock for ADC */
	ADC1->CFGR2 &= ~(ADC_CFGR2_CKMODE);			// make the ADC use the oscillator
	RCC->CR2 |= RCC_CR2_HSI14ON;                // Turn on HSI14 oscillator
	while ((RCC->CR2 & RCC_CR2_HSI14RDY) == 0); // Wait until HSI14 is ready

    myADC_Disable();	//Configuration can only occur when the ADC is disabled first
    myADC_Calibrate();	//Run calibration

    /* Configuration */
    ADC1->CFGR1 &= ~(ADC_CFGR1_RES);    //setting the data resolution of ADC to 12 bits (max) by setting it to 00
    ADC1->CFGR1 &= ~(ADC_CFGR1_ALIGN);  //Right alignment (DAC later on expects a right aligned value, so kept it consistent)
    ADC1->CFGR1 |= ADC_CFGR1_OVRMOD;    //Contents are overwritten when an overrun is detected. We want the newest value to be held
    ADC1->CFGR1 |= ADC_CFGR1_CONT;      //Continuous conversion mode. Potentiometer's value should continuously be converted
    ADC1->CHSELR = ADC_CHSELR_CHSEL1;   //Select channel 1, PA1 is connected to channel 1
    ADC1->SMPR |= ADC_SMPR_SMP;         //Sampling time selection set to 239.5 ADC clock cycles. Want the longer sample rate to get more accurate measurements

    myADC_Enable();

    ADC1->CR |= ADC_CR_ADSTART; //Starts the conversion
}


void myADC_Disable( void ){
	/* Check if the ADC is not already disabled */
    if((ADC1->CR & ADC_CR_ADEN)!= 0){

    	/* 1. Check that ADSTART=0 in the ADC_CR register to ensure that no conversion is ongoing */
		if ((ADC1->CR & ADC_CR_ADSTART) != 0){         //if ADstart is not 0
			ADC1->CR |= ADC_CR_ADSTP;                  //Request a stop
			while ((ADC1->CR & ADC_CR_ADSTP) !=0);     //wait until hardware resets ADSTP automatically
		}

		/* 2. Set ADDIS=1 in the ADC_CR register. */
		ADC1->CR |= ADC_CR_ADDIS;

		/* 3. If required by the application, wait until ADEN=0 in the ADC_CR register, indicating that
			the ADC is fully disabled (ADDIS is automatically reset once ADEN=0). */
		while((ADC1->CR & ADC_CR_ADEN) != 0);
    }
}

void myADC_Calibrate( void ){ //this should probably just return the value
    /* 1. Ensure that ADEN=0. */
    if ((ADC1->CR & ADC_CR_ADEN) != 0) {
        myADC_Disable();
    }

    /* 2. Set ADCAL=1 */
    ADC1->CR |= ADC_CR_ADCAL;

    /* 3. Wait until ADCAL=0 */
    while((ADC1->CR & ADC_CR_ADCAL) != 0);

    /* 4. The calibration factor can be read from bits 6:0 of ADC_DR */
    CalibrationFactor = (ADC1->DR & 0x7F); //Do we even need to read this?

}

void myADC_Enable( void ){
    /* 1. Set ADEN=1 in the ADC_CR register */
    ADC1->CR |= ADC_CR_ADEN;

    /* 2. Wait until ADRDY=1 in the ADC_ISR register (ADRDY is set after the ADC startup
    * time). */
    while((ADC1->ISR & ADC_ISR_ADRDY) == 0);
}

uint16_t myADC_Read(void){
    while((ADC1->ISR & ADC_ISR_EOC) == 0);  //waiting for end of conversion flag (EOC) to be 1. ie finished conversion
    return(uint16_t)(ADC1->DR & 0x0FFF);	//read the value
}


#pragma GCC diagnostic pop
