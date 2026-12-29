#include <stdint.h>
/* ST-Link RAM readback marker only: no DAC, CV, USB, GPIO or flash operation. */
volatile uint32_t sdk_smoke_marker;
int main(void)
{
    sdk_smoke_marker = UINT32_C(0x53444B31);
    for (;;) {
        __asm volatile ("wfi");
    }
}
