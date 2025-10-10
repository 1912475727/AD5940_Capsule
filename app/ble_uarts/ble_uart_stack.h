// Standard C libraries
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
// Log functionality initialization
#include "nrf_log.h"
#include "nrf_log_ctrl.h"
#include "nrf_log_default_backends.h"
// Timer initialization
#include "app_timer.h"
#include "bsp_btn_ble.h"
// Power management initialization
#include "nrf_pwr_mgmt.h"
// SoftDevice handler configuration
#include "nrf_sdh.h"
#include "nrf_sdh_soc.h"
#include "nrf_sdh_ble.h"
// Queue Write handler initialization
#include "nrf_ble_qwr.h"
#include "nrf_ble_gatt.h"
// Connection parameters initialization
#include "ble_conn_params.h"
// Advertising functionality
#include "ble_advdata.h"
#include "ble_advertising.h"
#include "my_ble_uarts.h"
#include "nrf_delay.h"

#define DEVICE_NAME                     "BLE_UartApp"                      // Device name
#define UARTS_SERVICE_UUID_TYPE         BLE_UUID_TYPE_VENDOR_BEGIN         // Custom UUID for the UART service
#define MIN_CONN_INTERVAL               MSEC_TO_UNITS(100, UNIT_1_25_MS)   // Minimum connection interval (0.1 seconds)
#define MAX_CONN_INTERVAL               MSEC_TO_UNITS(200, UNIT_1_25_MS)   // Maximum connection interval (0.2 seconds)
#define SLAVE_LATENCY                   0                                  // Slave latency
#define CONN_SUP_TIMEOUT                MSEC_TO_UNITS(4000, UNIT_10_MS)    // Connection supervision timeout (4 seconds)
#define FIRST_CONN_PARAMS_UPDATE_DELAY  APP_TIMER_TICKS(5000)              // Time to first connection parameter update (5 seconds)
#define NEXT_CONN_PARAMS_UPDATE_DELAY   APP_TIMER_TICKS(30000)             // Time between connection parameter updates (30 seconds)
#define MAX_CONN_PARAMS_UPDATE_COUNT    3                                  // Maximum number of connection parameter update attempts

//#define APP_ADV_INTERVAL                320                                // Advertising interval (200ms)
//#define APP_ADV_DURATION                0                                  // Advertising duration (infinite)

#define APP_ADV_FAST_INT      MSEC_TO_UNITS(200,    UNIT_0_625_MS)   // 20 ms
#define APP_ADV_FAST_TO       20000                                // 2 s  (×10 ms)

#define APP_ADV_SLOW_INT      MSEC_TO_UNITS(2000, UNIT_0_625_MS)    // 2 s
#define APP_ADV_SLOW_TO       0                                   // 30 s (×10 ms)

#define APP_BLE_OBSERVER_PRIO           3               // BLE event observer priority
#define APP_BLE_CONN_CFG_TAG            1               // SoftDevice BLE configuration tag

#define UART_TX_BUF_SIZE 256       // UART TX buffer size
#define UART_RX_BUF_SIZE 256       // UART RX buffer size

// Define a constant for error checking (stack dump in case of errors)
#define DEAD_BEEF                       0xDEADBEEF     

void gap_params_init(void);
void gatt_init(void);
void services_init(void (*uarts_data_handler)(ble_uarts_evt_t *));
void conn_params_init(void);
void advertising_init(void);
void ble_stack_init(void);
void advertising_start(void);
void send_one_byte(uint8_t byte);
void sendOne32BArr(uint32_t* arr, uint16_t size);
void set_low_activity_mode(void);
void reset_connection_parameters(void);
bool ble_is_connected(void);
