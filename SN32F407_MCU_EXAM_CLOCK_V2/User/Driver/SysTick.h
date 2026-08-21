#ifndef __SN32F400_SYSTICK_H
#define __SN32F400_SYSTICK_H
#include <SN32F400.h>
#include <SN32F400_Def.h>
#define SYSTICK_IRQ INTERRUPT_METHOD
#define __SYSTICK_CLEAR_COUNTER_AND_FLAG SysTick->CTRL |= SysTick_CTRL_COUNTFLAG_Msk;
extern volatile uint32_t g_ms;
void SysTick_Init(void);
void SysTick_ConfigTime(uint32_t ms);
#endif
