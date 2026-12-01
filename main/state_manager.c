#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_system.h"
#include "rom/ets_sys.h"
#include "esp_log.h"
#include "led_strip.h"
#include "state_manager_int.h"
#include "state_manager.h"

#define TAG "state_manager"

// Set the status LED to the given colour at STATE_LED_BRIGHTNESS_PCT.
// Identical colours are skipped so status bookkeeping that does not change
// what is visible does not touch the RMT peripheral.
static void state_led_set(state_manager_driver_t* driver, uint8_t red, uint8_t green, uint8_t blue)
{
    red = (uint32_t)red * STATE_LED_BRIGHTNESS_PCT / 100;
    green = (uint32_t)green * STATE_LED_BRIGHTNESS_PCT / 100;
    blue = (uint32_t)blue * STATE_LED_BRIGHTNESS_PCT / 100;

    if (red == driver->led_red && green == driver->led_green && blue == driver->led_blue)
    {
        return;
    }

    driver->led_red = red;
    driver->led_green = green;
    driver->led_blue = blue;

    ESP_LOGI(TAG, "led r: %u g: %u b: %u", red, green, blue);

    ESP_ERROR_CHECK(driver->led_strip->set_pixel(driver->led_strip, 0, red, green, blue));
    ESP_ERROR_CHECK(driver->led_strip->refresh(driver->led_strip, 100));
}

esp_err_t state_manager_init(state_manager_handle_t* sm_handle)
{
    *sm_handle = NULL;

    state_manager_driver_t* driver = (state_manager_driver_t*)malloc(sizeof(state_manager_driver_t));
    memset(driver, 0, sizeof(state_manager_driver_t));

    portMUX_INITIALIZE(&driver->mux);

    driver->led_strip = led_strip_init(STATE_LED_CHANNEL, STATE_LED_GPIO, 1);
    ets_delay_us(5000);

    // Power-on self test: sweep the status LED through red/green/blue/white
    // so the user can confirm at a glance that the board booted and the LED
    // works.
    {
        typedef struct { uint8_t r, g, b; } color_t;
        const color_t sweep[] = {
            { 255, 0, 0 },
            { 0, 255, 0 },
            { 0, 0, 255 },
            { 255, 255, 255 },
        };
        for (int i = 0; i < 4; i++)
        {
            state_led_set(driver, sweep[i].r, sweep[i].g, sweep[i].b);
            vTaskDelay(400 / portTICK_PERIOD_MS);
        }
        state_led_set(driver, 0, 0, 0);
    }

    *sm_handle = driver;

    return ESP_OK;
}

esp_err_t state_manager_set_component_state(state_manager_handle_t* sm_handle, uint8_t component, bool state)
{
    state_manager_driver_t* driver = (state_manager_driver_t*)sm_handle;

    uint8_t old_state;
    uint8_t new_state;

    portENTER_CRITICAL(&driver->mux);
    old_state = driver->state;
    if (state)
    {
        driver->state |= component;
    }
    else
    {
        driver->state &= ~component;
    }
    new_state = driver->state;
    portEXIT_CRITICAL(&driver->mux);

    if (old_state != new_state)
    {
        // Normal-operation status (S4/HR/ANT) is tracked but deliberately
        // not shown: the LED stays dark while the bridge is working, so a
        // lit LED always means boot self-test or a fault (e.g. low strap
        // battery).  Only the alert channel is rendered.
        bool alert = (new_state & STATE_MANAGER_COMPONENT_ALERT) != 0;

        state_led_set(driver, 0, 0, alert ? 255 : 0);
    }

    return ESP_OK;
}