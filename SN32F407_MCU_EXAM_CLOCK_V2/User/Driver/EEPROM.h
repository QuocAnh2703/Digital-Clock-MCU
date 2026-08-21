#ifndef __EEPROM_H
#define __EEPROM_H
#include <stdint.h>
void EEPROM_Init(void);
uint8_t EEPROM_SaveAlarm(uint8_t hour, uint8_t minute, uint8_t second);
uint8_t EEPROM_LoadAlarm(uint8_t *hour, uint8_t *minute);
#endif
