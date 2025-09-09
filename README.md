# sd
This repository implements the required hardware and software for the adafruit MicroSD card breakout board+ (PN: 254) with the STM32F446RE board.

Configuration/Setup Procedure:

1) SPI Initialization
 - PB3: SPI1_SCK, PB4: SP1_MISO, SPI1_MOSI, PB6: GPIO_Output, label CS
 - Connectivity->SPI1 - Mode: Full-Duplex Master, Hardware NSS Signal: Disable, Prescalar: 256, CPOL: Low, CPHA: 1 Edge, NSS Signal Type: Software
2) FatFs Initialization
 - Middleware->FatFs - Select User-Defined
3) Replace generated diskio.c with repo version (either Ctrl-A, Ctrl-V or delete and add)
