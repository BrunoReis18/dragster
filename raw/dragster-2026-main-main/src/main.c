/**
 * Dragster 25
 * Dragster Code for FNR25
 * David Carvalho - 2025
 */

#include "pico/stdlib.h"
#include "PicoHM01B0.h"
#include "dragster_bno055.h"
#include "telemetry_stream.h"
#include "dragster.h"
#include <stdio.h>

#include "hardware/clocks.h"
#include "hardware/vreg.h"

#include "pico/cyw43_arch.h"
#include "lwip/netif.h"
#include "tune_params.h"
#include "tune_server.h"
#include "ota_server.h"

#define MHZ 1000000                     // 1,000,000 microseconds per second
#define WIFI_DEBUG 1                    // Set to 1 to enable debug messages

PicoHM01B0 camera;

uint8_t frame[324][324] __attribute__((aligned(4)));

void camera_init(void)
{
    // set up the initial configuration: pin numbers, orientation
    PicoHM01B0_config config;
    memset(&config, 0, sizeof(config));
    config.i2c_dat_gpio = HM01B0_SDA_PIN;
    config.i2c_clk_gpio = HM01B0_SCL_PIN;
    config.vsync_gpio   = HM01B0_vsync_pin;
    config.d0_gpio      = HM01B0_d0_pin;
    config.pclk_gpio    = HM01B0_pclk_pin;
    config.mclk_gpio    = -1;
    config.mclk_freq    = 24000000;
    config.bus_4bit     = true;
    config.flip_vertical   = false;
    config.flip_horizontal = false;

    // Initialize the camera
    if (!PicoHM01B0_begin(&camera, &config)) {
        while (true) {
            printf("[camera] ERROR: PicoHM01B0_begin failed (check I2C pins %d/%d and power)\n",
                   HM01B0_SDA_PIN, HM01B0_SCL_PIN);
            sleep_ms(1000);
        }
    }

    PicoHM01B0_set_auto_exposure(&camera);

    // Start streaming at 60 Hz, QVGA binning
    PicoHM01B0_start_streaming(&camera, 162, true, true);
    //PicoHM01B0_start_streaming_resolution(&camera, 0xd7, 0x80, false, false);

}

int main() {

    //Initialise IO as we are using printf for debug
    stdio_init_all();

    vreg_set_voltage(11);
    sleep_ms(1000);
    set_sys_clock_khz(SYS_CLK_KHZ, true);
    stdio_init_all();

    // Give USB CDC host time to reconnect after clock change
    sleep_ms(2000);

    printf("\n\n==== DRAGSTER25 boot ====\n");
    printf("sys_clk = %u kHz\n", SYS_CLK_KHZ);
    printf("wifi_debug = %d\n", WIFI_DEBUG);

    printf("[camera] init...\n");
    camera_init();
    printf("[camera] ok (%dx%d)\n", HM01B0_WIDTH, HM01B0_HEIGHT);

    printf("[imu] bno055 init...\n");
    i2c_bno055_init();
    printf("[imu] bno055 init returned\n");

    if(WIFI_DEBUG) {
        printf("[wifi] connecting to %s ...\n", WIFI_SSID);
        if (telemetry_stream_start(WIFI_SSID, WIFI_PASSWORD, 1234) == 0) {
            const ip4_addr_t *ip = netif_ip4_addr(netif_default);
            printf("[wifi] IP: %s\n", ip4addr_ntoa(ip));
            printf("[wifi] camera stream listening on core1\n");

            printf("[tune] params init...\n");
            tune_params_init();
            printf("[tune] server init...\n");
            if (tune_server_init() == 0) {
                printf("[tune] server listening on port 4244\n");
            } else {
                printf("[tune] server init FAILED\n");
            }

            printf("[ota] server init...\n");
            if (ota_server_init() == 0) {
                printf("[ota] server listening on port 4243\n");
            } else {
                printf("[ota] server init FAILED\n");
            }

            // Mark this boot as good so the bootloader doesn't roll back.
            ota_confirm_boot();
        } else {
            printf("[wifi] telemetry_stream_start failed\n");
        }
    } else {
        printf("[wifi] disabled (WIFI_DEBUG=0)\n");
    }

    printf("==== boot complete, entering main loop ====\n");

    uint32_t tick = 0;
    while (true) {
        printf("[alive] tick=%u t=%llu us\n", tick++, time_us_64());
        sleep_ms(1000);
    }
    return 0;
}