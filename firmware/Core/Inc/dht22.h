#ifndef DHT22_H
#define DHT22_H

#include "stm32f4xx_hal.h"

typedef enum {
    DHT22_OK = 0,
    DHT22_ERR_TIMEOUT,
    DHT22_ERR_CHECKSUM
} DHT22_Status_t;

typedef struct {
    GPIO_TypeDef     *port;
    uint16_t          pin;
    TIM_HandleTypeDef *htim;
    float             temperature;
    float             humidity;
} DHT22_t;

void           DHT22_Init(DHT22_t *d, GPIO_TypeDef *port, uint16_t pin, TIM_HandleTypeDef *htim);
DHT22_Status_t DHT22_Read(DHT22_t *d);

#endif
