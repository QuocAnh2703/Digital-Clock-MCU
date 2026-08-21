/*
 * 7-Segment Display Driver
 *
 * SEG  : P0.0 ~ P0.7
 * COM  : P1.9 ~ P1.12
 */

#include "Segment.h"
#include "..\\Driver\\GPIO.h"


/* ============================================================
 * 7-SEGMENT DEFINITIONS
 * ============================================================ */

#define SEG_A   0x01
#define SEG_B   0x02
#define SEG_C   0x04
#define SEG_D   0x08
#define SEG_E   0x10
#define SEG_F   0x20
#define SEG_G   0x40
#define SEG_H   0x80      /* Decimal point */


/* ============================================================
 * NUMBER LOOKUP TABLE
 * ============================================================ */

const uint8_t SEGMENT_TABLE[] =
{
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F,       /* 0 */
    SEG_B | SEG_C,                                       /* 1 */
    SEG_A | SEG_B | SEG_D | SEG_E | SEG_G,               /* 2 */
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_G,               /* 3 */
    SEG_B | SEG_C | SEG_F | SEG_G,                       /* 4 */
    SEG_A | SEG_C | SEG_D | SEG_F | SEG_G,               /* 5 */
    SEG_A | SEG_C | SEG_D | SEG_E | SEG_F | SEG_G,       /* 6 */
    SEG_A | SEG_B | SEG_C,                               /* 7 */
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F |
    SEG_G,                                               /* 8 */
    SEG_A | SEG_B | SEG_C | SEG_D | SEG_F | SEG_G        /* 9 */
};


/* ============================================================
 * DISPLAY STATE
 * ============================================================ */

/*
 * bit 0 = HH tens
 * bit 1 = HH units
 * bit 2 = MM tens
 * bit 3 = MM units
 *
 * 1 = blank
 * 0 = display
 */
volatile uint8_t segment_blank_mask = 0;


/* Current multiplex digit */
static uint8_t com_scan = 0;


/*
 * Display buffer:
 *
 * [0] = HH tens
 * [1] = HH units + DP
 * [2] = MM tens
 * [3] = MM units
 */
uint8_t segment_buff[4];


/* ============================================================
 * DISPLAY HH.MM
 * ============================================================ */

void Digital_DisplayClock(uint16_t hhmm)
{
    uint8_t h;
    uint8_t m;

    h = (uint8_t)(hhmm / 100u);
    m = (uint8_t)(hhmm % 100u);

    /* HH tens */
    segment_buff[0] =
        SEGMENT_TABLE[(h / 10u) % 10u];

    /* HH units + decimal point */
    segment_buff[1] =
        (uint8_t)(
            SEGMENT_TABLE[h % 10u] |
            SEG_H
        );

    /* MM tens */
    segment_buff[2] =
        SEGMENT_TABLE[(m / 10u) % 10u];

    /* MM units */
    segment_buff[3] =
        SEGMENT_TABLE[m % 10u];
}


/* ============================================================
 * DECIMAL DISPLAY
 * ============================================================ */

void Digital_DisplayDEC(uint16_t dec)
{
    Digital_DisplayClock(dec);
}


/* ============================================================
 * HEX DISPLAY
 * ============================================================ */

void Digital_DisplayHEX(uint16_t dec)
{
    segment_buff[3] =
        SEGMENT_TABLE[dec & 0x0Fu];

    dec >>= 4;

    segment_buff[2] =
        SEGMENT_TABLE[dec & 0x0Fu];

    dec >>= 4;

    segment_buff[1] =
        SEGMENT_TABLE[dec & 0x0Fu];

    dec >>= 4;

    segment_buff[0] =
        SEGMENT_TABLE[dec & 0x0Fu];
}


/* ============================================================
 * 7-SEGMENT MULTIPLEX SCAN
 * ============================================================ */

void Digital_Scan(void)
{
    uint8_t pattern;

    /*
     * Disable segments and COM before changing digit.
     * This helps prevent ghosting.
     */
    SN_GPIO0->BCLR = 0xFFu;
    SN_GPIO1->BCLR = (0x0Fu << 9);


    /* Select next digit */
    com_scan++;

    if (com_scan >= 4u)
        com_scan = 0u;


    /* Check blank mask */
    if (segment_blank_mask &
        (uint8_t)(1u << com_scan))
    {
        return;
    }


    /* Get segment pattern */
    pattern = segment_buff[com_scan];


    /* Output segment data before enabling COM */
    SN_GPIO0->BSET = pattern;


    /* Enable selected COM */
    switch (com_scan)
    {
        case 0:
            /* HH tens */
            SN_GPIO1->BSET = (1u << 9);
            break;

        case 1:
            /* HH units */
            SN_GPIO1->BSET = (1u << 10);
            break;

        case 2:
            /* MM tens */
            SN_GPIO1->BSET = (1u << 11);
            break;

        case 3:
            /* MM units */
            SN_GPIO1->BSET = (1u << 12);
            break;

        default:
            break;
    }
}