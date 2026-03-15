/* I2C LCD driver — HD44780 + PCF8574 I2C expander
 *
 * PCF8574 비트 맵핑 (아두이노 키트 표준):
 *   P7  P6  P5  P4  P3  P2  P1  P0
 *   D7  D6  D5  D4  BL  EN  RW  RS
 *
 * I2C 주소: 0x27 (A0~A2 모두 HIGH — 아두이노 키트 기본)
 *           0x3F (일부 중국산 모듈)
 */

#include "lcd_i2c.h"
#include <string.h>

/* PCF8574 비트 위치 */
#define RS  0x01
#define RW  0x02
#define EN  0x04
#define BL  0x08

static I2C_HandleTypeDef *_hi2c;
static uint8_t            _addr;
static uint8_t            _bl = BL;   /* 백라이트 기본 ON */

/* ── 저수준 I2C 쓰기 ────────────────────────────────────── */
static void i2c_write(uint8_t data)
{
    HAL_I2C_Master_Transmit(_hi2c, _addr << 1, &data, 1, 10);
}

/* ── EN 펄스 (4비트 라이트) ─────────────────────────────── */
static void pulse_en(uint8_t data)
{
    i2c_write(data | EN);
    HAL_Delay(1);
    i2c_write(data & ~EN);
    HAL_Delay(1);
}

/* ── 4비트 니블 전송 ────────────────────────────────────── */
static void send_nibble(uint8_t nibble, uint8_t flags)
{
    uint8_t hi = (nibble & 0xF0) | flags | _bl;
    pulse_en(hi);
}

/* ── 1바이트 전송 (cmd or data) ─────────────────────────── */
static void send_byte(uint8_t byte, uint8_t flags)
{
    send_nibble(byte & 0xF0, flags);
    send_nibble((byte << 4) & 0xF0, flags);
    HAL_Delay(2);
}

/* ── 커맨드 / 데이터 ────────────────────────────────────── */
static void lcd_cmd(uint8_t cmd)  { send_byte(cmd, 0);  }
static void lcd_data(uint8_t d)   { send_byte(d,   RS); }

/* ── 공개 API ───────────────────────────────────────────── */
void LCD_Init(I2C_HandleTypeDef *hi2c, uint8_t addr, uint8_t cols, uint8_t rows)
{
    (void)cols; (void)rows;
    _hi2c = hi2c;
    _addr = addr;

    HAL_Delay(50);

    /* 4비트 모드 초기화 시퀀스 (HD44780 데이터시트 Figure 24) */
    send_nibble(0x30, 0); HAL_Delay(5);
    send_nibble(0x30, 0); HAL_Delay(1);
    send_nibble(0x30, 0); HAL_Delay(1);
    send_nibble(0x20, 0); HAL_Delay(1);   /* 4비트 모드 전환 */

    lcd_cmd(0x28);   /* Function set: 4-bit, 2-line, 5x8 */
    lcd_cmd(0x0C);   /* Display ON, cursor OFF            */
    lcd_cmd(0x06);   /* Entry mode: increment, no shift   */
    lcd_cmd(0x01);   /* Clear display                     */
    HAL_Delay(2);
}

void LCD_Clear(void)
{
    lcd_cmd(0x01);
    HAL_Delay(2);
}

void LCD_SetCursor(uint8_t col, uint8_t row)
{
    static const uint8_t row_offsets[] = {0x00, 0x40, 0x14, 0x54};
    lcd_cmd(0x80 | (col + row_offsets[row & 0x03]));
}

void LCD_PrintChar(char c)
{
    lcd_data((uint8_t)c);
}

void LCD_PrintStr(const char *str)
{
    while (*str) lcd_data((uint8_t)*str++);
}

void LCD_Backlight(uint8_t on)
{
    _bl = on ? BL : 0;
    i2c_write(_bl);
}
