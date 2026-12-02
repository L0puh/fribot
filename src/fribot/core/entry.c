#include "config.h"
#include "console.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "fribot.h"
#include "blink.h"
#include "imu.h"
#include "mpu6050.h"
#include "motors.h"
#include "cmd.h"
#include "context.h"
#include "sonar.h"
#include "wifi.h"
#include "rx.h"

#include <math.h>
#include <nvs_flash.h>
#include <stdint.h>
#include <esp_timer.h>
#include <string.h>


context_t ctx_g;

void dead_loop() {
   while(true) {}
}

esp_err_t setup(void)
{
   esp_err_t ret;

   blink_setup(BLINK_LED_PIN);
   blink_setup(BLINK_DEBUG);


   // nvs setup for wifi
   ret = nvs_flash_init();
   if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
   }
   ESP_ERROR_CHECK(ret);

   ESP_LOGI("entry", "nvs init ok");

   wifi_init_softap();
   udp_server_init();

   ret = imu_init(&ctx_g.imu_handle, imu_default_config());

   if (ret != ESP_OK){
      ESP_LOGE("entry", "imu failed to init: %s", esp_err_to_name(ret));
      blink_times(BLINK_DEBUG, 1000);
      dead_loop();
   }

   ret = imu_whoami_check(&ctx_g.imu_handle);
   ESP_ERROR_CHECK(ret);

   setup_motors(&ctx_g.motors[0], &ctx_g.motors[1]);
   xTaskCreate(heartbeat, "heartbeat", 2048, NULL, 1, NULL);

   // ret = sonar_init();
   //  ESP_ERROR_CHECK(ret);

   ret = balance_init(&ctx_g.balance);
   if (ret != ESP_OK)
   {
      ESP_LOGE("entry", "failed to init balance");
      blink_times(BLINK_DEBUG, 1000);
      dead_loop();
   }


   ESP_LOGI("entry", "SETUP OK!");
   return ret;
}


void loop(void)
{
   // esp_err_t ret;
   // imu_raw_data_t data;
   bool controller_connected = false;

#ifdef DEBUG_CONSOLE
   ret = setup_console(&dbg_do_toggle);
#else 
   xTaskCreate(rx_task, "rx task", 4096, NULL, 5, NULL);
#endif 
   // ESP_ERROR_CHECK(ret);
   ESP_LOGI("entry", "ready to start the loop");

   ctx_g.motors[0].enabled = false;
   ctx_g.motors[1].enabled = false;

   int64_t last_time = -1;
   while (true)
   {
      if (!controller_connected ){
         controller_connected = wifi_is_station_connected();
         ESP_LOGI("entry", "controller is %sconnected", controller_connected ? "": "dis");
      } else {
         ctx_g.raw_data.recv_accel = false, ctx_g.raw_data.recv_gyro = false;

         //ret = imu_read_raw_data(&ctx_g.imu_handle, &ctx_g.raw_data);
         //ESP_ERROR_CHECK(ret);


         ////TODO: handle imu balance 
         //data = ctx_g.raw_data;
         //if (data.recv_accel){
         //   printf("accel: x = %d, y = %d, z = %d\n", (int)data.accel.x, 
         //         (int)data.accel.y, (int)data.accel.z);

         //}
         //if (data.recv_gyro){
         //   printf("gyro: x = %d, y = %d, z = %d\n", (int)data.gyro.x, 
         //         (int)data.gyro.y, (int)data.gyro.z);
         //}

         // debug version for now

         // float distance = sonar_measure_cm();
         rx_data_t rx_data = rx_get_data();
         ESP_LOGI("entry", "reading rx data: %lld ms / %lld ms", rx_data.last_ms, last_time);

         if (last_time - rx_data.last_ms > 500) {
            motor_stop(&ctx_g.motors[0]);
            motor_stop(&ctx_g.motors[1]);
         } else {
            motor_forward(&ctx_g.motors[0], 150);
            motor_backward(&ctx_g.motors[1], 150);
         }
      }
      vTaskDelay(pdMS_TO_TICKS(100));
   }
}

void simulation_loop(void)
{
   ESP_LOGI("entry", "balance loop");

   imu_physical_t data;
   ESP_ERROR_CHECK(set_console_mode(CONSOLE_CALIBRATE_IMU));
   if (console_tcp_start() != ESP_OK)
   {
      ESP_LOGE("entry", "failed to start tcp console task!");
   }

   TickType_t last_wake = xTaskGetTickCount();

   int n = 0;
   while (true)
   {
      ctx_g.raw_data.recv_accel = false;
      ctx_g.raw_data.recv_gyro = false;

      if (ctx_g.balance.state.calibrating) 
      {
         stop_both_motors(ctx_g.motors, 2);
         vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(LOOP_MS));
         continue;
      }

      esp_err_t ret = imu_read_raw_data(&ctx_g.imu_handle, &ctx_g.raw_data);

      if (ret == ESP_OK && imu_to_physical(&ctx_g.imu_handle, &ctx_g.raw_data, &data)) {
         float u = balance_step(&ctx_g.balance, &data, DT);
         float duty = balance2duty(u, &ctx_g.balance);
         drive_both_motors(ctx_g.motors, 2, -duty);

         if (++n % 50 == 0) {
            printf("acc %.2f %.2f %.2f | gyro %.1f %.1f %.1f | u %.3f duty %.3f\n",
                  data.accel.x, data.accel.y, data.accel.z,
                  data.gyro.x, data.gyro.y, data.gyro.z, u, duty);
         }
      } else {
         stop_both_motors(ctx_g.motors, 2);
      }

      vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(LOOP_MS));
   }
}



void app_main(void) {
   setup();
#ifdef SIMULATION_MODE
   simulation_loop();
#else
   loop();
#endif 
}

