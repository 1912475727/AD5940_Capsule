/*!
 *****************************************************************************
 @file:    ADICUP3029Port.c
 @author:  Neo Xu
 @brief:   The port for ADI's ADICUP3029 board.
 -----------------------------------------------------------------------------

Copyright (c) 2017-2019 Analog Devices, Inc. All Rights Reserved.

This software is proprietary to Analog Devices, Inc. and its licensors.
By using this software you agree to the terms of the associated
Analog Devices Software License Agreement.

*****************************************************************************/


#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "AD5940.h"
#include "nrf_drv_spi.h"
#include "nrf.h"
#include "nrf_gpio.h"
#include "nrf_delay.h"
#include "nrfx_gpiote.h"
#include "nrf_gpio.h"
#include "nrf_log.h"
#include "nrf_log_ctrl.h"
#include "nrf_log_default_backends.h"





// Pins
#define  SPI_SCK_PIN    28
#define  SPI_MISO_PIN   29
#define  SPI_MOSI_PIN   30
#define SPI_CS_PIN 5
#define AD5940_RST_PIN 8// not used
#define AD5940_INT_PIN 6
#define AD5941_CHIP_ID_REG 0x00000404
#define AD5941_EXPECTED_CHIP_ID 0x5502

nrf_drv_spi_t spi = NRF_DRV_SPI_INSTANCE(2);
volatile bool spi_xfer_done = false;
void spi_event_handler(nrf_drv_spi_evt_t const* p_event, void* p_context)
{
	spi_xfer_done = true;
}

volatile static uint32_t ucInterrupted = 0;       /* Flag to indicate interrupt occurred */

void AD5940_SPI_init()
{
	nrf_gpio_cfg_output(SPI_CS_PIN);
	//nrf_gpio_cfg_output(AD5940_RST_PIN);
	nrf_gpio_pin_set(SPI_CS_PIN);

	
	nrf_drv_spi_config_t spi_config = NRF_DRV_SPI_DEFAULT_CONFIG;
	spi_config.ss_pin = NRF_DRV_SPI_PIN_NOT_USED;
	spi_config.miso_pin = SPI_MISO_PIN;
	spi_config.mosi_pin = SPI_MOSI_PIN;
	spi_config.sck_pin = SPI_SCK_PIN;
	spi_config.mode = NRF_DRV_SPI_MODE_0;
	spi_config.frequency = NRF_DRV_SPI_FREQ_1M;
	spi_config.bit_order = NRF_DRV_SPI_BIT_ORDER_MSB_FIRST;
	
	APP_ERROR_CHECK(nrf_drv_spi_init(&spi, &spi_config, spi_event_handler, NULL));
	
}

void gpiote_init(void)
{
    ret_code_t err_code;
    
    if (!nrfx_gpiote_is_init()) {
        err_code = nrfx_gpiote_init();
        APP_ERROR_CHECK(err_code);
		}
}






/**
	@brief Using SPI to transmit N bytes and return the received bytes. This function targets to 
         provide a more efficient way to transmit/receive data.
	@param pSendBuffer :{0 - 0xFFFFFFFF}
      - Pointer to the data to be sent.
	@param pRecvBuff :{0 - 0xFFFFFFFF}
      - Pointer to the buffer used to store received data.
	@param length :{0 - 0xFFFFFFFF}
      - Data length in SendBuffer.
	@return None.
**/
void AD5940_ReadWriteNBytes(unsigned char *pSendBuffer,unsigned char *pRecvBuffer,unsigned long length)
{
	spi_xfer_done = false;
  ret_code_t error = nrf_drv_spi_transfer(&spi, pSendBuffer, length, pRecvBuffer,length);
  while(!spi_xfer_done);
}

void AD5940_CsClr(void)
{
   nrf_gpio_pin_clear(SPI_CS_PIN);
}

void AD5940_CsSet(void)
{
   nrf_gpio_pin_set(SPI_CS_PIN);
	 nrf_delay_us(20);
}

void AD5940_RstSet(void)
{
   nrf_gpio_pin_set(AD5940_RST_PIN);
}

void AD5940_RstClr(void)
{
   nrf_gpio_pin_clear(AD5940_RST_PIN);
}

void AD5940_Delay10us(uint32_t time)
{	
  nrf_delay_us(time * 10); 
}

uint32_t AD5940_GetMCUIntFlag(void)
{
   return ucInterrupted;
}

uint32_t AD5940_ClrMCUIntFlag(void)
{
   ucInterrupted = 0;
   return 1;
}

/* Functions that used to initialize MCU platform */
void Ext_Int0_Handler(void);
uint32_t AD5940_ReadReg(uint16_t RegAddr);
uint16_t AD5941_ReadChipID(void)
{
		uint32_t chip_id = 0x01;
		chip_id = AD5940_ReadReg(AD5941_CHIP_ID_REG);
		NRF_LOG_INFO("AD5941 Chip ID: 0x%X", chip_id);
		return chip_id;
}
uint32_t AD5940_MCUResourceInit(void *pCfg)
{
	//Step1: initialize the SPI
  AD5940_SPI_init();
	//Read chip ID to check if SPI communication is working
	if (AD5941_ReadChipID() != AD5941_EXPECTED_CHIP_ID)
	{
			NRF_LOG_ERROR("AD5941 SPI communication failed!");
			NRF_LOG_FLUSH();
	}
	else
	{
			NRF_LOG_INFO("AD5941 SPI communication successful.");
			NRF_LOG_FLUSH();
	}
  /* Step2: initialize GPIO interrupt that connects to AD5940's interrupt output pin(Gp0, Gp3, Gp4, Gp6 or Gp7 ) */
	gpiote_init();
	nrfx_gpiote_in_config_t config = NRFX_GPIOTE_CONFIG_IN_SENSE_HITOLO(true);  // Falling-edge trigger
	config.pull = NRF_GPIO_PIN_PULLUP;
	
	nrfx_gpiote_in_init(AD5940_INT_PIN, &config, Ext_Int0_Handler);
	nrfx_gpiote_in_event_enable(AD5940_INT_PIN, true);
	// enable the rst pin
	nrf_gpio_cfg_output(AD5940_RST_PIN);
	nrf_gpio_pin_set(AD5940_RST_PIN); // Set the reset pin high
	// pull up CS pins
  AD5940_CsSet();
	

  return 0;
}

/* MCU related external line interrupt service routine */
void Ext_Int0_Handler()
{
	ucInterrupted = 1;
  /* This example just set the flag and deal with interrupt in AD5940Main function. It's your choice to choose how to process interrupt. */
}

void reset_interrupt_pin(void)
{
    // Disable the interrupt
    nrfx_gpiote_in_event_disable(AD5940_INT_PIN);
    
    // Clear any pending events
    nrfx_gpiote_in_event_enable(AD5940_INT_PIN, true);
    
    // Clear your software flag
    ucInterrupted = 0;
    
    NRF_LOG_INFO("AD5940 interrupt pin reset");
}

// write a function that uninit SPI
void AD5940_SPI_uninit(void)
{
	// Uninitialize the SPI driver
	nrf_drv_spi_uninit(&spi);
	
	// Set CS pin to high
	nrf_gpio_pin_set(SPI_CS_PIN);
	
	// Optionally, reset the interrupt pin
	reset_interrupt_pin();
	
	NRF_LOG_INFO("AD5940 SPI uninitialized");
}
