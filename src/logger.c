#include "logger.h"
#include <string.h>
#include <stdio.h>

static FRESULT fr;
static UINT bw;

FRESULT logger_init(Logger *logger, const char *filename) {
    logger->buf_index = 0;
    return f_open(&logger->fil, filename, FA_CREATE_ALWAYS | FA_WRITE);
}

void logger_write(Logger *logger, const char *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        logger->buffer[logger->buf_index++] = data[i];
        if (logger->buf_index >= LOGGER_SECTOR_SIZE) {
            logger_flush(logger);
        }
    }
}

void logger_flush(Logger *logger) {
    if (logger->buf_index > 0) {
        fr = f_write(&logger->fil, logger->buffer, logger->buf_index, &bw);
        if (fr != FR_OK || bw != logger->buf_index) {
            printf("logger_flush failed: %d\r\n", fr);
        }
        f_sync(&logger->fil);
        logger->buf_index = 0;
    }
}

void logger_close(Logger *logger) {
    logger_flush(logger);
    f_close(&logger->fil);
}
