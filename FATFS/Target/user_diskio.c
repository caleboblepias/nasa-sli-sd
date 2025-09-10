/* USER CODE BEGIN Header */
/**
 ******************************************************************************
  * @file    user_diskio.c
  * @brief   This file includes a diskio driver skeleton to be completed by the user.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
 /* USER CODE END Header */

#ifdef USE_OBSOLETE_USER_CODE_SECTION_0
/*
 * Warning: the user section 0 is no more in use (starting from CubeMx version 4.16.0)
 * To be suppressed in the future.
 * Kept to ensure backward compatibility with previous CubeMx versions when
 * migrating projects.
 * User code previously added there should be copied in the new user sections before
 * the section contents can be deleted.
 */
/* USER CODE BEGIN 0 */
/* USER CODE END 0 */
#endif

/* USER CODE BEGIN DECL */

/* Includes ------------------------------------------------------------------*/
#include <string.h>
#include "ff_gen_drv.h"
#include "main.h"
#include "fatfs.h"
#include "diskio.h"
#include "stm32f4xx_hal.h"
#include "user_diskio_helpers.h"
/* Private typedef -----------------------------------------------------------*/

extern SPI_HandleTypeDef hspi1;
/* Private define ------------------------------------------------------------*/
#define SD_CS_GPIO_Port GPIOB
#define SD_CS_Pin       GPIO_PIN_6
/* Private variables ---------------------------------------------------------*/
/* Disk status */
static volatile DSTATUS Stat = STA_NOINIT;

/* USER CODE END DECL */

/* Private function prototypes -----------------------------------------------*/
DSTATUS USER_initialize (BYTE pdrv);
DSTATUS USER_status (BYTE pdrv);
DRESULT USER_read (BYTE pdrv, BYTE *buff, DWORD sector, UINT count);
#if _USE_WRITE == 1
  DRESULT USER_write (BYTE pdrv, const BYTE *buff, DWORD sector, UINT count);
#endif /* _USE_WRITE == 1 */
#if _USE_IOCTL == 1
  DRESULT USER_ioctl (BYTE pdrv, BYTE cmd, void *buff);
#endif /* _USE_IOCTL == 1 */

Diskio_drvTypeDef  USER_Driver =
{
  USER_initialize,
  USER_status,
  USER_read,
#if  _USE_WRITE
  USER_write,
#endif  /* _USE_WRITE == 1 */
#if  _USE_IOCTL == 1
  USER_ioctl,
#endif /* _USE_IOCTL == 1 */
};

/* Private functions ---------------------------------------------------------*/

// Pulls CS pin low to select board
static void SD_Select(void)
{
    HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_RESET);
}

// Pulls CS pin high to deselect board
static void SD_Deselect(void)
{
    HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
}

// Sends/receives a byte over SPI (full-duplex)
static uint8_t SD_SPI_TxRx(uint8_t data) {
    uint8_t rx;
    HAL_SPI_TransmitReceive(&hspi1, &data, &rx, 1, HAL_MAX_DELAY);
    return rx;
}

// Sends 80 dummy clocks to init SD card's SPI interface
void SD_SendClockTrain(void) {
    SD_Deselect();
    for (int i = 0; i < 10; i++) {
        SD_SPI_TxRx(0xFF);
    }
}



static void SD_SendCommand(uint8_t cmd, uint32_t arg, uint8_t crc)
{
    SD_SPI_TxRx(0x40 | cmd);
    SD_SPI_TxRx((arg >> 24) & 0xFF);
    SD_SPI_TxRx((arg >> 16) & 0xFF);
    SD_SPI_TxRx((arg >> 8) & 0xFF);
    SD_SPI_TxRx(arg & 0xFF);
    SD_SPI_TxRx(crc);
}

static uint8_t SD_WaitForResponse(uint8_t expected)
{
    uint8_t response;
    uint16_t attempts = 1000;

    while (--attempts)
    {
        response = SD_SPI_TxRx(0xFF);
        if (response == expected) return 1;
    }
    return 0;
}

static uint8_t SD_WaitReady(void)
{
    uint8_t response;
    uint32_t timeout = 50000;
    do {
        response = SD_SPI_TxRx(0xFF);
    } while ((response != 0xFF) && --timeout);

    return timeout != 0;
}

/**
  * @brief  Initializes a Drive
  * @param  pdrv: Physical drive number (0..)
  * @retval DSTATUS: Operation status
  */
DSTATUS USER_initialize(BYTE pdrv)
{
    if (pdrv != 0)
        return STA_NOINIT;

    SD_Deselect();
    SD_SendClockTrain();
    SD_Select();

    // Send CMD0 (GO_IDLE_STATE)
    SD_SendCommand(0, 0, 0x95);
    if (!SD_WaitForResponse(0x01)) {
        SD_Deselect();
        return STA_NOINIT;
    }

    // Send CMD8 (check voltage range)
    SD_SendCommand(8, 0x1AA, 0x87);
    uint8_t r7[5];
    for (int i = 0; i < 5; i++)
        r7[i] = SD_SPI_TxRx(0xFF);

    if ((r7[3] != 0x01) || (r7[4] != 0xAA)) {
        SD_Deselect();
        return STA_NOINIT;
    }

    // Wait for card to leave idle state using ACMD41
    for (int i = 0; i < 1000; i++) {
        // Send CMD55
        SD_SendCommand(55, 0, 0x01);
        SD_SPI_TxRx(0xFF);

        // Send ACMD41
        SD_SendCommand(41, 0x40000000, 0x01);
        uint8_t response = SD_SPI_TxRx(0xFF);

        if (response == 0x00) break;
        HAL_Delay(1);
    }

    // Optionally read OCR with CMD58
    SD_SendCommand(58, 0, 0x01);
    for (int i = 0; i < 5; i++)
        SD_SPI_TxRx(0xFF);

    SD_Deselect();
    SD_SPI_TxRx(0xFF);

    Stat = 0;  // Success
    return Stat;
}


/**
  * @brief  Gets Disk Status
  * @param  pdrv: Physical drive number (0..)
  * @retval DSTATUS: Operation status
  */
DSTATUS USER_status (
	BYTE pdrv       /* Physical drive number to identify the drive */
)
{
  /* USER CODE BEGIN STATUS */
    Stat = STA_NOINIT;
    return Stat;
  /* USER CODE END STATUS */
}

/**
  * @brief  Reads Sector(s)
  * @param  pdrv: Physical drive number (0..)
  * @param  *buff: Data buffer to store read data
  * @param  sector: Sector address (LBA)
  * @param  count: Number of sectors to read (1..128)
  * @retval DRESULT: Operation result
  */
DRESULT USER_read(BYTE pdrv, BYTE *buff, DWORD sector, UINT count)
{
    if (pdrv != 0 || count == 0) return RES_PARERR;

    for (UINT i = 0; i < count; i++) {
        SD_Select();

        // CMD17 = read single block
        SD_SendCommand(17, (sector + i) * 512, 0x01);

        if (!SD_WaitForResponse(0x00)) {
            SD_Deselect();
            return RES_ERROR;
        }

        // Wait for data token 0xFE
        uint16_t timeout = 10000;
        while (SD_SPI_TxRx(0xFF) != 0xFE && --timeout);
        if (timeout == 0) {
            SD_Deselect();
            return RES_ERROR;
        }

        // Read 512 bytes
        for (int j = 0; j < 512; j++)
            *buff++ = SD_SPI_TxRx(0xFF);

        // Discard 2-byte CRC
        SD_SPI_TxRx(0xFF);
        SD_SPI_TxRx(0xFF);

        SD_Deselect();
        SD_SPI_TxRx(0xFF);  // extra 8 clocks
    }

    return RES_OK;
}


/**
  * @brief  Writes Sector(s)
  * @param  pdrv: Physical drive number (0..)
  * @param  *buff: Data to be written
  * @param  sector: Sector address (LBA)
  * @param  count: Number of sectors to write (1..128)
  * @retval DRESULT: Operation result
  */
#if _USE_WRITE == 1
DRESULT USER_write(BYTE pdrv, const BYTE *buff, DWORD sector, UINT count)
{
    if (pdrv != 0 || count == 0) return RES_PARERR;

    for (UINT i = 0; i < count; i++) {
        SD_Select();

        // CMD24 = write single block
        SD_SendCommand(24, (sector + i) * 512, 0x01);
        if (!SD_WaitForResponse(0x00)) {
            SD_Deselect();
            return RES_ERROR;
        }

        // Send data token 0xFE
        SD_SPI_TxRx(0xFE);

        // Send 512 bytes
        for (int j = 0; j < 512; j++)
            SD_SPI_TxRx(*buff++);

        // Dummy CRC
        SD_SPI_TxRx(0xFF);
        SD_SPI_TxRx(0xFF);

        // Check data response token
        uint8_t response = SD_SPI_TxRx(0xFF);
        if ((response & 0x1F) != 0x05) {
            SD_Deselect();
            return RES_ERROR;
        }

        // Wait until not busy
        while (SD_SPI_TxRx(0xFF) != 0xFF);

        SD_Deselect();
        SD_SPI_TxRx(0xFF);  // extra clocks
    }

    return RES_OK;
}
#endif /* _USE_WRITE == 1 */


/**
  * @brief  I/O control operation
  * @param  pdrv: Physical drive number (0..)
  * @param  cmd: Control code
  * @param  *buff: Buffer to send/receive control data
  * @retval DRESULT: Operation result
  */
#if _USE_IOCTL == 1
DRESULT USER_ioctl (
	BYTE pdrv,      /* Physical drive nmuber (0..) */
	BYTE cmd,       /* Control code */
	void *buff      /* Buffer to send/receive control data */
)
{
  /* USER CODE BEGIN IOCTL */
    DRESULT res = RES_ERROR;
    return res;
  /* USER CODE END IOCTL */
}
#endif /* _USE_IOCTL == 1 */

