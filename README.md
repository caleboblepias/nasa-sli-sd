# sd
Implements the required hardware and software for the adafruit MicroSD card breakout board+ (PN: 254) with the STM32F446RE board.

Configuration/Setup Procedure:

1) SPI Initialization
   - PB3: SPI1_SCK, PB4: SP1_MISO, PB5: SPI1_MOSI, PB6: GPIO_Output (label CS, set idle high)
   - Connectivity->SPI1 - Mode: Full-Duplex Master, Hardware NSS Signal: Disable, Prescalar: 256, CPOL: Low, CPHA: 1 Edge, NSS Signal Type: Software
2) FatFs Initialization
   - Middleware->FatFs - Select User-Defined
3) Replace generated user_diskio.c with repo version
   - At this point, the FatFs middleware will be generated. Navigate to FATFS->Target->user_diskio.c.
   - IMPORTANT: Do not copy the entire repo version into the file; 1) this code was developed on a F103RB and 2) careful consideration must be taken to ensure future code generation does not overwrite this file.
   - Include "SD.h". This will be implemented in the next step.
   - For USER_initialize, USER_read, USER_write, and USER_ioctl (USER_status does not need to change), copy and paste the repo's user_diskio.c code in the respective /* USER CODE BEGIN ... */ /* USER CODE END ... */ sections.
4) SD.c and SD.h creation
   - These files provide the necessary helper functions for user_diskio.c.
   - Add SD.c to Core->Src and SD.h to Core->Inc.
