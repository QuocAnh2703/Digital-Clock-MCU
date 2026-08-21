#include <SN32F400.h>
#include "CT16.h"
#include "CT16B0.h"

void CT16B0_Init(void)
{
    uint32_t period;

    __CT16B0_ENABLE;
    __CT16B0_CLKSEL_HCLK;
    SN_GPIO3->MODE |= (1u << 0);
    SN_GPIO3->DATA &= ~(1u << 0);
    SystemCoreClockUpdate();

    /* ~2 kHz audible PWM. */
    period = SystemCoreClock / 2000u;
    if (period < 10u) period = 10u;
    period -= 1u;

    /* Edge-aligned up-counting, timer mode. */
    SN_CT16B0->TMRCTRL = 0;
    SN_CT16B0->CNTCTRL = mskCT16_CTM_TIMER;
    SN_CT16B0->MR9 = period;
    SN_CT16B0->MR0 = period / 2u;

    /* MR9 defines the PWM cycle length and resets TC. */
    SN_CT16B0->MCTRL = mskCT16_MR9RST_EN;

    /* PWM0 on P3.0, PWM mode 1, output enabled. */
    SN_CT16B0->EM = mskCT16_EM0_LOW | mskCT16_EMC0_LOW;
    SN_CT16B0->PWMCTRL = mskCT16_PWM0EN_EN |
                         mskCT16_PWM0MODE_1 |
                         mskCT16_PWM0IOEN_EN;

    SN_CT16B0->TMRCTRL = mskCT16_CRST;
    while (SN_CT16B0->TMRCTRL & mskCT16_CRST) { }
    SN_CT16B0->TMRCTRL = mskCT16_CEN_EN;
}

void CT16B0_BuzzerPWM(uint8_t enable)
{
    if (enable)
    {
        SN_CT16B0->PWMCTRL &= ~(3u << 4);
        SN_CT16B0->PWMCTRL |= mskCT16_PWM0EN_EN |
                              mskCT16_PWM0MODE_1 |
                              mskCT16_PWM0IOEN_EN;
    }
    else
    {
        SN_CT16B0->PWMCTRL &= ~mskCT16_PWM0EN_EN;
        SN_CT16B0->EM = mskCT16_EM0_LOW | mskCT16_EMC0_LOW;
    }
}

void CT16B0_NvicEnable(void)
{
    NVIC_ClearPendingIRQ(CT16B0_IRQn);
    NVIC_EnableIRQ(CT16B0_IRQn);
}

void CT16B0_NvicDisable(void)
{
    NVIC_DisableIRQ(CT16B0_IRQn);
}

void CT16B0_IRQHandler(void)
{
    SN_CT16B0->IC = 0xffffffff;
}
