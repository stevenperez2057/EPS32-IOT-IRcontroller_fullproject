#include "dht.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void)
{
    // Give the sensor time to settle after power-up.
    vTaskDelay(pdMS_TO_TICKS(2000));

    while (1) {
        float humidity;
        float temperature;
        esp_err_t result = dht_read_float_data(
            DHT_TYPE_AM2301, GPIO_NUM_27, &humidity, &temperature);

        if (result == ESP_OK) {
            ESP_LOGI("AM2302", "Temperature %.1f C, humidity %.1f%%",
                     temperature, humidity);
        } else {
            ESP_LOGW("AM2302", "Read failed: %s", esp_err_to_name(result));
        }

        vTaskDelay(pdMS_TO_TICKS(2500));
    }
}


PS D:\smartHomeDevice(Iot)\esp32_firmware> idf.py build

Executing action: all (aliases: build)
Running ninja in directory
D:\smartHomeDevice(Iot)\esp32_firmware\build

[1/5] Building C object
main/CMakeFiles/__idf_main.dir/main.c.obj

[2/5] Linking C static library
esp-idf/main/libmain.a

[3/5] Generating esp-idf/esp_system/ld/
memory.ld

[4/5] Linking CXX executable
esp32_firmware.elf

[5/5] Generating binary image
esp32_firmware.bin

Project build complete.

Project build complete. To flash, run:
idf.py flash

or
idf.py -p PORT flash