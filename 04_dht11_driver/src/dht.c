#include "dht.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h" // esp_rom_delay_us

static struct {
    gpio_num_t gpio;
    uint64_t time;
    uint64_t buffer;
    dht_type_t type;
} dht_internal;

void dht_init(gpio_num_t gpio, dht_type_t type) {
    dht_internal.gpio = gpio;
    dht_internal.time = 0;
    dht_internal.buffer = 0;
    dht_internal.type = type;
    esp_timer_early_init(); 
}

dht_state_t dht_update(void) {
    uint8_t count = 0;
    uint64_t pulse_start;
    uint8_t checksum_calc;

    uint64_t now = esp_timer_get_time();
    uint64_t min_interval = (dht_internal.type == DHT11) ? 1000000 : 2000000;
    if (now - dht_internal.time < min_interval) {
        return DHT_NOT_READY;
    }

    dht_internal.buffer = 0;

    //inject pulse awal ke dht
    gpio_set_direction(dht_internal.gpio, GPIO_MODE_OUTPUT);
    gpio_set_level(dht_internal.gpio, 0);
    if (dht_internal.type == DHT11) {
        vTaskDelay(pdMS_TO_TICKS(20)); // 18 ms untuk dht11
    } else {
        esp_rom_delay_us(2000); // 2 ms untuk dht22
    }
    gpio_set_level(dht_internal.gpio, 1);
    esp_rom_delay_us(40); // high inject pulse
    gpio_set_direction(dht_internal.gpio, GPIO_MODE_INPUT);
    gpio_pullup_en(dht_internal.gpio);

    dht_internal.time = esp_timer_get_time();

    //response and data capture sensor
    while (count < 41) {
        // wait for low response
        uint64_t start_wait = esp_timer_get_time();
        while (!gpio_get_level(dht_internal.gpio)) {
            if (esp_timer_get_time() - start_wait > 12000) return DHT_TIMEOUT;
        }

        pulse_start = esp_timer_get_time();

        // wait for high response
        while (gpio_get_level(dht_internal.gpio)) { 
            if (esp_timer_get_time() - start_wait > 12000) return DHT_TIMEOUT;
        }

        // Catat bit (Data dikirim MSB first)
        if (count > 0) { 
            uint64_t pulse_len = esp_timer_get_time() - pulse_start;
            if (dht_internal.type == DHT22) {
                if (pulse_len > 60) dht_internal.buffer |= (1ULL << (40 - count));
            } else { // DHT11
                if (pulse_len > 40) dht_internal.buffer |= (1ULL << (40 - count));
            }
        }
        count++;
    }

    //checksum validation
    if (dht_internal.type == DHT22) {
        checksum_calc = 0;
        for (uint8_t i = 8; i < 40; i += 8) {
            checksum_calc += (dht_internal.buffer >> i) & 0xFF;
        }
    } else { 
        // revisi bit
        // Byte 1: Hum Int (bits 39-32)
        // Byte 2: Hum Dec (bits 31-24)
        // Byte 3: Temp Int (bits 23-16)
        // Byte 4: Temp Dec (bits 15-8)
        checksum_calc = ((dht_internal.buffer >> 32) & 0xFF) + 
                        ((dht_internal.buffer >> 24) & 0xFF) + 
                        ((dht_internal.buffer >> 16) & 0xFF) + 
                        ((dht_internal.buffer >> 8) & 0xFF);
    }

    //compare byte to validate checksum
    if (checksum_calc != (dht_internal.buffer & 0xFF)) {
        return DHT_CHECKSUM_FAIL;
    }

    dht_internal.time = esp_timer_get_time(); 
    return DHT_OK;
}

float dht_get_temperature(void) {
    if (dht_internal.type == DHT22) {
        // buffer to temperature
        if ((dht_internal.buffer >> 16) & 0x80)
            return ((dht_internal.buffer >> 8) & 0x7FFF) / -10.0;
        else
            return ((dht_internal.buffer >> 8) & 0x7FFF) / 10.0;
    } else { 
        return (float)((dht_internal.buffer >> 16) & 0xFF);
    }
}

float dht_get_humidity(void) {
    if (dht_internal.type == DHT22) {
        //buffer to humidity
        return ((dht_internal.buffer >> 24) & 0xFFFF) / 10.0;
    } else { 
        return (float)((dht_internal.buffer >> 32) & 0xFF);
    }
}