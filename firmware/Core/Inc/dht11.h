#ifndef DHT11_H
#define DHT11_H

#include "stm32f4xx_hal.h"

typedef enum {
    DHT11_OK = 0,
    DHT11_ERR_TIMEOUT,
    DHT11_ERR_CHECKSUM
} DHT11_Status_t;

typedef struct {
    GPIO_TypeDef     *port;
    uint16_t          pin;
    TIM_HandleTypeDef *htim;
    float             temperature;
    float             humidity;
} DHT11_t;

void           DHT11_Init(DHT11_t *d, GPIO_TypeDef *port, uint16_t pin, TIM_HandleTypeDef *htim);
DHT11_Status_t DHT11_Read(DHT11_t *d);

#endif
