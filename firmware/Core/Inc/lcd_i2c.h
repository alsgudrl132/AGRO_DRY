#ifndef LCD_I2C_H
#define LCD_I2C_H

#include "stm32f4xx_hal.h"

void LCD_Init(I2C_HandleTypeDef *hi2c, uint8_t addr, uint8_t cols, uint8_t rows);
void LCD_Clear(void);
void LCD_SetCursor(uint8_t col, uint8_t row);
void LCD_PrintStr(const char *str);
void LCD_PrintChar(char c);
void LCD_Backlight(uint8_t on);

#endif
