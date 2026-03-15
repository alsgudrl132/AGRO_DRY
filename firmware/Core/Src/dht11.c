/* DHT11 bit-bang driver for STM32 HAL
 * TIM2를 μs 타이머로 사용 (1 tick = 1μs, Prescaler=99 @ 100MHz)
 * PA1에 내부 풀업 사용 (pin_input에서 GPIO_PULLUP 설정)
 */

#include "dht11.h"

static TIM_HandleTypeDef *_htim;

/* ── μs 딜레이 ── */
static void delay_us(uint32_t us)
{
    __HAL_TIM_SET_COUNTER(_htim, 0);
    while (__HAL_TIM_GET_COUNTER(_htim) < us);
}

/* ── μs 타임아웃 대기: 조건이 참인 동안 대기, timeout_us 초과 시 1 반환 ── */
static uint8_t wait_while(DHT11_t *d, GPIO_PinState state, uint32_t timeout_us)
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
static void pin_output(DHT11_t *d)
{
    GPIO_InitTypeDef g = {0};
    g.Pin   = d->pin;
    g.Mode  = GPIO_MODE_OUTPUT_PP;
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(d->port, &g);
}

/* ── 핀 입력 모드 (내부 풀업) ── */
static void pin_input(DHT11_t *d)
{
    GPIO_InitTypeDef g = {0};
    g.Pin  = d->pin;
    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(d->port, &g);
}

/* ── 공개 API ── */
void DHT11_Init(DHT11_t *d, GPIO_TypeDef *port, uint16_t pin, TIM_HandleTypeDef *htim)
{
    d->port        = port;
    d->pin         = pin;
    d->htim        = htim;
    d->temperature = 0.0f;
    d->humidity    = 0.0f;
    _htim          = htim;
    pin_input(d);
}

DHT11_Status_t DHT11_Read(DHT11_t *d)
{
    uint8_t data[5] = {0};

    /* 1. 시작 신호: 18ms LOW → 20μs HIGH */
    pin_output(d);
    HAL_GPIO_WritePin(d->port, d->pin, GPIO_PIN_RESET);
    HAL_Delay(18);
    HAL_GPIO_WritePin(d->port, d->pin, GPIO_PIN_SET);
    delay_us(20);
    pin_input(d);

    /* 2. DHT11 응답: HIGH → LOW (최대 40μs 대기) */
    if (wait_while(d, GPIO_PIN_SET, 40))  return DHT11_ERR_TIMEOUT;

    /* 3. DHT11 응답: LOW 80μs */
    if (wait_while(d, GPIO_PIN_RESET, 90)) return DHT11_ERR_TIMEOUT;

    /* 4. DHT11 응답: HIGH 80μs */
    if (wait_while(d, GPIO_PIN_SET, 90))  return DHT11_ERR_TIMEOUT;

    /* 5. 40비트 수신 */
    for (int i = 0; i < 40; i++)
    {
        /* 비트 시작: LOW 50μs 대기 */
        if (wait_while(d, GPIO_PIN_RESET, 60)) return DHT11_ERR_TIMEOUT;

        /* HIGH 폭으로 0/1 판별: 28μs = '0', 70μs = '1' → 40μs 기준 */
        delay_us(40);
        data[i / 8] <<= 1;
        if (HAL_GPIO_ReadPin(d->port, d->pin) == GPIO_PIN_SET)
        {
            data[i / 8] |= 1;
            if (wait_while(d, GPIO_PIN_SET, 80)) return DHT11_ERR_TIMEOUT;
        }
    }

    /* 6. 체크섬 검증 */
    if (data[4] != (uint8_t)(data[0] + data[1] + data[2] + data[3]))
        return DHT11_ERR_CHECKSUM;

    d->humidity    = (float)data[0];
    d->temperature = (float)data[2];
    return DHT11_OK;
}
