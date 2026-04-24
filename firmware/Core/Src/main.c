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
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define SET_TEMP_DEFAULT   40.0f   /* 초기 목표온도 (°C)                  */
#define SET_TEMP_MIN       30.0f   /* 설정 최저온도                        */
#define SET_TEMP_MAX       70.0f   /* 설정 최고온도                        */
#define HYSTERESIS          1.0f   /* 히스테리시스                          */
#define DEBOUNCE_MS        200UL   /* 버튼 디바운스 (ms)                   */
#define SENSOR_MS         2000UL   /* 센서 읽기 주기 (ms)                  */
#define SAVE_DELAY_MS     3000UL   /* 버튼 마지막 조작 후 저장 대기 (ms)   */
#define TEMP_HARD_LIMIT    75.0f   /* 소프트웨어 과열 보호 — 초과 시 영구 잠금 */
#define MAX_CONSEC_ERRORS    5     /* 연속 센서 오류 허용 횟수              */

/* 설정값 저장 플래시 주소 — 펌웨어와 겹치지 않는 마지막 섹터 (Sector 7, 128KB) */
#define SETTINGS_ADDR     0x08060000U
#define SETTINGS_SECTOR   FLASH_SECTOR_7
#define SETTINGS_MAGIC    0x44525901U  /* 'D','R','Y',0x01 — 유효 데이터 식별자 */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
DHT22_t  sensor;
float    setTemp     = SET_TEMP_DEFAULT;
uint8_t  heaterOn    = 0;
uint8_t  errCount    = 0;   /* 연속 센서 오류 카운터 */
uint8_t  faultLocked = 0;   /* 1 = 전원 재시작 전까지 릴레이 영구 잠금 */
uint8_t  needSave    = 0;   /* 버튼 조작 후 저장 대기 플래그 */
uint32_t lastBtnTime = 0;   /* 마지막 버튼 조작 시각 */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* ── 릴레이 강제 OFF + 상태 동기화 ── */
static void relay_off(void)
{
    HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, GPIO_PIN_RESET);
    heaterOn = 0;
}

/* ── LCD 정상 화면 갱신 ── */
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

/* ── LCD 오류 화면 ── */
static void lcd_fault(const char *line0, const char *line1)
{
    LCD_SetCursor(0, 0);
    LCD_PrintStr(line0);
    LCD_SetCursor(0, 1);
    LCD_PrintStr(line1);
}

/* ── 플래시에서 저장된 setTemp 읽기 ── */
static void flash_load(void)
{
    uint32_t magic = *(volatile uint32_t *)SETTINGS_ADDR;
    uint32_t raw   = *(volatile uint32_t *)(SETTINGS_ADDR + 4);
    float    saved;

    memcpy(&saved, &raw, sizeof(float));

    if (magic == SETTINGS_MAGIC && saved >= SET_TEMP_MIN && saved <= SET_TEMP_MAX)
        setTemp = saved;
    /* 저장값 없거나 범위 이상 → SET_TEMP_DEFAULT 유지 */
}

/* ── setTemp를 플래시에 저장 ── */
static void flash_save(void)
{
    uint32_t raw;
    memcpy(&raw, &setTemp, sizeof(float));

    /* 저장 중 화면 표시 */
    LCD_SetCursor(0, 0);
    LCD_PrintStr("   Saving...    ");
    LCD_SetCursor(0, 1);
    LCD_PrintStr("                ");

    FLASH_EraseInitTypeDef erase = {0};
    erase.TypeErase    = FLASH_TYPEERASE_SECTORS;
    erase.Sector       = SETTINGS_SECTOR;
    erase.NbSectors    = 1;
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3;  /* 2.7V~3.6V 동작 전압 */

    uint32_t sectorErr = 0;

    HAL_IWDG_Refresh(&hiwdg);   /* 이레이즈 전 와치독 리셋 (이레이즈 최대 1.6s) */
    HAL_FLASH_Unlock();
    HAL_FLASHEx_Erase(&erase, &sectorErr);
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, SETTINGS_ADDR,     SETTINGS_MAGIC);
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, SETTINGS_ADDR + 4, raw);
    HAL_FLASH_Lock();
    HAL_IWDG_Refresh(&hiwdg);   /* 이레이즈 후 와치독 리셋 */
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_IWDG_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */

  /* TIM2 시작 — DHT22 µs 타이밍 */
  HAL_TIM_Base_Start(&htim2);

  /* 부팅 시 릴레이 명시적 OFF */
  relay_off();

  /* 저장된 목표온도 불러오기 */
  flash_load();

  /* DHT22 초기화 */
  DHT22_Init(&sensor, DHT11_PIN_GPIO_Port, DHT11_PIN_Pin, &htim2);

  /* LCD 초기화 — 주소 안 맞으면 0x27 → 0x3F */
  LCD_Init(&hi2c1, 0x27, 16, 2);
  LCD_SetCursor(0, 0);
  LCD_PrintStr(" AGRO  DRYER  ");
  LCD_SetCursor(0, 1);
  LCD_PrintStr("  Starting...  ");
  HAL_Delay(2000);
  LCD_Clear();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  uint32_t lastSensor = 0;
  uint32_t lastBtnUp  = 0;
  uint32_t lastBtnDn  = 0;

  while (1)
  {
    uint32_t now = HAL_GetTick();

    /* 와치독 리셋 */
    HAL_IWDG_Refresh(&hiwdg);

    /* ── 버튼 (faultLocked 상태에서는 무시) ── */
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

        /* 버튼 마지막 조작 후 3초 경과 시 플래시 저장 */
        if (needSave && (now - lastBtnTime) >= SAVE_DELAY_MS)
        {
            needSave = 0;
            flash_save();
            lcd_update(&sensor, setTemp, heaterOn);  /* 저장 후 정상 화면 복구 */
        }
    }

    /* ── 센서 읽기 & 히터 제어 (2초 간격) ── */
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

            /* 과열 하드 리밋 */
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

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI|RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_BYPASS;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 100;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM1 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM1)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, GPIO_PIN_RESET);
  __disable_irq();
  while (1) {}
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
