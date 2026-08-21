#include "SysTick.h"
#include "..\\Module\\Segment.h"

volatile uint32_t g_ms = 0;

void SysTick_Init(void)
{
    SystemCoreClockUpdate();
    SysTick_ConfigTime(1); /* 1 ms */
    __SYSTICK_CLEAR_COUNTER_AND_FLAG;
    SysTick->CTRL = 0x7;   /* enable timer + interrupt */
}

void SysTick_ConfigTime(uint32_t ms)
{
    uint32_t ticks = SystemCoreClock * ms / 1000u;
    if (ticks > 0x1000000UL)
        SysTick->LOAD = SysTick_LOAD_RELOAD_Msk;
    else
        SysTick->LOAD = ticks - 1u;
    SysTick->VAL = 0UL;
}

void SysTick_Handler(void)
{
    __SYSTICK_CLEAR_COUNTER_AND_FLAG;
    g_ms++;
    Digital_Scan();
}
