/******************************************************************************
 * 
 * Copyright 2017 karawin (http://www.karawin.fr)
 *
*******************************************************************************/

#pragma once

#include "esp_system.h"
#include "audio_renderer.h"
#include "sdkconfig.h"

//define for bit array options
#define T_THEME 	1
#define NT_THEME	0xFE
#define T_PATCH 	2
#define NT_PATCH	0xFD
#define T_LED		4
#define NT_LED		0xFB
#define T_LEDPOL	8
#define NT_LEDPOL	0xF7
#define T_LOGTEL	0x10
#define NT_LOGTEL	0xEF
#define T_WOLFSSL	0x60
#define NT_WOLFSSL	0x9F
#define S_WOLFSSL	0x5 //Shift right 
//define for bit array options32
#define T_DDMM		1
#define NT_DDMM		0xFE
#define T_ROTAT		2
#define NT_ROTAT	0xFD
#define T_ENC0		4
#define NT_ENC0		0xFB
#define T_ENC1		8
#define NT_ENC1		0xF7
#define T_WIFIAUTO	0x10
#define NT_WIFIAUTO 0xEF
#define T_TOGGLETIME  0x20
#define NT_TOGGLETIME 0xDF

#define APMODE		0
#define STA1		1
#define STA2		2
#define SSIDLEN		32
#define PASSLEN		64
#define HOSTLEN		24
#define USERAGLEN	38
#define BTHOSTLEN	32
#define BTPASSLEN	16

#define DISPLAY_PALETTE_MAGIC 0x50414C31
#define AUDIO_METER_SETTINGS_MAGIC 0xA7
#define ENCODER_PULL_SETTINGS_MAGIC 0xA55A
#define DEEP_SLEEP_SETTINGS_MAGIC 0xD351A55A
#define BATTERY_SETTINGS_MAGIC 0xBA771E55
#define ENC_PULL_NONE 0
#define ENC_PULL_UP 1
#define ENC_PULL_DOWN 2
typedef enum {
	DISPLAY_COLOR_HEADER_BACKGROUND,
	DISPLAY_COLOR_HEADER_TEXT,
	DISPLAY_COLOR_BODY_TEXT,
	DISPLAY_COLOR_BLACK,
	DISPLAY_COLOR_WHITE,
	DISPLAY_COLOR_STATUS_TEXT,
	DISPLAY_COLOR_STATION_SECOND,
	DISPLAY_COLOR_TITLE_FIRST,
	DISPLAY_COLOR_TITLE_SECOND,
	DISPLAY_COLOR_VOLUME_TEXT,
	DISPLAY_COLOR_VOLUME_FRAME,
	DISPLAY_COLOR_VOLUME_FILL,
	DISPLAY_COLOR_TIME_TEXT,
	DISPLAY_COLOR_PROGRESS_FRAME,
	DISPLAY_COLOR_PROGRESS_FILL,
	DISPLAY_COLOR_BATTERY_LOW,
	DISPLAY_COLOR_BATTERY_HIGH,
	DISPLAY_COLOR_COUNT
} display_color_id_t;

struct device_settings {
	uint16_t cleared; 		// 0xAABB if initialized
	uint8_t dhcpEn1;
	uint8_t ipAddr1[4];
	uint8_t mask1[4];
	uint8_t gate1[4];
	uint8_t dhcpEn2;		
	uint8_t ipAddr2[4];		
	uint8_t mask2[4];		
	uint8_t gate2[4];			
	char ssid1[SSIDLEN]; 
	char ssid2[SSIDLEN]; 
	char pass1[PASSLEN];	
	char pass2[PASSLEN];
	char BTname[BTHOSTLEN]; // bluetooth name
	char BTpass[BTPASSLEN]; // bluetooth pass	
	uint8_t current_ap; // 0 = AP mode, else STA mode: 1 = ssid1, 2 = ssid2
	uint8_t vol;
	int8_t treble;
	uint8_t bass;
	int8_t freqtreble;
	uint8_t freqbass;
	uint8_t spacial;
	uint16_t currentstation;  // 
	uint8_t autostart; // 0: stopped, 1: playing
	uint8_t i2sspeed; // 0 = 48kHz, 1 = 96kHz, 2 = 128kHz
	uint32_t uartspeed; // serial baud
	uint8_t options;  // bit0:0 theme ligth blue, 1 Dark brown, bit1: 0 patch load  1 no patch, bit2: O blink led  1 led on On play, bit3:led polarity 0 normal 1 reverse, bit 4: log syst on telnet,
	// bit 5&6: log wolfssl  OFF(0)  ERROR&INFO(1) ENTER&LEAVE(2)  OTHER_LOG(3)
	// bit7: BT speaker mode (see IS_RADIO)
	char ua[USERAGLEN]; // user agent
	int8_t tzoffsetm; //timezone offset (minutes)
	int8_t tzoffseth; //timezone offset	(hour)
// esp32
	output_mode_t audio_output_mode; // 
	uint8_t trace_level;
	uint8_t lcd_type; // the lcd in use
	uint8_t led_gpio; // the gpio of the led
	uint8_t led_brightness; // the backlight brightness in percent
	uint32_t filler;	// timeout in seconds to switch off the lcd. 0 = no timeout
	uint8_t options32;	// bit0:0 = MMDD, 1 = DDMM  in the time display, bit1: 0= lcd without rotation  1 = lcd rotated 180
						// bit 2: Half step of encoder0, bit3: Half step of encoder1, bit4: wifi auto reconnect
						// bit5: TOGGLE time or main screen, bits6&7: legacy shared encoder pull setting
	char hostname[HOSTLEN];
	char ota_server_ip[20];
	uint32_t tp_calx;
	uint32_t tp_caly;
	uint8_t tp_press;
	bool sOTA; // Pin for OTA active or not
	uint32_t display_palette_magic;
	uint32_t display_palette[DISPLAY_COLOR_COUNT];
	uint8_t fav; // favorite station
	uint8_t audio_meter_settings_magic; // valid only when equal to AUDIO_METER_SETTINGS_MAGIC
	uint8_t audio_meter_show; // 1 = show, 0 = hide; defaults to show when settings magic is invalid
	uint8_t encoder_pull0; // 0 = none, 1 = pull-up, 2 = pull-down
	uint8_t encoder_pull1;
	uint16_t encoder_pull_magic; // valid only when equal to ENCODER_PULL_SETTINGS_MAGIC
	uint32_t deep_sleep_idle_minutes;
	uint32_t deep_sleep_wake_minutes;
	uint32_t deep_sleep_settings_magic;
	uint16_t battery_multiplier100;
	uint16_t battery_empty_mv;
	uint16_t battery_full_mv;
	uint32_t battery_settings_magic;
};// Device_Settings;

struct shoutcast_info {
	char domain[73]; //url
	char file[116];  //path
	char name[64];
	int8_t ovol; // offset volume
	uint16_t port;	//port
};

extern struct device_settings* g_device;

void partitions_init(void);
void copyDeviceSettings();
void restoreDeviceSettings();
bool eeSetData(int address, void* buffer, int size);
bool eeSetData1(int address, void* buffer, int size);
void eeErasesettings(void);
void eeEraseAll();
void saveStation(struct shoutcast_info *station, uint16_t position);
void saveMultiStation(struct shoutcast_info *station, uint16_t position, uint8_t number);
void eeEraseStations(void);
struct shoutcast_info* getStation(uint8_t position);
void saveDeviceSettings(struct device_settings *settings);
void saveDeviceSettingsVolume(struct device_settings *settings);
void initDeviceDisplayPalette(void);
struct device_settings* getDeviceSettings();
struct device_settings* getDeviceSettingsSilent();

extern void* kmalloc(size_t memorySize);
extern void* kcalloc(size_t elementCount, size_t elementSize);

// Protect: html page is password protected.
void setProtect(bool);
bool getProtect();