/******************************************************************************
 * 
 * Copyright 2018 karawin (http://www.karawin.fr)
 *
*******************************************************************************/
#ifndef INTERFACE_H
#define INTERFACE_H
#include "esp_log.h"
#ifndef CONFIG_NO_TELNET
#include "telnet.h"
#endif
#include "addon.h"
#include "KaRadio_version.h"

// need this for ported soft to esp32
#define ESP32_IDF

#define PSTR(s) (s)
#define MAXDATAT	 256


uint32_t checkUart(uint32_t speed);
extern unsigned short adcdiv;	
extern int8_t clientOvol;
void switchCommand(void );
void checkCommand(int size, char* s);
esp_log_level_t getLogLevel();
void setLogLevel(esp_log_level_t level);
void wifiConnectMem();
char* webInfo();
char* webList(int id);
uint16_t getCurrentStation();
void setCurrentStation( uint16_t vol);
void clientVol(char *s);
uint8_t getLedGpio();
void setLedGpio(uint8_t val);
void initLcdTimeouts();
uint32_t getLcdOut();
uint32_t getLcdStop();
bool getAutoWifi(void);
void setAutoWifi();
int8_t get_rssi(void);
void initBatterySettings(void);
uint16_t getBatteryMultiplier100(void);
uint16_t getBatteryEmptyMv(void);
uint16_t getBatteryFullMv(void);
void fmSeekUp();
void fmSeekDown();
void fmVol(char* tmp);
void fmMute();
void fmUnmute();
void setDdmm(uint8_t dm);
uint8_t getDdmm();
void setRotat(uint8_t dm);
uint8_t getRotat();
void setHostname(char* s);
#ifndef CONFIG_NO_TELNET
#define kprintf(fmt, ...) do {    \
		telnetWrite(printf(fmt, ##__VA_ARGS__),fmt, ##__VA_ARGS__); \
		addonParse(fmt, ##__VA_ARGS__);\
	} while (0)
#else
#define kprintf(fmt, ...) do {    \
		addonParse(fmt, ##__VA_ARGS__);\
	} while (0)
#endif



int lkprintf(const char *format, va_list ap);
	
#endif
		