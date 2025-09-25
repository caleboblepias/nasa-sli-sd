#ifndef LOGGER_H
#define LOGGER_H

#include "ff.h"
#include <stddef.h>
#include <stdint.h>

#define LOGGER_SECTOR_SIZE 512

typedef struct {
    FIL fil;
    char buffer[LOGGER_SECTOR_SIZE];
    uint16_t buf_index;
} Logger;

FRESULT logger_init(Logger *logger, const char *filename);
void    logger_write(Logger *logger, const char *data, size_t len);
void    logger_flush(Logger *logger);
void    logger_close(Logger *logger);

#endif
