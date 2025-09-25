/* mmc_diskio.c – uese ChaN’s FatFs disk I/O layer for STM32 hardware SPI */

#include "ff_gen_drv.h"
#include "diskio.h"
#include "ff.h"

#include "stm32f4xx_hal.h"
#include "main.h"

#include <stdio.h>

extern UART_HandleTypeDef huart2;


#define SD_LOG(fmt, ...)  do { \
    char buf[128]; \
    int n = snprintf(buf, sizeof(buf), "[SD] " fmt "\r\n", ##__VA_ARGS__); \
    HAL_UART_Transmit(&huart2, (uint8_t*)buf, n, HAL_MAX_DELAY); \
} while(0)

extern SPI_HandleTypeDef hspi1;

#define SD_CS_GPIO_Port GPIOB
#define SD_CS_Pin       GPIO_PIN_6

static BYTE CardType = 0;
static volatile DSTATUS Stat = STA_NOINIT;

Diskio_drvTypeDef MMC_Driver = {
    disk_initialize,
    disk_status,
    disk_read,
#if _USE_WRITE
    disk_write,
#endif
#if _USE_IOCTL
    disk_ioctl,
#endif
};

static void set_spi_prescaler(uint32_t prescaler) {
    hspi1.Init.BaudRatePrescaler = prescaler;
    HAL_SPI_Init(&hspi1);
}


// low level helpers

static void SELECT(void)   { HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_RESET); }
static void DESELECT(void) { HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET); }

static BYTE xchg_spi(BYTE data) {
    BYTE rx;
    HAL_SPI_TransmitReceive(&hspi1, &data, &rx, 1, HAL_MAX_DELAY);
    return rx;
}

static void rcvr_spi_multi(BYTE *buff, UINT btr) {
    while (btr--) {
        *buff++ = xchg_spi(0xFF);
    }
}

static void xmit_spi_multi(const BYTE *buff, UINT btx) {
    while (btx--) {
        xchg_spi(*buff++);
    }
}

// wait until card is ready

static int wait_ready(void) {
    BYTE d;
    UINT tmr = 50000;
    do {
        d = xchg_spi(0xFF);
    } while (d != 0xFF && --tmr);
    return tmr ? 1 : 0;
}

// send command

static BYTE send_cmd(BYTE cmd, DWORD arg) {
    BYTE res;
    BYTE n;

    if (cmd & 0x80) { // ACMD<n> is CMD55 + CMD<n>
        cmd &= 0x7F;
        res = send_cmd(55, 0);
        if (res > 1) return res;
    }

    DESELECT();
    xchg_spi(0xFF);
    SELECT();
    xchg_spi(0xFF);

    // Send command packet
    xchg_spi(0x40 | cmd);
    xchg_spi((BYTE)(arg >> 24));
    xchg_spi((BYTE)(arg >> 16));
    xchg_spi((BYTE)(arg >> 8));
    xchg_spi((BYTE)arg);

    n = 0x01; // Dummy CRC
    if (cmd == 0) n = 0x95; // CMD0 valid CRC
    if (cmd == 8) n = 0x87; // CMD8 valid CRC
    xchg_spi(n);

    // Wait for response
    for (UINT i = 0; i < 10; i++) {
        res = xchg_spi(0xFF);
        if (!(res & 0x80)) break;
    }
    return res;
}

// api for fatfs

DSTATUS disk_initialize(BYTE pdrv) {
	SD_LOG("disk_initialize pdrv=%d", pdrv);
    if (pdrv) return STA_NOINIT;

    set_spi_prescaler(SPI_BAUDRATEPRESCALER_256);

    DESELECT();
    for (int i = 0; i < 10; i++) xchg_spi(0xFF);

    BYTE ty = 0;
    if (send_cmd(0, 0) == 1) {
        if (send_cmd(8, 0x1AA) == 1) {
            BYTE buf[4];
            for (int i = 0; i < 4; i++) buf[i] = xchg_spi(0xFF);
            if (buf[2] == 0x01 && buf[3] == 0xAA) {
                for (UINT tmr = 1000; tmr; tmr--) {
                    if (send_cmd(41 | 0x80, 1UL << 30) == 0) break;
                    HAL_Delay(1);
                }
                if (send_cmd(58, 0) == 0) {
                    BYTE ocr[4];
                    for (int i = 0; i < 4; i++) ocr[i] = xchg_spi(0xFF);
                    ty = (ocr[0] & 0x40) ? 0x0C : 0x04;
                }
            }
        }
    }
    CardType = ty;
    Stat = ty ? 0 : STA_NOINIT;
    DESELECT();

    if (Stat == 0) {
		set_spi_prescaler(SPI_BAUDRATEPRESCALER_4);  // ~21 MHz
		SD_LOG("Switched SPI to high-speed");
	}

    SD_LOG("disk_initialize done, status=%d", Stat);
    return Stat;
}

DSTATUS disk_status(BYTE pdrv) {
    if (pdrv) return STA_NOINIT;
    SD_LOG("disk_status pdrv=%d -> %d", pdrv, Stat);
    return Stat;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, DWORD sector, UINT count) {
	SD_LOG("disk_read sector=%lu count=%u", (unsigned long)sector, count);
    if (pdrv || !count) return RES_PARERR;
    if (Stat & STA_NOINIT) return RES_NOTRDY;

    if (!(CardType & 0x08)) sector *= 512;

    if (count == 1) {
        if (send_cmd(17, sector) == 0) {
            while (xchg_spi(0xFF) != 0xFE);
            rcvr_spi_multi(buff, 512);
            xchg_spi(0xFF); xchg_spi(0xFF);
            count = 0;
        }
    }
    else {
        if (send_cmd(18, sector) == 0) {
            do {
                while (xchg_spi(0xFF) != 0xFE);
                rcvr_spi_multi(buff, 512);
                xchg_spi(0xFF); xchg_spi(0xFF);
                buff += 512;
            } while (--count);
            send_cmd(12, 0);
        }
    }
    DESELECT();
    return count ? RES_ERROR : RES_OK;
}

#if _USE_WRITE
DRESULT disk_write(BYTE pdrv, const BYTE *buff, DWORD sector, UINT count) {
	SD_LOG("disk_write sector=%lu count=%u", (unsigned long)sector, count);
    if (pdrv || !count) return RES_PARERR;
    if (Stat & STA_NOINIT) return RES_NOTRDY;

    if (!(CardType & 0x08)) sector *= 512;

    if (count == 1) {
        if ((send_cmd(24, sector) == 0)) {
            xchg_spi(0xFE);
            xmit_spi_multi(buff, 512);
            xchg_spi(0xFF); xchg_spi(0xFF);
            if ((xchg_spi(0xFF) & 0x1F) == 0x05) {
                while (!wait_ready());
                count = 0;
            }
        }
    }


    DESELECT();
    return count ? RES_ERROR : RES_OK;
}
#endif

#if _USE_IOCTL
DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    if (pdrv) return RES_PARERR;
    if (Stat & STA_NOINIT) return RES_NOTRDY;

    switch (cmd) {
    case CTRL_SYNC:
        return wait_ready() ? RES_OK : RES_ERROR;
    case GET_SECTOR_SIZE:
        *(WORD*)buff = 512;
        return RES_OK;
    case GET_BLOCK_SIZE:
        *(DWORD*)buff = 1;
        return RES_OK;
    case GET_SECTOR_COUNT:
        *(DWORD*)buff = 31250000; // Hard coded value, replace with CSD parsing
        return RES_OK;
    default:
        return RES_PARERR;
    }
}
#endif
