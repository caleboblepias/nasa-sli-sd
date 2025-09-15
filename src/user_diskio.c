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
#include "stm32f1xx_hal.h"
#include <stdio.h>
#include "SD.h"
/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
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

/**
  * @brief  Initializes a Drive
  * @param  pdrv: Physical drive number (0..)
  * @retval DSTATUS: Operation status
  */
DSTATUS USER_initialize (
	BYTE pdrv           /* Physical drive nmuber to identify the drive */
)
{
  /* USER CODE BEGIN INIT */
	if (pdrv != 0) return STA_NOINIT;
	// Step 1: set slow speed
	SPI_SetSpeed(SPI_BAUDRATEPRESCALER_256);
	// Step 2: run SD card init
	SD_InitSequence();
	// Step 3: switch to fast speed for data transfers
	SPI_SetSpeed(SPI_BAUDRATEPRESCALER_4);
	Stat = 0;
	return Stat; // Ready
  /* USER CODE END INIT */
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
	if (pdrv != 0) return STA_NOINIT;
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
DRESULT USER_read (
	BYTE pdrv,      /* Physical drive nmuber to identify the drive */
	BYTE *buff,     /* Data buffer to store read data */
	DWORD sector,   /* Sector address in LBA */
	UINT count      /* Number of sectors to read */
)
{
  /* USER CODE BEGIN READ */
	 if (pdrv != 0 || count == 0) return RES_PARERR;
	 for (UINT i = 0; i < count; i++) {
		 SD_Select();
		 uint32_t addr = is_sdhc ? (sector + i) : ((sector + i) * 512);
		 SD_SendCommand(17, addr, 0x01);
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
  /* USER CODE END READ */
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
DRESULT USER_write (
	BYTE pdrv,          /* Physical drive nmuber to identify the drive */
	const BYTE *buff,   /* Data to be written */
	DWORD sector,       /* Sector address in LBA */
	UINT count          /* Number of sectors to write */
)
{
  /* USER CODE BEGIN WRITE */
	if (pdrv != 0 || count == 0) return RES_PARERR;
	 for (UINT i = 0; i < count; i++) {
	     SD_Select();
	     uint32_t addr = is_sdhc ? (sector + i) : ((sector + i) * 512);
	     SD_SendCommand(24, addr, 0x01);
	     uint8_t r1;
	     for (int k = 0; k < 8; k++) {
	         r1 = SD_SPI_TxRx(0xFF);
	         if ((r1 & 0x80) == 0) break;
	     }
	     if (r1 != 0x00) {
	         printf("USER_write: CMD24 R1=0x%02X\r\n", r1);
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
	     printf("USER_write: data response=0x%02X\r\n", response);
	     if ((response & 0x1F) != 0x05) {
	         SD_Deselect();
	         return RES_ERROR;
	     }
	     // Wait until not busy
	     uint32_t timeout = 500000;
	     while (SD_SPI_TxRx(0xFF) != 0xFF && --timeout);
	     if (timeout == 0) {
	         printf("USER_write: timeout waiting not busy\r\n");
	         SD_Deselect();
	         return RES_ERROR;
	     }
	     SD_Deselect();
	     SD_SPI_TxRx(0xFF);  // extra clocks
	 }
    return RES_OK;
  /* USER CODE END WRITE */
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
	if (pdrv != 0) return RES_PARERR;
	switch (cmd)
	{
	case CTRL_SYNC:   // Make sure the device is ready
		return SD_WaitReady() ? RES_OK : RES_ERROR;
	case GET_SECTOR_SIZE:   // Always 512 bytes for SD cards
		*(WORD*)buff = 512;
		return RES_OK;
	case GET_BLOCK_SIZE:    // Erase block size in units of sectors
		*(DWORD*)buff = 1;
		return RES_OK;
	case GET_SECTOR_COUNT:  // Total number of sectors (dummy value here)
		*(DWORD*)buff = 32768;
		return RES_OK;
	default:
		return RES_PARERR;
	}
  /* USER CODE END IOCTL */
}
#endif /* _USE_IOCTL == 1 */

