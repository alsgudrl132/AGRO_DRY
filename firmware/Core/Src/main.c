/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : 농산물 건조기 메인
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c.h"
#include "iwdg.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "dht22.h"
#include "lcd_i2c.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define SET_TEMP_DEFAULT   20.0f
#define SET_TEMP_MIN       10.0f
#define SET_TEMP_MAX       70.0f
#define HYSTERESIS          1.0f
#define DEBOUNCE_MS        200UL
#define SENSOR_MS         2000UL
#define SAVE_DELAY_MS     3000UL
#define TEMP_HARD_LIMIT    75.0f
#define MAX_CONSEC_ERRORS    5

#define SETTINGS_ADDR     0x08060000U
#define SETTINGS_SECTOR   FLASH_SECTOR_7
#define SETTINGS_MAGIC    0x44525901U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
DHT22_t  sensor;
float    setTemp     = SET_TEMP_DEFAULT;
uint8_t  heaterOn    = 0;
uint8_t  errCount    = 0;
uint8_t  faultLocked = 0;
uint8_t  needSave    = 0;
uint32_t lastBtnTime = 0;

uint8_t  rx_byte;
char     rx_buf[32];
uint8_t  rx_idx = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

static void relay_off(void)
{
    HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, GPIO_PIN_RESET);
    heaterOn = 0;
}

static void lcd_update(DHT22_t *s, float st, uint8_t heat)
{
    char buf[17];
    int t_i = (int)s->temperature;
    int t_d = (int)((s->temperature - (float)t_i) * 10.0f);
    if (t_d < 0) t_d = -t_d;

    LCD_SetCursor(0, 0);
    snprintf(buf, 17, "T:%2d.%dC S:%2dC  ", t_i, t_d, (int)st);
    LCD_PrintStr(buf);

    int h_i = (int)s->humidity;
    int h_d = (int)((s->humidity - (float)h_i) * 10.0f);

    LCD_SetCursor(0, 1);
    snprintf(buf, 17, "H:%2d.%d%% %s", h_i, h_d,
             heat ? "HEAT:ON " : "HEAT:OFF");
    LCD_PrintStr(buf);
}

static void lcd_fault(const char *line0, const char *line1)
{
    LCD_SetCursor(0, 0);
    LCD_PrintStr(line0);
    LCD_SetCursor(0, 1);
    LCD_PrintStr(line1);
}

static void flash_load(void)
{
    uint32_t magic = *(volatile uint32_t *)SETTINGS_ADDR;
    uint32_t raw   = *(volatile uint32_t *)(SETTINGS_ADDR + 4);
    float    saved;

    memcpy(&saved, &raw, sizeof(float));

    if (magic == SETTINGS_MAGIC && saved >= SET_TEMP_MIN && saved <= SET_TEMP_MAX)
        setTemp = saved;
}

static void flash_save(void)
{
    uint32_t raw;
    memcpy(&raw, &setTemp, sizeof(float));

    LCD_SetCursor(0, 0);
    LCD_PrintStr("   Saving...    ");
    LCD_SetCursor(0, 1);
    LCD_PrintStr("                ");

    FLASH_EraseInitTypeDef erase = {0};
    erase.TypeErase    = FLASH_TYPEERASE_SECTORS;
    erase.Sector       = SETTINGS_SECTOR;
    erase.NbSectors    = 1;
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3;

    uint32_t sectorErr = 0;

    HAL_IWDG_Refresh(&hiwdg);
    HAL_FLASH_Unlock();
    HAL_FLASHEx_Erase(&erase, &sectorErr);
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, SETTINGS_ADDR,     SETTINGS_MAGIC);
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, SETTINGS_ADDR + 4, raw);
    HAL_FLASH_Lock();
    HAL_IWDG_Refresh(&hiwdg);
}

/* USER CODE END 0 */

int main(void)
{
  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_IWDG_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();

  /* USER CODE BEGIN 2 */

  HAL_TIM_Base_Start(&htim2);
  relay_off();
  flash_load();

  DHT22_Init(&sensor, DHT11_PIN_GPIO_Port, DHT11_PIN_Pin, &htim2);

  LCD_Init(&hi2c1, 0x27, 16, 2);
  LCD_SetCursor(0, 0);
  LCD_PrintStr(" AGRO  DRYER  ");
  LCD_SetCursor(0, 1);
  LCD_PrintStr("  Starting...  ");
  HAL_Delay(2000);
  LCD_Clear();

  HAL_UART_Receive_IT(&huart1, &rx_byte, 1);

  char boot_msg[] = "STM32 Boot OK\r\n";
  HAL_UART_Transmit(&huart2, (uint8_t*)boot_msg, strlen(boot_msg), 100);

  /* USER CODE END 2 */

  /* USER CODE BEGIN WHILE */
  uint32_t lastSensor = 0;
  uint32_t lastBtnUp  = 0;
  uint32_t lastBtnDn  = 0;

  while (1)
  {
    uint32_t now = HAL_GetTick();

    HAL_IWDG_Refresh(&hiwdg);

    if (!faultLocked)
    {
        if (HAL_GPIO_ReadPin(BTN_UP_GPIO_Port, BTN_UP_Pin) == GPIO_PIN_RESET
            && (now - lastBtnUp) > DEBOUNCE_MS)
        {
            lastBtnUp = now;
            if (setTemp < SET_TEMP_MAX) setTemp += 1.0f;
            needSave    = 1;
            lastBtnTime = now;
            lcd_update(&sensor, setTemp, heaterOn);
        }

        if (HAL_GPIO_ReadPin(BTN_DN_GPIO_Port, BTN_DN_Pin) == GPIO_PIN_RESET
            && (now - lastBtnDn) > DEBOUNCE_MS)
        {
            lastBtnDn = now;
            if (setTemp > SET_TEMP_MIN) setTemp -= 1.0f;
            needSave    = 1;
            lastBtnTime = now;
            lcd_update(&sensor, setTemp, heaterOn);
        }

        if (needSave && (now - lastBtnTime) >= SAVE_DELAY_MS)
        {
            needSave = 0;
            flash_save();
            lcd_update(&sensor, setTemp, heaterOn);
        }
    }

    if ((now - lastSensor) >= SENSOR_MS)
    {
        lastSensor = now;

        if (faultLocked)
        {
            relay_off();
            continue;
        }

        DHT22_Status_t st = DHT22_Read(&sensor);

        if (st == DHT22_OK)
        {
            errCount = 0;

            if (sensor.temperature >= TEMP_HARD_LIMIT)
            {
                faultLocked = 1;
                relay_off();
                lcd_fault("!! OVERHEAT  !!", "POWER CYCLE REQ ");
                continue;
            }

            if (!heaterOn && sensor.temperature < (setTemp - HYSTERESIS))
            {
                heaterOn = 1;
                HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, GPIO_PIN_SET);
            }
            else if (heaterOn && sensor.temperature > (setTemp + HYSTERESIS))
            {
                relay_off();
            }

            lcd_update(&sensor, setTemp, heaterOn);

            int t_i = (int)sensor.temperature;
            int t_d = (int)((sensor.temperature - t_i) * 10);
            int h_i = (int)sensor.humidity;
            int h_d = (int)((sensor.humidity - h_i) * 10);

            char uart_buf[80];
            snprintf(uart_buf, sizeof(uart_buf),
                "{\"temp\":%d.%d,\"hum\":%d.%d,\"relay\":%d,\"setpoint\":%d}\n",
                t_i, t_d, h_i, h_d, heaterOn, (int)setTemp);
            HAL_UART_Transmit(&huart1, (uint8_t*)uart_buf, strlen(uart_buf), 100);
        }
        else
        {
            relay_off();
            errCount++;

            if (errCount >= MAX_CONSEC_ERRORS)
            {
                faultLocked = 1;
                lcd_fault("!! SENSOR FAIL !", "POWER CYCLE REQ ");
            }
            else
            {
                char buf[17];
                snprintf(buf, 17, "ERR %d/5 DHT22  ", errCount);
                lcd_fault(buf, "Check DHT22 wir.");
            }
        }
    }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI|RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_BYPASS;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 100;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) Error_Handler();

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK) Error_Handler();
}

/* USER CODE BEGIN 4 */

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        if (rx_byte == '\n')
        {
            rx_buf[rx_idx] = '\0';
            rx_idx = 0;

            // 디버그: 수신된 명령 USART2로 출력
            char dbg[48];
            snprintf(dbg, sizeof(dbg), "CMD: %s\r\n", rx_buf);
            HAL_UART_Transmit(&huart2, (uint8_t*)dbg, strlen(dbg), 100);

            if (strncmp(rx_buf, "SET:", 4) == 0)
            {
                int val = atoi(rx_buf + 4);
                if (val >= (int)SET_TEMP_MIN && val <= (int)SET_TEMP_MAX)
                {
                    setTemp     = (float)val;
                    needSave    = 1;
                    lastBtnTime = HAL_GetTick();

                    char dbg2[32];
                    snprintf(dbg2, sizeof(dbg2), "SET OK: %d\r\n", val);
                    HAL_UART_Transmit(&huart2, (uint8_t*)dbg2, strlen(dbg2), 100);
                }
            }
            else if (strcmp(rx_buf, "RELAY:1") == 0)
            {
                if (!faultLocked)
                {
                    heaterOn = 1;
                    HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, GPIO_PIN_SET);
                    char dbg2[] = "RELAY ON\r\n";
                    HAL_UART_Transmit(&huart2, (uint8_t*)dbg2, strlen(dbg2), 100);
                }
            }
            else if (strcmp(rx_buf, "RELAY:0") == 0)
            {
                relay_off();
                char dbg2[] = "RELAY OFF\r\n";
                HAL_UART_Transmit(&huart2, (uint8_t*)dbg2, strlen(dbg2), 100);
            }
        }
        else
        {
            if (rx_idx < sizeof(rx_buf) - 1)
                rx_buf[rx_idx++] = rx_byte;
        }

        HAL_UART_Receive_IT(&huart1, &rx_byte, 1);
    }
}

/* USER CODE END 4 */

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM1) HAL_IncTick();
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, GPIO_PIN_RESET);
  __disable_irq();
  while (1) {}
  /* USER CODE END Error_Handler_Debug */
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* USER CODE END 6 */
}
#endif
