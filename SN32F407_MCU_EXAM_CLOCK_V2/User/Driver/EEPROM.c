#include <SN32F400.h>
#include "EEPROM.h"
#include "Utility.h"

/* SN32F407_EVK: P0.10=SCL0, P0.11=SDA0. EEPROM 7-bit address = 0x50. */
#define EEPROM_ADDR 0x50u
#define EEPROM_SCL  (1u << 10)
#define EEPROM_SDA  (1u << 11)
#define EEPROM_SIG  0xA5u

static void I2C_Delay(void)
{
    UT_DelayNx10us(1); /* ~10 us half period, safe for 100 kHz-class I2C */
}

static void SDA_Low(void)
{
    SN_GPIO0->BCLR = EEPROM_SDA;
    SN_GPIO0->MODE |= EEPROM_SDA;
}

static void SDA_Release(void)
{
    SN_GPIO0->MODE &= ~EEPROM_SDA;
}

static uint8_t SDA_Read(void)
{
    return (SN_GPIO0->DATA & EEPROM_SDA) ? 1u : 0u;
}

static void SCL_Low(void)
{
    SN_GPIO0->BCLR = EEPROM_SCL;
    SN_GPIO0->MODE |= EEPROM_SCL;
}

static void SCL_Release(void)
{
    SN_GPIO0->MODE &= ~EEPROM_SCL;
}

static void I2C_Start(void)
{
    SDA_Release();
    SCL_Release();
    I2C_Delay();
    SDA_Low();
    I2C_Delay();
    SCL_Low();
}

static void I2C_Stop(void)
{
    SDA_Low();
    I2C_Delay();
    SCL_Release();
    I2C_Delay();
    SDA_Release();
    I2C_Delay();
}

static uint8_t I2C_WriteByte(uint8_t data)
{
    uint8_t i;
    uint8_t ack;

    for (i = 0; i < 8; i++)
    {
        if (data & 0x80u) SDA_Release();
        else              SDA_Low();
        I2C_Delay();
        SCL_Release();
        I2C_Delay();
        SCL_Low();
        data <<= 1;
    }

    SDA_Release();
    I2C_Delay();
    SCL_Release();
    I2C_Delay();
    ack = (uint8_t)!SDA_Read();
    SCL_Low();
    return ack;
}

static uint8_t I2C_ReadByte(uint8_t ack)
{
    uint8_t i;
    uint8_t data = 0;

    SDA_Release();
    for (i = 0; i < 8; i++)
    {
        data <<= 1;
        SCL_Release();
        I2C_Delay();
        if (SDA_Read()) data |= 1u;
        SCL_Low();
        I2C_Delay();
    }

    if (ack) SDA_Low();
    else     SDA_Release();
    I2C_Delay();
    SCL_Release();
    I2C_Delay();
    SCL_Low();
    SDA_Release();
    return data;
}

static uint8_t EEPROM_WriteByte(uint8_t mem_addr, uint8_t data)
{
    uint8_t ok;
    I2C_Start();
    ok = I2C_WriteByte((uint8_t)(EEPROM_ADDR << 1));
    if (ok) ok = I2C_WriteByte(mem_addr);
    if (ok) ok = I2C_WriteByte(data);
    I2C_Stop();
    UT_DelayNx10us(500); /* EEPROM internal write cycle ~5 ms */
    return ok;
}

static uint8_t EEPROM_ReadBytes(uint8_t mem_addr, uint8_t *buf, uint8_t len)
{
    uint8_t i;
    uint8_t ok;

    I2C_Start();
    ok = I2C_WriteByte((uint8_t)(EEPROM_ADDR << 1));
    if (ok) ok = I2C_WriteByte(mem_addr);
    if (!ok) { I2C_Stop(); return 0; }

    I2C_Start();
    ok = I2C_WriteByte((uint8_t)((EEPROM_ADDR << 1) | 1u));
    if (!ok) { I2C_Stop(); return 0; }

    for (i = 0; i < len; i++)
        buf[i] = I2C_ReadByte((i + 1u < len) ? 1u : 0u);

    I2C_Stop();
    return 1;
}

void EEPROM_Init(void)
{
    /* Release bus and use input mode for the idle-high state. */
    /* Keep the lines released HIGH; the EVK EEPROM bus should provide pull-ups. */
    SN_GPIO0->MODE &= ~(EEPROM_SCL | EEPROM_SDA);
    SN_GPIO0->DATA |= EEPROM_SCL | EEPROM_SDA;
}

uint8_t EEPROM_SaveAlarm(uint8_t hour, uint8_t minute, uint8_t second)
{
    if (hour > 23u || minute > 59u || second > 59u) return 0;
    if (!EEPROM_WriteByte(0, hour)) return 0;
    if (!EEPROM_WriteByte(1, minute)) return 0;
    if (!EEPROM_WriteByte(2, second)) return 0;
    if (!EEPROM_WriteByte(3, EEPROM_SIG)) return 0;
    return 1;
}

uint8_t EEPROM_LoadAlarm(uint8_t *hour, uint8_t *minute)
{
    uint8_t data[4];

    if (!EEPROM_ReadBytes(0, data, 4))
    {
        *hour = 0;
        *minute = 0;
        return 0;
    }

    if (data[3] != EEPROM_SIG || data[0] > 23u || data[1] > 59u)
    {
        *hour = 0;
        *minute = 0;
        return 0;
    }

    *hour = data[0];
    *minute = data[1];
    return 1;
}
