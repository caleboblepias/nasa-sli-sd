# sd
Implements the required hardware and software for the adafruit MicroSD card breakout board+ (PN: 254) with the STM32F446RE board. The basic components of this system are as follows:
1) Hardware (5V, SCK, MISO, MOSI, and CS pins)
2) SPI driver (leverages HAL)
3) Disk I/O driver (mmc_diskio.c; actions like disk_initialize, disk_read, disk_write, etc.)
4) FatFs middleware (file system layer; f_mount, f_open, f_read, f_write, etc.)
5) Logger layer (implements buffer system, abstracts RW calls)
6) Application level (main.c implementation)

Configuration/Setup Procedure:

1) SPI Initialization
   - PB3: SPI1_SCK, PB4: SP1_MISO, PB5: SPI1_MOSI, PB6: GPIO_Output (label CS, set idle high)
   - Connectivity->SPI1 - Mode: Full-Duplex Master, Hardware NSS Signal: Disable, Prescalar: 256, CPOL: Low, CPHA: 1 Edge, NSS Signal Type: Software
2) FatFs Initialization
   - Middleware->FatFs - Select User-Defined
3) Replace generated user_diskio.c layer with repo version
   - At this point, the FatFs middleware will be generated. Navigate to Middlewares->Third Party->FatFs->src->diskio.c->Properties->C/C++ Build. Select "Exclude resource from build" and Apply and Close.
   - Add mmc_diskio.c to Core->Src. This is now the low-level binding for FatFs.
4) logger.c and logger.h creation
   - These files are used for implementation into user code.
   - Add logger.c to Core->Src and logger.h to Core->Inc.
5) main.c implementation
   - Look at example main.c for reference.
   - Include "logger.h", <stdio.h>, and <string.h>.
   - Create FATFS object fs in USER CODE 0.
   - Follow the example main.c mount -> init -> close -> dismount procedure. logger_close and f_mount(NULL, "", 1) should be called at the very end. f_sync is called with each buffer flush to avoid lost data during a power failure.
  
NOTE: The program is designed to handle 16GB microSD cards, accomodations can be made for adaptability to different card sizes if necessary
