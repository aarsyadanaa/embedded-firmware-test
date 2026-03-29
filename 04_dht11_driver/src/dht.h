#pragma once
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    DHT_OK,
    DHT_TIMEOUT,
    DHT_CHECKSUM_FAIL,
    DHT_NOT_READY,
} dht_state_t;

typedef enum {
    DHT11 = 11,
    DHT22 = 22
} dht_type_t;

void dht_init(gpio_num_t gpio, dht_type_t type);
dht_state_t dht_update(void);
float dht_get_temperature(void);
float dht_get_humidity(void);

#ifdef __cplusplus
}
#endif