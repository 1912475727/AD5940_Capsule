/****************************************Copyright (c)************************************************
**                                      [Some Company]
**                                        IIKMSIK 
**                            Official Website: https://acmemcu.taobao.com
**                            Forum: http://www.e930bbs.com
**                                   
**--------------File Info-----------------------------------------------------------------------------
** File name         : main.c
** Last modified Date: 2020-9-24        
** Last Version      :           
** Descriptions      : Based on SDK 17.0.2
**                      
**----------------------------------------------------------------------------------------------------
** Created by        : [Author Name]
** Created date      : 2018-12-24
** Version           : 1.0
** Descriptions      : BLE UART Service Example. Application based on the Nordic UART Profile.
**                   : Sending float arrays in chunks, handling notify-confirm mechanism.
**---------------------------------------------------------------------------------------------------*/
// Standard C libraries
#include <stdint.h>
#include <stdbool.h>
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
// BLE Uarts  services
#include "ble_uart_stack.h"
// Uarts
#if defined (UART_PRESENT)
#include "nrf_uart.h"
#endif
#if defined (UARTE_PRESENT)
#include "nrf_uarte.h"
#endif
#include "app_uart.h"
#include "nrf_delay.h"
//include the drivers for IC
#include "nrf_nvmc.h"
#define UICR_NFCPINS_ADDR 0x1000120C

//AD5940
#include "ad5940.h"

//NRF delay
#include "nrf_delay.h"
// I did this just for testing githubworkflow

// declaration of operational functions in AD5940Main.c
void AD5940_init(void);
void AD5940_AMPconfig(float Vbias, uint8_t tia_option);
void AD5940_start(void);
void AD5940_stop(void);
void AD5940_shutdown(void);
void AD5940_data_extract(uint32_t **pData, uint32_t *pCount);

// simple FIFO buffer for continuous amperometric measurements
#define FIFOSIZE 1024
uint32_t fifo_buffer[FIFOSIZE];
uint8_t fifo_tail = 0;
uint8_t fifo_head = 0;


uint8_t fifo_size() {
    if (fifo_head >= fifo_tail) {
        return fifo_head - fifo_tail;
    } else {
        return FIFOSIZE - (fifo_tail - fifo_head);
    }
}

// @brief Insert data (uint32_t array) into the FIFO buffer
// @param data Pointer to the data to be inserted
// @param size Number of uint32_t elements to insert
void insert_data_fifo(uint32_t *data, uint32_t size) {
    for (uint32_t i = 0; i < size; i++) {
        fifo_buffer[fifo_head] = data[i];
        fifo_head = (fifo_head + 1) % FIFOSIZE;
        if (fifo_head == fifo_tail) {
            // Buffer is full, overwrite the oldest data
            fifo_tail = (fifo_tail + 1) % FIFOSIZE;
        }
    }

}

// @brief Dequeue data from the FIFO buffer
// @return Pointer to the dequeued data, or NULL if the buffer is empty
uint32_t *dequeue_data_fifo() {
    if (fifo_head == fifo_tail) {
        // Buffer is empty
        return NULL;
    }
    uint32_t* data = fifo_buffer + fifo_tail;
    fifo_tail = (fifo_tail + 1) % FIFOSIZE;
    return data;
}

bool is_fifo_empty() {
    return fifo_head == fifo_tail;
}

void reset_fifo() {
    fifo_head = 0;
    fifo_tail = 0;
}

//#pragma endregion
// ==========================================================================
bool in_measurement = false;

// create the function that execute the event

static void transmission_behavior()
{

    if (ble_is_connected()) {
        // empty the buffer
        uint16_t data_size = fifo_size();
        uint32_t temp_data[data_size];
		uint16_t index = 0;
        while (!is_fifo_empty()) {
            uint32_t *data = dequeue_data_fifo();
            if (data != NULL) {
                temp_data[index++] = *data;
            }
        }
        NRF_LOG_INFO("Transmitting data from FIFO buffer.");
        NRF_LOG_FLUSH();
        // send the data over BLE UART
        sendOne32BArr(temp_data, data_size);
    }
    else{
        NRF_LOG_INFO("Not connected, skipping tranmission behavior.");
        NRF_LOG_FLUSH();
    }
}

static void stop_behavior()
{
    NRF_LOG_INFO("Stopping potentiostat.");
    NRF_LOG_FLUSH();
    // stop the potentiostat
    AD5940_stop();
    // reset the FIFO buffer
    reset_fifo();
    // reset the measurement parameters
    in_measurement = false;

}

static void pause_behavior()
{
    NRF_LOG_INFO("Pausing potentiostat.");
    NRF_LOG_FLUSH();
    // stop the potentiostat
    AD5940_stop();
    // reset the measurement parameters
}

static void readout_behavior()
{
    uint32_t* readout_data_ptr = NULL;
    uint32_t  readout_data_size = 0;    
    NRF_LOG_INFO("Reading out data from potentiostat.");
    NRF_LOG_FLUSH();
    // read out the data from the potentiostat
    AD5940_data_extract(&readout_data_ptr, &readout_data_size);
    if (readout_data_size > 0) {
        insert_data_fifo(readout_data_ptr, readout_data_size);
        // print out current FIFO size
        NRF_LOG_INFO("FIFO size after readout: %d", fifo_size());
        NRF_LOG_FLUSH();
    }
}





// create event queue
typedef enum {
    POTENTIOSTAT_START = 1,
    POTENTIOSTAT_PAUSE = 2,
    POTENTIOSTAT_STOP = 3,
    POTENTIOSTAT_TRANSMISSION = 4
} potentiostat_event_t;

#define EVENT_QUEUE_SIZE 10
potentiostat_event_t event_queue[EVENT_QUEUE_SIZE];
uint8_t event_head = 0;
uint8_t event_tail = 0;

void enqueue_event(potentiostat_event_t event) {
    event_queue[event_head] = event;
    event_head = (event_head + 1) % EVENT_QUEUE_SIZE;
    if (event_head == event_tail) {
        // Queue full, overwrite oldest
        event_tail = (event_tail + 1) % EVENT_QUEUE_SIZE;
    }
}

potentiostat_event_t dequeue_event(void) {
    if (event_head == event_tail) return 0; // Empty
    potentiostat_event_t event = event_queue[event_tail];
    event_tail = (event_tail + 1) % EVENT_QUEUE_SIZE;
    return event;
}

bool is_event_queue_empty(void) {
    return event_head == event_tail;
}


// Measurement parameters
typedef struct {
    float Vbias; // Bias voltage
    uint8_t tia_option; // TIA option
} measurement_params_t;

measurement_params_t measurement_params = {
    .Vbias = 300.0f, // Example bias voltage
    .tia_option = 10 // Example TIA option
};
// ==========================================================================
// Handle received data from the UART service
void uarts_data_handler(ble_uarts_evt_t * p_evt)
{
    if (p_evt->type == BLE_UARTS_EVT_RX_DATA){
            NRF_LOG_INFO("Received data from UART service");
            NRF_LOG_FLUSH();
			uint32_t parsed_data[p_evt->params.rx_data.length];
			memcpy(parsed_data, p_evt->params.rx_data.p_data, p_evt->params.rx_data.length);
      int label = (int) parsed_data[0];
			switch (label){
                case 1: 
                    if (!in_measurement)
                    {
                        float Vbias = 0.0f;
                        memcpy (&Vbias, &parsed_data[1], sizeof(float));
                        measurement_params.Vbias = (float) Vbias;
                        measurement_params.tia_option = (uint32_t) parsed_data[2];
                        enqueue_event(POTENTIOSTAT_START);
                        in_measurement = true;
                    }
                    break;
                case 2: // pause measurement
                    if (in_measurement)
                        enqueue_event(POTENTIOSTAT_PAUSE);
                    break;
                case 3: // stop measurement
                    if (in_measurement)
                        enqueue_event(POTENTIOSTAT_STOP);
                    break;
                default:
                    break;
			}
		}
    if (p_evt->type == BLE_UARTS_EVT_TX_RDY){
    }
}
// ==========================================================================


// Initialize power management
static void power_management_init(void)
{
    ret_code_t err_code = nrf_pwr_mgmt_init();
    APP_ERROR_CHECK(err_code);
}

// Initialize LEDs
static void leds_init(void)
{
    ret_code_t err_code = bsp_init(BSP_INIT_LEDS, NULL);
    APP_ERROR_CHECK(err_code);
}

// Initialize timers
static void timers_init(void)
{
    ret_code_t err_code = app_timer_init();
    APP_ERROR_CHECK(err_code);
}

// Initialize logging
static void log_init(void)
{
    ret_code_t err_code = NRF_LOG_INIT(NULL);
    APP_ERROR_CHECK(err_code);
    NRF_LOG_DEFAULT_BACKENDS_INIT();
}

// Handle idle state (sleep or log processing)
static void idle_state_handle(void)
{
	nrf_pwr_mgmt_run();
}

void reset_interrupt_pin(void);

void execute_event(potentiostat_event_t event) {
    switch (event) {
        case POTENTIOSTAT_START:
            NRF_LOG_INFO("Executing START event");
            NRF_LOG_FLUSH();
            in_measurement = true;
						AD5940_init();
            AD5940_AMPconfig(measurement_params.Vbias, measurement_params.tia_option);
            AD5940_start();
            break;
            
        case POTENTIOSTAT_PAUSE:
            pause_behavior();
            break;
            
        case POTENTIOSTAT_STOP:
            stop_behavior();
            break;
            
        case POTENTIOSTAT_TRANSMISSION:
            transmission_behavior();
            break;
            
        default:
            break;
    }
}

// ==========================================================================
// define a structure to store the measurement parameters

// ==========================================================================
//Measurement events handlement
// define the enum of potentiostat events

// ==========================================================================


void AD5940_Main(void);
void AD5940_SPI_uninit(void);


int main(void)
{
		log_init();
    timers_init();
    //leds_init();
    power_management_init();
    ble_stack_init();
    gap_params_init();
    gatt_init();
    services_init(uarts_data_handler);
    advertising_init(); 
    conn_params_init();
    advertising_start();
		AD5940_MCUResourceInit(0);
		AD5940_init();
    while(1)
    {
				NRF_LOG_FLUSH();
        if (!is_event_queue_empty()) {
            potentiostat_event_t event = dequeue_event();
            execute_event(event);
        }
				if (fifo_size() > 20){
            enqueue_event(POTENTIOSTAT_TRANSMISSION); 
        }
        
        // Then do measurement readout
        if (in_measurement) {
					
            readout_behavior();
        }
        
        // Handle idle state
        idle_state_handle();
    }
    
}
