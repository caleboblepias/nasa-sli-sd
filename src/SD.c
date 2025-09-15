#include "SD.h"
#include <string.h>
#include "ff_gen_drv.h"
#include "main.h"
#include "fatfs.h"
#include "diskio.h"
#include "stm32f1xx_hal.h"
#include <stdio.h>

extern SPI_HandleTypeDef hspi1;
#define SD_CS_GPIO_Port GPIOB
#define SD_CS_Pin       GPIO_PIN_6
uint8_t is_sdhc = 0;

void SD_Select(void) {
	HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_RESET);
}


void SD_Deselect(void) {
	HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
}

uint8_t SD_SPI_TxRx(uint8_t data) {
	uint8_t rx;
	HAL_SPI_TransmitReceive(&hspi1, &data, &rx, 1, HAL_MAX_DELAY);
	return rx;
}

void SD_SendClockTrain(void) {
	SD_Deselect();
	for (int i = 0; i < 10; i++) {
	 SD_SPI_TxRx(0xFF);
	}
}

void SD_SendCommand(uint8_t cmd, uint32_t arg, uint8_t crc) {
	SD_SPI_TxRx(0x40 | cmd);
	SD_SPI_TxRx((arg >> 24) & 0xFF);
	SD_SPI_TxRx((arg >> 16) & 0xFF);
	SD_SPI_TxRx((arg >> 8) & 0xFF);
	SD_SPI_TxRx(arg & 0xFF);
	SD_SPI_TxRx(crc);
}

uint8_t SD_SendCmd(uint8_t cmd, uint32_t arg, uint8_t crc) {
	uint8_t r1;
	SD_Select();
	SD_SPI_TxRx(0x40 | cmd);
	SD_SPI_TxRx((arg >> 24) & 0xFF);
	SD_SPI_TxRx((arg >> 16) & 0xFF);
	SD_SPI_TxRx((arg >> 8)  & 0xFF);
	SD_SPI_TxRx(arg & 0xFF);
	SD_SPI_TxRx(crc);
	// wait for a valid R1 (MSB must be 0)
	for (int i = 0; i < 8; i++) {
		r1 = SD_SPI_TxRx(0xFF);
		if ((r1 & 0x80) == 0) break;
	}
	SD_Deselect();
	SD_SPI_TxRx(0xFF); // one extra clock after deselect
	return r1;
}

void SD_InitSequence(void) {
	uint8_t r1;
	uint8_t r7[4];
	uint8_t ocr[4];
	printf("---- SD INIT ----\r\n");
	// 80 dummy clocks with CS high
	SD_Deselect();
	for (int i = 0; i < 10; i++) SD_SPI_TxRx(0xFF);
	// CMD0: reset, expect R1=0x01
	r1 = SD_SendCmd(0, 0x00000000, 0x95);
	printf("CMD0 R1 = 0x%02X\r\n", r1);
	// CMD8: voltage check, expect R1=0x01 + echo-back AA
	SD_Select();
	SD_SPI_TxRx(0x40 | 8);
	SD_SPI_TxRx(0x00);
	SD_SPI_TxRx(0x00);
	SD_SPI_TxRx(0x01);
	SD_SPI_TxRx(0xAA);
	SD_SPI_TxRx(0x87);
	r1 = 0xFF;
	for (int i = 0; i < 8; i++) {
	   r1 = SD_SPI_TxRx(0xFF);
	   if ((r1 & 0x80) == 0) break;
	}
	for (int i = 0; i < 4; i++) r7[i] = SD_SPI_TxRx(0xFF);
	SD_Deselect();
	SD_SPI_TxRx(0xFF);
	printf("CMD8 R1=0x%02X R7=%02X %02X %02X %02X\r\n",
		  r1, r7[0], r7[1], r7[2], r7[3]);
	// ACMD41 loop
	for (int i = 0; i < 2000; i++) {
	   // CMD55
	   r1 = SD_SendCmd(55, 0, 0x01);
	   // ACMD41 with HCS = 1
	   r1 = SD_SendCmd(41, 0x40000000, 0x01);
	   printf("ACMD41 iter %d: R1=0x%02X\r\n", i, r1);
	   if (r1 == 0x00) {
		   printf("Card ready!\r\n");
		   break;
	   }
	   HAL_Delay(1);
	}
	// CMD58: READ_OCR
	SD_Select();
	SD_SPI_TxRx(0x40 | 58);
	SD_SPI_TxRx(0x00);
	SD_SPI_TxRx(0x00);
	SD_SPI_TxRx(0x00);
	SD_SPI_TxRx(0x00);
	SD_SPI_TxRx(0xFD);
	r1 = 0xFF;
	for (int i = 0; i < 8; i++) {
		r1 = SD_SPI_TxRx(0xFF);
		if ((r1 & 0x80) == 0) break;
	}
	for (int i = 0; i < 4; i++) ocr[i] = SD_SPI_TxRx(0xFF);
	SD_Deselect();
	SD_SPI_TxRx(0xFF);
	printf("CMD58 R1=0x%02X OCR=%02X %02X %02X %02X\r\n",
		   r1, ocr[0], ocr[1], ocr[2], ocr[3]);
	// Interpret OCR: bit 30 (CCS) = 1 → SDHC/SDXC
	if (ocr[0] & 0x40) {
		is_sdhc = 1; // block addressing
		printf("Card type: SDHC/SDXC\r\n");
	} else {
		is_sdhc = 0; // byte addressing
		printf("Card type: SDSC\r\n");
	}
}

void SPI_SetSpeed(uint32_t prescaler) {
	hspi1.Init.BaudRatePrescaler = prescaler;
	if (HAL_SPI_Init(&hspi1) != HAL_OK) {
	   Error_Handler();
	}
}

uint8_t SD_WaitForResponse(uint8_t expected) {
	uint8_t response;
	uint16_t attempts = 1000;
	while (--attempts) {
		response = SD_SPI_TxRx(0xFF);
		if (response == expected) return 1;
	}
	return 0;
}

uint8_t SD_WaitReady(void) {
	uint8_t response;
	uint32_t timeout = 50000;
	do {
		response = SD_SPI_TxRx(0xFF);
	} while ((response != 0xFF) && --timeout);
	return timeout != 0;
}









