#ifndef PAPAYA_CLOCK_CONFIG_H
#define PAPAYA_CLOCK_CONFIG_H
#ifdef PAPAYA_RT_CLOCK
#define CORE_HZ 100000000u
#define APB2_HZ 100000000u
#define TIM5_HZ 100000000u
#define CV_COPY_CYCLES 1000u
#define SPI_DAC_BR (2u<<3)
#define SPI_NOR_BR (4u<<3)
#define SPI_DISPLAY_BR (1u<<3)
#else
#define CORE_HZ 16000000u
#define APB2_HZ 16000000u
#define TIM5_HZ 16000000u
#define CV_COPY_CYCLES 1600u
#define SPI_DAC_BR 0u
#define SPI_NOR_BR (2u<<3)
#define SPI_DISPLAY_BR 0u
#endif
#endif
