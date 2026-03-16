/* DHT22 bit-bang driver for STM32 HAL
 * TIM2를 μs 타이머로 사용 (1 tick = 1μs, Prescaler=99 @ 100MHz)
 * PA1에 내부 풀업 사용 (pin_input에서 GPIO_PULLUP 설정)
 */

#include "dht22.h"

static TIM_HandleTypeDef *_htim;

/* ── μs 딜레이 ── */
static void delay_us(uint32_t us)
{
    __HAL_TIM_SET_COUNTER(_htim, 0);
    while (__HAL_TIM_GET_COUNTER(_htim) < us);
}

/* ── μs 타임아웃 대기: 조건이 참인 동안 대기, timeout_us 초과 시 1 반환 ── */
static uint8_t wait_while(DHT22_t *d, GPIO_PinState state, uint32_t timeout_us)
{
    __HAL_TIM_SET_COUNTER(_htim, 0);
    while (HAL_GPIO_ReadPin(d->port, d->pin) == state)
    {
        if (__HAL_TIM_GET_COUNTER(_htim) >= timeout_us)
            return 1; /* timeout */
    }
    return 0; /* ok */
}

/* ── 핀 출력 모드 ── */
static void pin_output(DHT22_t *d)
{
    GPIO_InitTypeDef g = {0};
    g.Pin   = d->pin;
    g.Mode  = GPIO_MODE_OUTPUT_PP;
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(d->port, &g);
}

/* ── 핀 입력 모드 (내부 풀업) ── */
static void pin_input(DHT22_t *d)
{
    GPIO_InitTypeDef g = {0};
    g.Pin  = d->pin;
    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(d->port, &g);
}

/* ── 공개 API ── */
void DHT22_Init(DHT22_t *d, GPIO_TypeDef *port, uint16_t pin, TIM_HandleTypeDef *htim)
{
    d->port        = port;
    d->pin         = pin;
    d->htim        = htim;
    d->temperature = 0.0f;
    d->humidity    = 0.0f;
    _htim          = htim;
    pin_input(d);
}

DHT22_Status_t DHT22_Read(DHT22_t *d)
{
    uint8_t data[5] = {0};

    /* 1. 시작 신호: 1ms LOW → 20μs HIGH (DHT22: 최소 1ms 필요) */
    pin_output(d);
    HAL_GPIO_WritePin(d->port, d->pin, GPIO_PIN_RESET);
    HAL_Delay(1);
    HAL_GPIO_WritePin(d->port, d->pin, GPIO_PIN_SET);
    delay_us(20);
    pin_input(d);

    /* 2. DHT22 응답: HIGH → LOW (최대 40μs 대기) */
    if (wait_while(d, GPIO_PIN_SET, 40))  return DHT22_ERR_TIMEOUT;

    /* 3. DHT22 응답: LOW 80μs */
    if (wait_while(d, GPIO_PIN_RESET, 90)) return DHT22_ERR_TIMEOUT;

    /* 4. DHT22 응답: HIGH 80μs */
    if (wait_while(d, GPIO_PIN_SET, 90))  return DHT22_ERR_TIMEOUT;

    /* 5. 40비트 수신 */
    for (int i = 0; i < 40; i++)
    {
        /* 비트 시작: LOW 50μs 대기 */
        if (wait_while(d, GPIO_PIN_RESET, 60)) return DHT22_ERR_TIMEOUT;

        /* HIGH 폭으로 0/1 판별: 26~28μs = '0', 70μs = '1' → 40μs 기준 */
        delay_us(40);
        data[i / 8] <<= 1;
        if (HAL_GPIO_ReadPin(d->port, d->pin) == GPIO_PIN_SET)
        {
            data[i / 8] |= 1;
            if (wait_while(d, GPIO_PIN_SET, 80)) return DHT22_ERR_TIMEOUT;
        }
    }

    /* 6. 체크섬 검증 */
    if (data[4] != (uint8_t)(data[0] + data[1] + data[2] + data[3]))
        return DHT22_ERR_CHECKSUM;

    /* 7. 데이터 파싱 (DHT22: 16비트, ×10 스케일)
     *   습도: data[0]<<8 | data[1]  → /10.0
     *   온도: data[2]<<8 | data[3]  → /10.0, data[2] bit7=1 이면 음수 */
    d->humidity = (float)((data[0] << 8) | data[1]) / 10.0f;

    uint16_t raw_temp = ((data[2] & 0x7F) << 8) | data[3];
    d->temperature = (float)raw_temp / 10.0f;
    if (data[2] & 0x80)
        d->temperature = -d->temperature;

    return DHT22_OK;
}
