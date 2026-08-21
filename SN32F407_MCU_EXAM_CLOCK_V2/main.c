/*
 * SN32F407 MCU EXAM - DIGITAL CLOCK / ALARM
 *
 * Board  : SONiX SN32F407_EVK
 * 7SEG   : P0.0~P0.7, COM P1.9~P1.12
 * Keys   : SW3 / SW6 / SW10 / SW16
 * D6     : P3.8 (active LOW)
 * Buzzer : P3.0
 * EEPROM : Software I2C
 */

#include <SN32F400.h>
#include <SN32F400_Def.h>

#include "..\\Driver\\GPIO.h"
#include "..\\Driver\\CT16B0.h"
#include "..\\Driver\\WDT.h"
#include "..\\Driver\\Utility.h"
#include "..\\Driver\\SysTick.h"
#include "..\\Driver\\EEPROM.h"
#include "..\\Module\\Segment.h"

void PFPA_Init(void);
void NotPinOut_GPIO_init(void);

#ifndef SN32F407
#error Please install SONiX.SN32F4_DFP.0.0.18.pack or version >= 0.0.18
#endif

#define PKG SN32F407


/* ============================================================
 * APPLICATION STATE
 * ============================================================ */

typedef enum
{
    MODE_NORMAL = 0,
    MODE_SET_HOUR,
    MODE_SET_MINUTE,
    MODE_ALARM_HOUR,
    MODE_ALARM_MINUTE

} ClockMode_t;

volatile uint8_t hours = 0;
volatile uint8_t minutes = 0;
volatile uint8_t seconds = 0;

volatile uint8_t alarm_hours = 0;
volatile uint8_t alarm_minutes = 0;

volatile ClockMode_t mode = MODE_NORMAL;


/* ============================================================
 * TIMERS
 * ============================================================ */

static uint32_t last_second_ms = 0;
static uint32_t last_blink_ms = 0;
static uint32_t last_activity_ms = 0;
static uint32_t beep_until_ms = 0;
static uint32_t alarm_until_ms = 0;
static uint32_t last_key_scan_ms = 0;

static uint8_t blink_state = 1;
static uint8_t last_display_blink_state = 1;


/* ============================================================
 * KEYS
 * ============================================================ */

#define KEY_SW3   0x01
#define KEY_SW6   0x02
#define KEY_SW10  0x04
#define KEY_SW16  0x08


/* ============================================================
 * KEYPAD
 * ============================================================ */

static uint8_t Keypad_ReadRaw(void)
{
    uint8_t raw = 0;
    uint8_t col_a;
    uint8_t col_b;

    /* Phase A: P2.4 LOW */
    SN_GPIO2->DATA |= (1u << 7);
    SN_GPIO2->DATA &= ~(1u << 4);

    UT_DelayNx10us(1);

    col_a = (uint8_t)(SN_GPIO1->DATA &
                      ((1u << 4) | (1u << 7)));

    if ((col_a & (1u << 4)) == 0)
        raw |= KEY_SW3;

    if ((col_a & (1u << 7)) == 0)
        raw |= KEY_SW16;

    /* Phase B: P2.7 LOW */
    SN_GPIO2->DATA |= (1u << 4);
    SN_GPIO2->DATA &= ~(1u << 7);

    UT_DelayNx10us(1);

    col_b = (uint8_t)(SN_GPIO1->DATA &
                      ((1u << 4) | (1u << 5)));

    if ((col_b & (1u << 4)) == 0)
        raw |= KEY_SW6;

    if ((col_b & (1u << 5)) == 0)
        raw |= KEY_SW10;

    /* Return columns to idle HIGH */
    SN_GPIO2->DATA |= (1u << 4) | (1u << 7);

    return raw;
}


static uint8_t Keypad_GetEvent(void)
{
    static uint8_t last_raw = 0;
    static uint8_t stable_raw = 0;
    static uint8_t stable_count = 0;

    uint8_t raw;
    uint8_t event;

    raw = Keypad_ReadRaw();

    if (raw == last_raw)
    {
        if (stable_count < 20)
            stable_count++;
    }
    else
    {
        stable_count = 0;
        last_raw = raw;
    }

    if (stable_count == 20 && raw != stable_raw)
    {
        event = (uint8_t)(raw & (uint8_t)~stable_raw);
        stable_raw = raw;
        return event;
    }

    if (raw == 0 && stable_raw != 0)
        stable_raw = 0;

    return 0;
}


/* ============================================================
 * BLINK CONTROL
 * ============================================================ */

static void Blink_Reset(uint32_t now_ms)
{
    blink_state = 1;
    last_blink_ms = now_ms;

    segment_blank_mask = 0;
    last_display_blink_state = 1;
}


/* ============================================================
 * BEEP
 * ============================================================ */

static void Beep_Start(uint32_t now_ms)
{
    beep_until_ms = now_ms + 300u;
}


/* ============================================================
 * ALARM
 * ============================================================ */

static void Alarm_Start(uint32_t now_ms)
{
    alarm_until_ms = now_ms + 5000u;
}


static void Alarm_Stop(void)
{
    alarm_until_ms = 0;
    CT16B0_BuzzerPWM(0);
}


/* ============================================================
 * KEY PROCESSING
 * ============================================================ */

static void Process_Key(uint8_t key, uint32_t now_ms)
{
    if (!key)
        return;

    last_activity_ms = now_ms;
    Beep_Start(now_ms);


    /* SW3: clock setting */
    if (key & KEY_SW3)
    {
        if (mode == MODE_NORMAL)
            mode = MODE_SET_HOUR;
        else if (mode == MODE_SET_HOUR)
            mode = MODE_SET_MINUTE;
        else if (mode == MODE_SET_MINUTE)
            mode = MODE_NORMAL;
        else
            return;

        Blink_Reset(now_ms);
    }


    /* SW16: alarm setting */
    if (key & KEY_SW16)
    {
        if (mode == MODE_NORMAL)
        {
            mode = MODE_ALARM_HOUR;
            Blink_Reset(now_ms);
        }
        else if (mode == MODE_ALARM_HOUR)
        {
            mode = MODE_ALARM_MINUTE;
            Blink_Reset(now_ms);
        }
        else if (mode == MODE_ALARM_MINUTE)
        {
            EEPROM_SaveAlarm(
                alarm_hours,
                alarm_minutes,
                0
            );

            mode = MODE_NORMAL;
            Blink_Reset(now_ms);
        }
        else
        {
            return;
        }
    }


    /* SW6: increase */
    if (key & KEY_SW6)
    {
        if (mode == MODE_SET_HOUR)
        {
            if (hours >= 23)
                hours = 0;
            else
                hours++;
        }
        else if (mode == MODE_SET_MINUTE)
        {
            if (minutes >= 59)
                minutes = 0;
            else
                minutes++;
        }
        else if (mode == MODE_ALARM_HOUR)
        {
            if (alarm_hours >= 23)
                alarm_hours = 0;
            else
                alarm_hours++;
        }
        else if (mode == MODE_ALARM_MINUTE)
        {
            if (alarm_minutes >= 59)
                alarm_minutes = 0;
            else
                alarm_minutes++;
        }
    }


    /* SW10: decrease */
    if (key & KEY_SW10)
    {
        if (mode == MODE_SET_HOUR)
        {
            if (hours == 0)
                hours = 23;
            else
                hours--;
        }
        else if (mode == MODE_SET_MINUTE)
        {
            if (minutes == 0)
                minutes = 59;
            else
                minutes--;
        }
        else if (mode == MODE_ALARM_HOUR)
        {
            if (alarm_hours == 0)
                alarm_hours = 23;
            else
                alarm_hours--;
        }
        else if (mode == MODE_ALARM_MINUTE)
        {
            if (alarm_minutes == 0)
                alarm_minutes = 59;
            else
                alarm_minutes--;
        }
    }
}


/* ============================================================
 * CLOCK
 * ============================================================ */

static void Update_Clock(uint32_t now_ms)
{
    if ((uint32_t)(now_ms - last_second_ms) < 1000u)
        return;

    last_second_ms += 1000u;

    seconds++;

    if (seconds >= 60)
    {
        seconds = 0;
        minutes++;

        if (minutes >= 60)
        {
            minutes = 0;
            hours++;

            if (hours >= 24)
                hours = 0;
        }
    }

    if (seconds == 0 &&
        hours == alarm_hours &&
        minutes == alarm_minutes)
    {
        Alarm_Start(now_ms);
    }
}


/* ============================================================
 * BLINK
 * ============================================================ */

static void Update_Blink(uint32_t now_ms)
{
    if ((uint32_t)(now_ms - last_blink_ms) >= 500u)
    {
        last_blink_ms += 500u;
        blink_state = (uint8_t)!blink_state;
    }
}


/* ============================================================
 * TIMEOUT
 * ============================================================ */

static void Update_Timeout(uint32_t now_ms)
{
    if (mode == MODE_NORMAL)
        return;

    if ((uint32_t)(now_ms - last_activity_ms) >= 30000u)
    {
        mode = MODE_NORMAL;

        Beep_Start(now_ms);
        Blink_Reset(now_ms);
    }
}


/* ============================================================
 * D6 INDICATOR
 * ============================================================ */

static void Update_Indicators(void)
{
    if (mode == MODE_ALARM_HOUR ||
        mode == MODE_ALARM_MINUTE)
    {
        if (blink_state)
            SN_GPIO3->DATA &= ~(1u << 8);
        else
            SN_GPIO3->DATA |= (1u << 8);
    }
    else
    {
        SN_GPIO3->DATA |= (1u << 8);
    }
}


/* ============================================================
 * BUZZER
 * ============================================================ */

static void Update_Buzzer(uint32_t now_ms)
{
    uint32_t elapsed;

    /* Alarm buzzer */
    if (alarm_until_ms != 0u)
    {
        if ((int32_t)(now_ms - alarm_until_ms) >= 0)
        {
            Alarm_Stop();
            return;
        }

        elapsed = 5000u - (alarm_until_ms - now_ms);

        if ((elapsed % 1000u) < 500u)
            CT16B0_BuzzerPWM(1);
        else
            CT16B0_BuzzerPWM(0);

        return;
    }


    /* Button beep */
    if ((int32_t)(beep_until_ms - now_ms) > 0)
    {
        CT16B0_BuzzerPWM(1);
    }
    else
    {
        beep_until_ms = 0;
        CT16B0_BuzzerPWM(0);
    }
}


/* ============================================================
 * DISPLAY
 * ============================================================ */

static void Update_Display(void)
{
    uint16_t value;

    if (mode == MODE_ALARM_HOUR ||
        mode == MODE_ALARM_MINUTE)
    {
        value = (uint16_t)(
            alarm_hours * 100u +
            alarm_minutes
        );
    }
    else
    {
        value = (uint16_t)(
            hours * 100u +
            minutes
        );
    }

    Digital_DisplayClock(value);

    if (blink_state != last_display_blink_state)
    {
        last_display_blink_state = blink_state;

        if (blink_state)
        {
            segment_blank_mask = 0x00;
        }
        else if (mode == MODE_SET_HOUR ||
                 mode == MODE_ALARM_HOUR)
        {
            segment_blank_mask = 0x03;
        }
        else if (mode == MODE_SET_MINUTE ||
                 mode == MODE_ALARM_MINUTE)
        {
            segment_blank_mask = 0x0C;
        }
        else
        {
            segment_blank_mask = 0x00;
        }
    }

    if (mode == MODE_NORMAL)
    {
        segment_blank_mask = 0x00;
        last_display_blink_state = blink_state;
    }
}


/* ============================================================
 * BOARD IO
 * ============================================================ */

static void Board_IO_Init(void)
{
    /* Keypad columns */
    SN_GPIO2->MODE |=
        (1u << 4) |
        (1u << 7);

    SN_GPIO2->DATA |=
        (1u << 4) |
        (1u << 7);

    /* Keypad rows */
    SN_GPIO1->MODE &=
        ~(
            (1u << 4) |
            (1u << 5) |
            (1u << 7)
         );

    /* Pull-up */
    SN_GPIO1->CFG |=
        (0x2u << 8) |
        (0x2u << 10) |
        (0x2u << 14);

    /* D6 */
    SN_GPIO3->MODE |= (1u << 8);

    /* D6 OFF - active LOW */
    SN_GPIO3->DATA |= (1u << 8);
}


/* ============================================================
 * MAIN
 * ============================================================ */

int main(void)
{
    uint32_t now_ms;

    SystemInit();
    SystemCoreClockUpdate();

    PFPA_Init();
    NotPinOut_GPIO_init();

    SN_SYS0->EXRSTCTRL_b.RESETDIS = 0;

    GPIO_Init();
    Board_IO_Init();
    WDT_Init();

    EEPROM_Init();

    EEPROM_LoadAlarm(
        (uint8_t *)&alarm_hours,
        (uint8_t *)&alarm_minutes
    );

    SysTick_Init();

    CT16B0_Init();
    CT16B0_BuzzerPWM(0);

    Digital_DisplayClock(0);
    segment_blank_mask = 0;

    last_second_ms = g_ms;
    last_blink_ms = g_ms;
    last_activity_ms = g_ms;
    last_key_scan_ms = g_ms;

    blink_state = 1;
    last_display_blink_state = 1;


    while (1)
    {
        __WDT_FEED_VALUE;

        now_ms = g_ms;


        /* Keypad */
        if ((uint32_t)(now_ms - last_key_scan_ms) >= 1u)
        {
            last_key_scan_ms = now_ms;

            Process_Key(
                Keypad_GetEvent(),
                now_ms
            );
        }


        /* Clock */
        Update_Clock(now_ms);


        /* Blink */
        Update_Blink(now_ms);


        /* Setup timeout */
        Update_Timeout(now_ms);


        /* D6 */
        Update_Indicators();


        /* Buzzer */
        Update_Buzzer(now_ms);


        /* 7-segment display */
        Update_Display();
    }
}


/* ============================================================
 * GPIO PACKAGE CONFIGURATION
 * ============================================================ */

void NotPinOut_GPIO_init(void)
{
#if (PKG == SN32F405)

    SN_GPIO0->CFG = 0x00A008AA;
    SN_GPIO1->CFG = 0x000000AA;
    SN_GPIO3->CFG = 0x0002AAAA;

#elif (PKG == SN32F403)

    SN_GPIO0->CFG = 0x00A000AA;
    SN_GPIO1->CFG = 0x000000AA;
    SN_GPIO2->CFG = 0x000A82AA;
    SN_GPIO3->CFG = 0x0000AAA8;

#endif
}


/* ============================================================
 * HARDFAULT
 * ============================================================ */

void HardFault_Handler(void)
{
    NVIC_SystemReset();
}