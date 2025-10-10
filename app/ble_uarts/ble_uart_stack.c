#include "ble_uart_stack.h"
#include "ble_gap.h"

// BLE UART and other instances
BLE_UARTS_DEF(m_uarts);                 // UART service instance
NRF_BLE_GATT_DEF(m_gatt);               // GATT module instance
NRF_BLE_QWR_DEF(m_qwr);                 // Queue Write module instance
BLE_ADVERTISING_DEF(m_advertising);     // Advertising module instance


// Connection handle
static uint16_t m_conn_handle = BLE_CONN_HANDLE_INVALID; 
static uint16_t m_ble_uarts_max_data_len = BLE_GATT_ATT_MTU_DEFAULT - 3;  // Maximum data length for UART service


// UUIDs for advertising
static ble_uuid_t m_adv_uuids[] =                                          
{
    {BLE_UUID_UARTS_SERVICE, UARTS_SERVICE_UUID_TYPE}
};

// Initialize GAP parameters (Device name, connection intervals, etc.)
void gap_params_init(void)
{
    ret_code_t err_code;
    ble_gap_conn_params_t gap_conn_params;
    ble_gap_conn_sec_mode_t sec_mode;

    // Set security mode (no security)
    BLE_GAP_CONN_SEC_MODE_SET_OPEN(&sec_mode);
    
    // Set device name
    err_code = sd_ble_gap_device_name_set(&sec_mode, (const uint8_t *)DEVICE_NAME, strlen(DEVICE_NAME));
    APP_ERROR_CHECK(err_code);

    // Initialize connection parameters
    memset(&gap_conn_params, 0, sizeof(gap_conn_params));
    gap_conn_params.min_conn_interval = MIN_CONN_INTERVAL;
    gap_conn_params.max_conn_interval = MAX_CONN_INTERVAL;
    gap_conn_params.slave_latency     = SLAVE_LATENCY;
    gap_conn_params.conn_sup_timeout  = CONN_SUP_TIMEOUT;

    // Set GAP connection parameters
    err_code = sd_ble_gap_ppcp_set(&gap_conn_params);
    APP_ERROR_CHECK(err_code);
}

// Initialize GATT

static void gatt_evt_handler(nrf_ble_gatt_t * p_gatt, nrf_ble_gatt_evt_t const * p_evt)
{
    //?????MTU?????�?
	  if ((m_conn_handle == p_evt->conn_handle) && (p_evt->evt_id == NRF_BLE_GATT_EVT_ATT_MTU_UPDATED))
    {
        //???�??????????????????????MTU-opcode-handle??
			  m_ble_uarts_max_data_len = p_evt->params.att_mtu_effective - OPCODE_LENGTH - HANDLE_LENGTH;
        NRF_LOG_INFO("Data len is set to 0x%X(%d)", m_ble_uarts_max_data_len, m_ble_uarts_max_data_len);
    }
    NRF_LOG_DEBUG("ATT MTU exchange completed. central 0x%x peripheral 0x%x",
                  p_gatt->att_mtu_desired_central,
                  p_gatt->att_mtu_desired_periph);
}

void gatt_init(void)
{
    ret_code_t err_code = nrf_ble_gatt_init(&m_gatt, gatt_evt_handler);
    APP_ERROR_CHECK(err_code);
		nrf_ble_gatt_att_mtu_periph_set(&m_gatt, 247); 
}

// Queue Write error handler
void nrf_qwr_error_handler(uint32_t nrf_error)
{
    APP_ERROR_HANDLER(nrf_error);
}



// Initialize services (UART service, Queue Write, etc.)
void services_init(void (*uarts_data_handler)(ble_uarts_evt_t *))
{
    ret_code_t err_code;
    ble_uarts_init_t uarts_init;
    nrf_ble_qwr_init_t qwr_init = {0};

    // Initialize Queue Write module
    qwr_init.error_handler = nrf_qwr_error_handler;
    err_code = nrf_ble_qwr_init(&m_qwr, &qwr_init);
    APP_ERROR_CHECK(err_code);
    
    // Initialize UART service
    memset(&uarts_init, 0, sizeof(uarts_init));
    uarts_init.data_handler = uarts_data_handler;
    err_code = ble_uarts_init(&m_uarts, &uarts_init);
    APP_ERROR_CHECK(err_code);
}

// Connection parameter event handler
static void on_conn_params_evt(ble_conn_params_evt_t * p_evt)
{
    ret_code_t err_code;

    // If connection parameters are unacceptable, disconnect
    if (p_evt->evt_type == BLE_CONN_PARAMS_EVT_FAILED)
    {
        err_code = sd_ble_gap_disconnect(m_conn_handle, BLE_HCI_CONN_INTERVAL_UNACCEPTABLE);
        APP_ERROR_CHECK(err_code);
    }
}

// Connection parameters error handler
static void conn_params_error_handler(uint32_t nrf_error)
{
    APP_ERROR_HANDLER(nrf_error);
}

// Initialize connection parameters module
void conn_params_init(void)
{
    ret_code_t err_code;
    ble_conn_params_init_t cp_init;

    // Initialize connection parameters
    memset(&cp_init, 0, sizeof(cp_init));
    cp_init.p_conn_params                  = NULL;
    cp_init.first_conn_params_update_delay = FIRST_CONN_PARAMS_UPDATE_DELAY;
    cp_init.next_conn_params_update_delay  = NEXT_CONN_PARAMS_UPDATE_DELAY;
    cp_init.max_conn_params_update_count   = MAX_CONN_PARAMS_UPDATE_COUNT;
    cp_init.start_on_notify_cccd_handle    = BLE_GATT_HANDLE_INVALID;
    cp_init.disconnect_on_fail             = false;
    cp_init.evt_handler                    = on_conn_params_evt;
    cp_init.error_handler                  = conn_params_error_handler;

    // Initialize connection parameters module
    err_code = ble_conn_params_init(&cp_init);
    APP_ERROR_CHECK(err_code);
}

// Advertising event handler
static void on_adv_evt(ble_adv_evt_t ble_adv_evt)
{
    ret_code_t err_code;

    switch (ble_adv_evt)
    {
        case BLE_ADV_EVT_FAST:
            break;

        case BLE_ADV_EVT_IDLE:
            break;
        case BLE_ADV_EVT_SLOW:
            NRF_LOG_INFO("Slow advertising.");
            sd_ble_gap_tx_power_set(BLE_GAP_TX_POWER_ROLE_ADV,
                            m_advertising.adv_handle, -20);   // 例：降到 –4 dBm
            break;

        default:
            break;
    }
}

// Initialize advertising
void advertising_init(void)
{
    ret_code_t err_code;
    ble_advertising_init_t init;

    memset(&init, 0, sizeof(init));

    // Set advertising data
    init.advdata.name_type               = BLE_ADVDATA_FULL_NAME;
    init.advdata.include_appearance      = false;
    init.advdata.flags                   = BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE;
    init.srdata.uuids_complete.uuid_cnt = sizeof(m_adv_uuids) / sizeof(m_adv_uuids[0]);
    init.srdata.uuids_complete.p_uuids  = m_adv_uuids;
    
    // Set advertising parameters
    /* ---------- Fast stage ---------- */
    init.config.ble_adv_fast_enabled   = true;
    init.config.ble_adv_fast_interval  = APP_ADV_FAST_INT;
    init.config.ble_adv_fast_timeout   = APP_ADV_FAST_TO;

    /* ---------- Slow stage ---------- */
    init.config.ble_adv_slow_enabled   = true;
    init.config.ble_adv_slow_interval  = APP_ADV_SLOW_INT;
    init.config.ble_adv_slow_timeout   = APP_ADV_SLOW_TO;

    /* optional tweaks */
    init.config.ble_adv_on_disconnect_disabled = false;   
    init.config.ble_adv_extended_enabled       = false;  

    // Set event handler for advertising
    init.evt_handler = on_adv_evt;

    // Initialize advertising module
    err_code = ble_advertising_init(&m_advertising, &init);
    APP_ERROR_CHECK(err_code);

    // Set connection configuration tag
    ble_advertising_conn_cfg_tag_set(&m_advertising, APP_BLE_CONN_CFG_TAG);
}

// BLE event handler
static void ble_evt_handler(ble_evt_t const * p_ble_evt, void * p_context)
{
    ret_code_t err_code = NRF_SUCCESS;

    switch (p_ble_evt->header.evt_id)
    {
        case BLE_GAP_EVT_DISCONNECTED:
            m_conn_handle = BLE_CONN_HANDLE_INVALID;
            NRF_LOG_INFO("Disconnected.");
            break;
        
        case BLE_GAP_EVT_CONNECTED:
            NRF_LOG_INFO("Connected.");
            err_code = bsp_indication_set(BSP_INDICATE_CONNECTED);
            APP_ERROR_CHECK(err_code);
            m_conn_handle = p_ble_evt->evt.gap_evt.conn_handle;
            err_code = nrf_ble_qwr_conn_handle_assign(&m_qwr, m_conn_handle);
            APP_ERROR_CHECK(err_code);
            break;
        
        case BLE_GAP_EVT_PHY_UPDATE_REQUEST:
        {
            NRF_LOG_DEBUG("PHY update request.");
            ble_gap_phys_t const phys =
            {
                .rx_phys = BLE_GAP_PHY_AUTO,
                .tx_phys = BLE_GAP_PHY_AUTO,
            };
            err_code = sd_ble_gap_phy_update(p_ble_evt->evt.gap_evt.conn_handle, &phys);
            APP_ERROR_CHECK(err_code);
        } break;

        case BLE_GATTS_EVT_SYS_ATTR_MISSING:
            err_code = sd_ble_gatts_sys_attr_set(m_conn_handle, NULL, 0, 0);
            APP_ERROR_CHECK(err_code);
            break;

        case BLE_GATTC_EVT_TIMEOUT:
            NRF_LOG_DEBUG("GATT Client Timeout.");
            err_code = sd_ble_gap_disconnect(p_ble_evt->evt.gattc_evt.conn_handle, BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
            APP_ERROR_CHECK(err_code);
            break;

        case BLE_GATTS_EVT_TIMEOUT:
            NRF_LOG_DEBUG("GATT Server Timeout.");
            err_code = sd_ble_gap_disconnect(p_ble_evt->evt.gatts_evt.conn_handle, BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
            APP_ERROR_CHECK(err_code);
            break;

        default:
            break;
    }
}

// Initialize the BLE stack
void ble_stack_init(void)
{
    ret_code_t err_code;

    // Enable SoftDevice
    err_code = nrf_sdh_enable_request();
		NRF_LOG_INFO("the number is %d", err_code);
    APP_ERROR_CHECK(err_code);
		NRF_LOG_INFO("no prob so far");
    
    // Configure BLE stack
    uint32_t ram_start = 0;
    err_code = nrf_sdh_ble_default_cfg_set(APP_BLE_CONN_CFG_TAG, &ram_start);
    APP_ERROR_CHECK(err_code);

    // Enable BLE stack
    err_code = nrf_sdh_ble_enable(&ram_start);
    APP_ERROR_CHECK(err_code);

    // Register BLE event handler
    NRF_SDH_BLE_OBSERVER(m_ble_observer, APP_BLE_OBSERVER_PRIO, ble_evt_handler, NULL);
}


// Handle idle state (sleep or log processing)
static void idle_state_handle(void)
{
    if (NRF_LOG_PROCESS() == false)
    {
        nrf_pwr_mgmt_run();
    }
}

// Start advertising
void advertising_start(void)
{
    ret_code_t err_code = ble_advertising_start(&m_advertising, BLE_ADV_MODE_FAST);
    APP_ERROR_CHECK(err_code);
}

// Function to send float array over BLE UART
void send_one_byte(uint8_t byte){
	uint8_t send_buffer[1];
	send_buffer[0] = byte;
	uint16_t length = 1; 
	ret_code_t error_code = NRF_SUCCESS;
	error_code = ble_uarts_data_send(&m_uarts, send_buffer, &length, m_conn_handle);
	
	if ((error_code != NRF_ERROR_INVALID_STATE) &&
		(error_code != NRF_ERROR_RESOURCES) &&
		(error_code != NRF_ERROR_NOT_FOUND)){
			APP_ERROR_CHECK(error_code);
	}
	

}
#define UINT32S_PER_PACKET  30
#define BYTES_PER_UINT32    4
#define PACKET_SIZE         (UINT32S_PER_PACKET * BYTES_PER_UINT32)  // 80 bytes

void sendOne32BArr(uint32_t* arr, uint16_t size)
{
    // send starter, 0xAA
    ret_code_t error_code;

    uint8_t send_buffer[PACKET_SIZE];
    size_t buffer_index = 0;
    error_code = NRF_SUCCESS;
		NRF_LOG_INFO("size sent %d", size);
		NRF_LOG_FLUSH();

    for (size_t i = 0; i < size; i++)
    {
        //while (waiting_for_confirmation);

        // Copy uint32_t as bytes into the buffer
        memcpy(&send_buffer[buffer_index], &arr[i], BYTES_PER_UINT32);
        buffer_index += BYTES_PER_UINT32;

        // When the buffer is full, send it
        if ((i + 1) % UINT32S_PER_PACKET == 0)
        {
            uint16_t length = PACKET_SIZE;
            error_code = ble_uarts_data_send(&m_uarts, send_buffer, &length, m_conn_handle);
						nrf_delay_ms(200);

            if ((error_code != NRF_ERROR_INVALID_STATE) &&
                (error_code != NRF_ERROR_RESOURCES) &&
                (error_code != NRF_ERROR_NOT_FOUND))
            {
                APP_ERROR_CHECK(error_code);
            }

            buffer_index = 0;
        }
				
		}
    // Handle leftover data
    if (buffer_index > 0)
    {
        uint16_t length = buffer_index;
        error_code = ble_uarts_data_send(&m_uarts, send_buffer, &length, m_conn_handle);
        nrf_delay_ms(200);  // Wait for confirmation

        if ((error_code != NRF_ERROR_INVALID_STATE) &&
            (error_code != NRF_ERROR_RESOURCES) &&
            (error_code != NRF_ERROR_NOT_FOUND))
        {
            APP_ERROR_CHECK(error_code);
        }
    }



    if ((error_code != NRF_ERROR_INVALID_STATE) &&
        (error_code != NRF_ERROR_RESOURCES) &&
        (error_code != NRF_ERROR_NOT_FOUND))
    {
        APP_ERROR_CHECK(error_code);
    }
}







void set_low_activity_mode(void) {
    ble_gap_conn_params_t gap_conn_params = {
        .min_conn_interval = MSEC_TO_UNITS(5000, UNIT_1_25_MS),  // Slow connection interval
        .max_conn_interval = MSEC_TO_UNITS(6000, UNIT_1_25_MS),
        .slave_latency     = 100,  // Skip 50 connection events
        .conn_sup_timeout  = MSEC_TO_UNITS(10000, UNIT_10_MS)
    };

    ret_code_t err_code = sd_ble_gap_conn_param_update(m_conn_handle, &gap_conn_params);
    if (err_code != NRF_SUCCESS) {
        NRF_LOG_ERROR("Failed to update connection parameters: 0x%X", err_code);
    }
}


void reset_connection_parameters(void) {
    ble_gap_conn_params_t gap_conn_params = {
        .min_conn_interval = MSEC_TO_UNITS(100, UNIT_1_25_MS),  // Normal interval
        .max_conn_interval = MSEC_TO_UNITS(200, UNIT_1_25_MS),
        .slave_latency     = 0,  // No latency
        .conn_sup_timeout  = MSEC_TO_UNITS(4000, UNIT_10_MS)
    };

    ret_code_t err_code = sd_ble_gap_conn_param_update(m_conn_handle, &gap_conn_params);
    if (err_code != NRF_SUCCESS) {
        NRF_LOG_ERROR("Failed to reset connection parameters: 0x%X", err_code);
    }
}

bool ble_is_connected(void) {
    return (m_conn_handle != BLE_CONN_HANDLE_INVALID);
}
