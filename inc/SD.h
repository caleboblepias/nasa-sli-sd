#ifndef SD_H
#define SD_H

#include <string.h>
#include "ff_gen_drv.h"
#include "main.h"
#include "fatfs.h"
#include "diskio.h"
#include "stm32f1xx_hal.h"
#include <stdio.h>

extern uint8_t is_sdhc;

// Pulls CS pin low to select board
void SD_Select(void);

// Pulls CS pin high to deselect board
void SD_Deselect(void);

// Sends/receives a byte over SPI (full-duplex)
uint8_t SD_SPI_TxRx(uint8_t data);

// Sends 80 dummy clocks to init SD card's SPI interface
void SD_SendClockTrain(void);

void SD_SendCommand(uint8_t cmd, uint32_t arg, uint8_t crc);

uint8_t SD_SendCmd(uint8_t cmd, uint32_t arg, uint8_t crc);

void SD_InitSequence(void);

void SPI_SetSpeed(uint32_t prescaler);

uint8_t SD_WaitForResponse(uint8_t expected);

uint8_t SD_WaitReady(void);




#endif // SD_H
