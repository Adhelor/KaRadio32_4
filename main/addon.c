/******************************************************************************
 *
 * Copyright 2017 karawin (http://www.karawin.fr)
 *
 *******************************************************************************/

#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>
#include "driver/timer.h"
#include "esp_sleep.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/rtc_io.h"
#include "soc/rtc_io_periph.h"
#include "nvs.h"
#include "ClickEncoder.h"
#include "ClickButtons.h"
#include "ClickJoystick.h"
#include "app_main.h"
#include "gpio.h"
#include "webclient.h"
#include "webserver.h"
#include "interface.h"
#include "audio_renderer.h"
#include "audio_player.h"
#include "addon.h"
#include "custom.h"
#include "esp_wifi.h"
#if defined(CONFIG_DISPLAY_TYPE_ALL)
#include "u8g2_esp32_hal.h"
#include "addonu8g2.h"
#include "ucg_esp32_hal.h"
#include "addonucg.h"
#elif defined(CONFIG_DISPLAY_TYPE_MONO)
#include "u8g2_esp32_hal.h"
#include "addonu8g2.h"
#elif defined(CONFIG_DISPLAY_TYPE_COLOR)
#include "ucg_esp32_hal.h"
#include "addonucg.h"
#elif defined(CONFIG_DISPLAY_TYPE_LVGL)
#include "addonlvgl.h"
#endif
#include "app_main.h"
#include "ntp.h"
#include "eeprom.h"
#ifndef CONFIG_NO_XPT2046
#include "xpt2046.h"
#endif
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
#include <driver/adc.h>
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "driver/pulse_cnt.h"
#else
#include "esp_adc_cal.h"
#include "driver/pcnt.h"
#endif
#include "freertos/task.h"
#include "freertos/FreeRTOS.h"
#if CONFIG_BT_SPEAKER_MODE
#include "bt_app_av.h"
#include "bt_speaker.h"
#include "esp_bt_main.h"
#include "esp_bt.h"
#endif
#define TAG "addon"
#define PCNT_UNIT_ENCODER0 PCNT_UNIT_0 // PCNT unit for encoder 0
#define PCNT_UNIT_ENCODER1 PCNT_UNIT_1 // PCNT unit for encoder 1

// --- repeat thresholds ---
#define RPTTRESHOLD pdMS_TO_TICKS(300) // delay for repeat
#define SHREPEAT pdMS_TO_TICKS(25)	   // short/faster repeat
#define LOREPEAT pdMS_TO_TICKS(100)	   // long/slower repeat
#define UCG_FAST_REFRESH_INTERVAL_MS 30
static TickType_t rptInterval = 0;	   // repeat interval timer
RTC_DATA_ATTR struct timeval sleep_enter_time;

static void evtClearScreen();
static void evtScreen(typelcmd value);

// second before time display in stop state
#define DTIDLE 60

bool _isRadio = true;
bool _reboot = false;
#define isColor (lcd_type & LCD_COLOR)
const char *stopped = "STOPPED";

// IR / transient string buffer used for numeric displays (PIN, numbers)
char irStr[16];
// Dedicated buffer to show OTA PIN without interfering with IR numeric input
char otaPinStr[16];
xQueueHandle event_ir = NULL;
xQueueHandle event_lcd = NULL;
static uint32_t ir_event_count = 0; // Counter for IR events received
static bool ir_loop_called = false; // Flag to track if irLoop has been called

// Store last 3 IR events for diagnostics
#define IR_EVENT_LOG_SIZE 3
static ir_event_log_t ir_event_log[IR_EVENT_LOG_SIZE] = {0};
static uint8_t ir_event_log_idx = 0;
#if defined(CONFIG_DISPLAY_TYPE_ALL) || defined(CONFIG_DISPLAY_TYPE_MONO)
u8g2_t u8g2; // a structure which will contain all the data for one display
#endif
#if defined(CONFIG_DISPLAY_TYPE_ALL) || defined(CONFIG_DISPLAY_TYPE_COLOR)
ucg_t ucg;
#endif
uint8_t lcd_type;
static xTaskHandle pxTaskLcd;
// list of screen
typedef enum typeScreen
{
	smain,
	svolume,
	sstation,
	snumber,
	sdisplay,
	sprogress,
	stime,
	smenu,
	sbrightness,
	snull
} typeScreen;
static typeScreen stateScreen = snull;
static typeScreen defaultStateScreen = smain;
static typeScreen menuReturnScreen = smain;
static TickType_t menuLastActivity = 0;
static uint8_t menuSelection = 0;
static bool menuActive = false;
static bool menuAdjustBrightness = false;
static bool menuWaitForLongPressRelease = false;
static bool menuButtonPressed = false;
static typeScreen heldRotateScreen = snull;
static Encoder_t *heldRotateEncoder = NULL;
static TickType_t deepSleepLastActivity = 0;
// state of the transient screen
static uint8_t mTscreen = MTNEW; // 0 dont display, 1 display full, 2 display variable part

static bool playable = true;
static uint16_t volume;
static int16_t futurNum = 0; // the number of the wanted station

static unsigned timerScreen = 0;
static unsigned timerScroll = 0;
static unsigned timerLcdOut = 0;
// static unsigned timer1s = 0;

static unsigned timein = 0;
static struct tm *dt;
time_t timestamp = 0;
static bool syncTime = false;
static bool itAskStime = false; // start the time display
static uint8_t itLcdOut = 0;
// static bool itAskSsecond = false; // start the time display
static bool state = false; // start stop on Ok key
#if CONFIG_BT_SPEAKER_MODE
extern bool bt_connected;
#else
bool bt_connected = false;
#endif
#define RUN_STATE (state | bt_connected)

gpio_num_t bl_gpio = GPIO_NONE;

// OTA progress state
static int ota_progress_percent = -1;
extern bool _inAPmode;
#define itAskTime (!syncTime && !_inAPmode)
// set OTA progress: percent 0..100, -1 to clear
void setOtaProgress(int percent)
{
	if (percent < 0)
	{
		wakeLcd();
		ota_progress_percent = -1;
		evtClearScreen();
		evtScreen(defaultStateScreen);
		// if (stateScreen == stime)
		// toggletime();
		timerScroll = 0;
		timerScreen = 0;
		return;
	}
	if (percent > 100)
		percent = 100;
	ota_progress_percent = percent;
	timerScreen = 0;
	evtScreen(sprogress);
}

static int16_t currentValue = 0;
static bool dvolume = true; // display volume screen

// Helper: Converts standard hex format to raw LSB-first for the RTC stub
uint32_t get_to_stub_format(uint32_t karadio_code)
{
	uint8_t addr_high = (karadio_code >> 16) & 0xFF; // 0xBF
	uint8_t addr_low = (karadio_code >> 8) & 0xFF;	 // 0x40
	uint8_t cmd = karadio_code & 0xFF;				 // 0x12
	uint8_t cmd_inv = ~cmd;							 // 0xED

	return ((uint32_t)cmd_inv << 24) |
		   ((uint32_t)cmd << 16) |
		   ((uint32_t)addr_high << 8) |
		   addr_low;
}
void set_stub_ir_codes(uint32_t primary_code, uint32_t alt_code)
{
	gpio_num_t ir;
	gpio_get_ir_signal(&ir);
	rtc_ir_pin = (int)ir;
	if (rtc_ir_pin >= 0 && rtc_gpio_is_valid_gpio(ir))
	{
		rtc_ir_bit = rtc_io_num_map[rtc_ir_pin]; // RTC IO index (GPIO4 -> 10), the bit position in RTC_GPIO_IN
		rtc_gpio_init(ir);
		rtc_gpio_set_direction(ir, RTC_GPIO_MODE_INPUT_ONLY);
		rtc_gpio_pullup_dis(ir);
		rtc_gpio_pulldown_dis(ir);
	}

	ESP_LOGI(TAG, "Check IR_WAKE_CMD: 0x%08lX", (unsigned long)primary_code);
	if (primary_code != 0)
		IR_WAKE_CMD = get_to_stub_format(primary_code);
	else
		IR_WAKE_CMD = 0;
	ESP_LOGI(TAG, "Check IR_WAKE_CMD_ALT: 0x%08lX", (unsigned long)alt_code);
	if (alt_code != 0)
		IR_WAKE_CMD_ALT = get_to_stub_format(alt_code);
	else
		IR_WAKE_CMD_ALT = NULL;
}

// custom ir code init from hardware nvs
typedef enum
{
	KEY_UP,
	KEY_LEFT,
	KEY_OK,
	KEY_RIGHT,
	KEY_DOWN,
	KEY_0,
	KEY_1,
	KEY_2,
	KEY_3,
	KEY_4,
	KEY_5,
	KEY_6,
	KEY_7,
	KEY_8,
	KEY_9,
	KEY_STOP,
	KEY_INFO,
	KEY_WAKE,
	KEY_INPUT,
	KEY_VOLUP,
	KEY_VOLDOWN,
	KEY_MUTE,
	KEY_CHANUP,
	KEY_CHANDOWN,
	KEY_BOOT,
	KEY_SLEEP,
	KEY_PLAY,
	KEY_FAV,
	KEY_MAX
} customKey_t;

// NVS names, same order as customKey_t
static const char *const klab[KEY_MAX] = {
	"K_UP", "K_LEFT", "K_OK", "K_RIGHT", "K_DOWN",
	"K_0", "K_1", "K_2", "K_3", "K_4", "K_5", "K_6",
	"K_7", "K_8", "K_9", "K_STOP", "K_INFO",
	"K_WAKE", "K_INPUT", "K_VOLUP", "K_VOLDOWN",
	"K_MUTE", "K_CHANUP", "K_CHANDOWN", "K_BOOT", "K_SLEEP", "K_PLAY", "K_FAV"};

static uint32_t customKey[KEY_MAX][2];
static bool isCustomKey = false;
// interactive IR code assignment: -1 = inactive, otherwise index of the key waiting for a code
static volatile int8_t assignIdx = -1;
void customKeyAssignSkip();

static bool isEncoder0 = true;
static bool isEncoder1 = true;
static bool isButton0 = true;
static bool isButton1 = true;
static bool isJoystick0 = true;
static bool isJoystick1 = true;
static bool isEsplay = false;
static bool isAdcKeyboard = false;
static bool isAdcBatt = false;
static esp_adc_cal_characteristics_t characteristics;
static uint32_t adc_value = 0;
battery_state out_state;

// backlight value
static int blv = 100;
#if CONFIG_BT_SPEAKER_MODE
static int8_t bt_sdir = 0; // 0 = none, +1 = next, -1 = prev
#endif

void Screen(typeScreen st);
void drawScreen();

Encoder_t *encoder0 = NULL;
Encoder_t *encoder1 = NULL;
Button_t *button0 = NULL;
Button_t *button1 = NULL;

Joystick_t *joystick1 = NULL;
Joystick_t *joystick0 = NULL;

Button_t *expButton0 = NULL;
Button_t *expButton1 = NULL;
Button_t *expButton2 = NULL;

struct tm *getDt() { return dt; }

// Deep Sleep Power Save Input. https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/sleep_modes.html
gpio_num_t deepSleep_io; /** Enter Deep Sleep if pin is set to level defined in P_LEVELPINSLEEP. */
bool deepSleepLevel;	 /** Level to enter Deep Sleep / Wakeup if level is the opposite. */

void setBlv(int val) { blv = val; }
int getBlv() { return blv; }
void bt_pause_resume(void);

int getBatPercent()
{
	if (isAdcBatt)
	{
		if (out_state.percentage > 105)
			return -1; //
		if (out_state.percentage > 100)
			return 100; //
		return (out_state.percentage);
	}
	return -1;
}

void *getEncoder(int num)
{
	if (num == 0)
		return (void *)encoder0;
	if (num == 1)
		return (void *)encoder1;
	return NULL;
}

/* Mute toggle implementation
 * - first call stores current internal volume and sets volume to 0
 * - second call restores stored volume
 * This does not persist volume to NVS; it only updates runtime volume via setVolumei().
 */
static int16_t mutedVolume = -1;

void muteClearOnVolumeIncrease(void)
{
	if (getIvol() == 0)
		mutedVolume = -1;
}

void mute(void)
{
	int16_t cur = getIvol();

	if (cur != 0 && mutedVolume == -1)
	{
		mutedVolume = cur;
		setVolumei(0);
		kprintf("##MUTE: muted (prev %d)##\r\n", mutedVolume);
		ESP_LOGD(TAG, "Muted (prev %d)", mutedVolume);
	}
	else if (cur == 0 && mutedVolume != -1)
	{
		setVolumei(mutedVolume);
		kprintf("##MUTE: restored %d##\r\n", mutedVolume);
		ESP_LOGD(TAG, "Mute restore %d", mutedVolume);
		mutedVolume = -1;
	}
	else
	{
		// If cur!=0 but prev_vol set, or cur==0 and prev_vol==-1, just toggle based on state
		if (cur == 0)
		{
			// nothing remembered, restore to default device value
			int devv = g_device->vol;
			setVolumei(devv);
			kprintf("##MUTE: restored device vol %d##\r\n", devv);
		}
		else
		{
			mutedVolume = cur;
			setVolumei(0);
			kprintf("##MUTE: muted (prev %d)##\r\n", mutedVolume);
		}
	}
}

static void ClearBuffer()
{
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		ucg_ClearScreen(&ucg);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		u8g2_ClearBuffer(&u8g2);
#endif
}
#ifndef CONFIG_DISPLAY_TYPE_NONE
static int16_t DrawString(int16_t x, int16_t y, const char *str)
{
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		return ucg_DrawString(&ucg, x, y, 0, str);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		return u8g2_DrawUTF8(&u8g2, x, y, str);
#endif
	return 0;
}

static void DrawColor(uint8_t color, uint8_t r, uint8_t g, uint8_t b)
{
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		ucg_SetColor(&ucg, 0, r, g, b);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		u8g2_SetDrawColor(&u8g2, color);
#endif
}
static void DrawBox(ucg_int_t x, ucg_int_t y, ucg_int_t w, ucg_int_t h)
{
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		ucg_DrawBox(&ucg, x, y, w, h);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		u8g2_DrawBox(&u8g2, x, y, w, h);
#endif
}
#endif // CONFIG_DISPLAY_TYPE_NONE
uint16_t GetWidth()
{
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		return ucg_GetWidth(&ucg);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	return u8g2.width;
#else
	return 0;
#endif
}
uint16_t GetHeight()
{
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		return ucg_GetHeight(&ucg);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	return u8g2.height;
#else
	return 0;
#endif
}
void wakeLcd()
{
	if ((getLcdStop() != 0) && (!RUN_STATE))
		timerLcdOut = getLcdStop(); // rearm the tempo
	else
		timerLcdOut = getLcdOut(); // rearm the tempo
	if (itLcdOut == 2)
	{
		LedBacklightOn(blv);
		mTscreen = MTNEW;
		evtScreen(stateScreen);
		itLcdOut = 0; // 0 not activated, 1 sleep requested, 2 in sleep ;
	}
	else if (itLcdOut == 1)
		itLcdOut = 0; // cancel pending sleep request
}

void sleepLcd()
{
	itLcdOut = 2; // in sleep
	if (!LedBacklightOff())
		evtClearScreen();
}

void lcd_init(uint8_t Type)
{
	lcd_type = Type;

	if (lcd_type == LCD_NONE)
		return;

#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (lcd_type & LCD_COLOR) // Color LCD
	{
		lcd_initUcg(&lcd_type);
	}
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!(lcd_type & LCD_COLOR))
	{
		lcd_initU8g2(&lcd_type);
	}
#endif
	vTaskDelay(pdMS_TO_TICKS(10));
	// init the gpio for backlight
	LedBacklightInit();
}

void in_welcome(const char *ip, const char *status, int y, char *Version)
{
	if (lcd_type == LCD_NONE)
		return;
#ifndef CONFIG_DISPLAY_TYPE_NONE
	DrawString(2, 2 * y, Version);
	DrawColor(0, 0, 0, 0);
	DrawBox(2, 4 * y, GetWidth() - 2, y);
	DrawColor(1, 255, 255, 255);
	DrawString(2, 4 * y, status);
	DrawString(DrawString(2, 5 * y, "IP:") + 18, 5 * y, ip);
#endif
}

void lcd_welcome(const char *ip, const char *status)
{
	char Version[20];
	sprintf(Version, "Version %s R%s\n", RELEASE, REVISION);
	if (lcd_type == LCD_NONE)
		return;
	if ((strlen(ip) == 0) && (strlen(status) == 0))
		ClearBuffer();
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
	{
		setfont(2);
		int y = -ucg_GetFontDescent(&ucg) + ucg_GetFontAscent(&ucg) + 3; // interline
		DrawString(GetWidth() / 4, 2, "KaRadio32");
		setfont(1);
		in_welcome(ip, status, y, Version);
	}
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
	{
		u8g2_FirstPage(&u8g2);
		do
		{
			setfont8(2);
			int y = (u8g2_GetAscent(&u8g2) - u8g2_GetDescent(&u8g2));
			DrawString(GetWidth() / 4, 2, "KaRadio32");
			setfont8(1);
			in_welcome(ip, status, y, Version);
		} while (u8g2_NextPage(&u8g2));
	}
#endif
}

// ----------------------------------------------------------------------------
// call this every 1 millisecond via timer ISR
//
void (*serviceAddon)() = NULL;

IRAM_ATTR void ServiceAddon(void)
{
	static int64_t last_us = 0;
	int64_t now = esp_timer_get_time();

	timerScroll++;

	if (now - last_us >= 1000000) // 1 sec
	{
		last_us += 1000000;

		timestamp++;

		if (timerLcdOut > 0)
			timerLcdOut--;

		timein++;

		if ((timestamp % (6 * 60 * DTIDLE)) == 0) // default DTIDLE is 60 so 6h
		{
			if (_isRadio)
			{
				syncTime = false; // force ntp sync
			}
			else
			{
				syncTime = true; // syncTime is Always valid in BT mode
			}
		}
		if (((timein % DTIDLE) == 0) && (!RUN_STATE))
		{
			itAskStime = true;
			timein = 0;
		}
		if (RUN_STATE && (getLcdOut() == 0))
		{
			timerLcdOut = 0;
			itLcdOut = 0;
		}
		if ((timerLcdOut == 1) && (itLcdOut == 0))
			itLcdOut = 1;
		timerScreen++;
	}
}

////////////////////////////////////////
// futurNum
void setFuturNum(int16_t new)
{
	futurNum = new;
}
int16_t getFuturNum()
{
	return futurNum;
}

////////////////////////////////////////
// scroll each line
void scroll()
{
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		scrollUcg();
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		scrollU8g2();
#endif
}

////////////////////////////
// Change the current screen
////////////////////////////
bool isTimeScreenActive(void)
{
	return stateScreen == stime;
}

void Screen(typeScreen st)
{
	bool screen_changed = stateScreen != st;
	if (screen_changed && st != heldRotateScreen)
	{
		heldRotateScreen = snull;
		heldRotateEncoder = NULL;
	}
	if (screen_changed)
	{
		mTscreen = MTNEW;
		wakeLcd();
	}
	else
	{
		if (mTscreen == MTNODISPLAY)
			mTscreen = MTREFRESH;
	}

	//  printf("Screenout: st: %d, stateScreen: %d, mTscreen: %d, default: %d, timerScreen: %d \n",st,stateScreen,mTscreen,defaultStateScreen,timerScreen);

	stateScreen = st;
	timein = 0;
	timerScreen = 0;
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	bool staged_color_transition = false;
	if (screen_changed && lcd_type != LCD_NONE && isColor && st != sprogress && st < snull)
	{
		char transition_header[46];
		uint8_t time_header = UCG_HEADER_TITLE;
		dt = localtime(&timestamp);
		switch (st)
		{
		case smain:
			strcpy(transition_header, "Radio");
			if (!_isRadio)
				time_header = UCG_HEADER_BT;
			else
				time_header = UCG_HEADER_MAIN;
			break;
		case svolume:
			strcpy(transition_header, "Volume");
			break;
		case sstation:
			strcpy(transition_header, "Station");
			break;
		case snumber:
			snprintf(transition_header, sizeof(transition_header), "Number");
			break;
		case sdisplay:
			strcpy(transition_header, "Number");
			break;
		case stime:
			if (getDdmm())
				snprintf(transition_header, sizeof(transition_header), "%02d-%02d-%04d",
						 dt->tm_mday, dt->tm_mon + 1, dt->tm_year + 1900);
			else
				snprintf(transition_header, sizeof(transition_header), "%02d-%02d-%04d",
						 dt->tm_mon + 1, dt->tm_mday, dt->tm_year + 1900);
			time_header = UCG_HEADER_DATE;
			break;
		case smenu:
			strcpy(transition_header, "Menu");
			break;
		case sbrightness:
			strcpy(transition_header, "Brightness");
			break;
		default:
			transition_header[0] = 0;
			break;
		}
		prepareScreenTransitionUcg(transition_header, time_header, timein);
		mTscreen = MTREFRESH;
		staged_color_transition = true;
	}
#endif
	drawScreen();
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (staged_color_transition)
		finishScreenTransitionUcg();
#endif
	// printf("Screendis: st: %d, stateScreen: %d, mTscreen: %d, default: %d\n",st,stateScreen,mTscreen,defaultStateScreen);
	vTaskDelay(1);
}

////////////////////////////////////////
// draw all lines
void drawFrame()
{
	dt = localtime(&timestamp);
	if (lcd_type == LCD_NONE)
		return;
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		drawFrameUcg(mTscreen);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		drawFrameU8g2(mTscreen);
#endif
}

//////////////////////////
void drawTTitle(char *ttitle)
{
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		drawTTitleUcg(ttitle);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		drawTTitleU8g2(ttitle);
#endif
}

////////////////////
// draw the number entered from IR
void drawNumber()
{
	if (strlen(irStr) > 0)
	{
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
		if (isColor)
			drawNumberUcg(mTscreen, irStr);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
		if (!isColor)
			drawNumberU8g2(mTscreen, irStr);
#endif
	}
}

////////////////////
// draw the station screen
void drawStation()
{
	char sNum[7];
	char *ddot;
	char *ptl;
	struct shoutcast_info *si = NULL;

	// ClearBuffer();
	if (_isRadio)
	{
		do
		{
			si = getStation(futurNum);
			sprintf(sNum, "%d", futurNum);
			ddot = si->name;
			ptl = ddot;
			while (*ptl == 0x20)
			{
				ddot++;
				ptl++;
			}
			if (strlen(ddot) == 0) // don't start an undefined station
			{
				playable = false;
				free(si);
				if (currentValue < 0)
				{
					futurNum--;
					if (futurNum < 0)
						futurNum = 254;
				}
				else
				{
					futurNum++;
					if (futurNum > 254)
						futurNum = 0;
				}
			}
			else
				playable = true;
		} while (playable == false);
	}
#if CONFIG_BT_SPEAKER_MODE
	else
	{
		// Show static text for transient display after encoder action
		extern int8_t bt_sdir;
		if (bt_sdir > 0)
			ddot = "Next Track";
		else if (bt_sdir < 0)
			ddot = "Previous Track";
		else
			ddot = g_device->BTname;
		sprintf(sNum, "%d", bt_sdir);
	}
#endif
	// drawTTitle(ststr);
	// printf ("drawStation: %s\n",sNum  );
	if (lcd_type != LCD_NONE)
	{
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
		if (isColor)
			drawStationUcg(mTscreen, sNum, ddot);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
		if (!isColor)
			drawStationU8g2(mTscreen, sNum, ddot);
#endif
	}
	if (_isRadio && si)
		free(si); // Only free if si is not NULL
}

////////////////////
// draw the volume screen
void drawVolume()
{
	if (lcd_type == LCD_NONE)
		return;
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		drawVolumeUcg(mTscreen);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		drawVolumeU8g2(mTscreen);
#endif
}

void drawTime()
{
	dt = localtime(&timestamp);
	if (lcd_type == LCD_NONE)
		return;
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		drawTimeUcg(mTscreen, timein);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		drawTimeU8g2(mTscreen, timein);
#endif
}

static void drawMenu()
{
	if (lcd_type == LCD_NONE)
		return;
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		drawMenuUcg(mTscreen, menuSelection, false, getBlv());
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		drawMenuU8g2(mTscreen, menuSelection, false, getBlv());
#endif
}

static void drawBrightness()
{
	if (lcd_type == LCD_NONE)
		return;
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		drawMenuUcg(mTscreen, 0, true, getBlv());
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		drawMenuU8g2(mTscreen, 0, true, getBlv());
#endif
}

////////////////////
// Display a screen on the lcd
void drawScreen()
{
	if (lcd_type == LCD_NONE)
		return;
	if ((mTscreen != MTNODISPLAY) && (!itLcdOut))
	{
		switch (stateScreen)
		{
		case smain: //
			drawFrame();
			break;
		case svolume:
			drawVolume();
			break;
		case sstation:
			drawStation();
			break;
		case stime:
			drawTime();
			break;
		case smenu:
			drawMenu();
			break;
		case sbrightness:
			drawBrightness();
			break;
		case snumber:
			drawNumber();
			break;
		case sdisplay:
			// draw OTA PIN
			if (lcd_type != LCD_NONE)
			{
				ESP_LOGW(TAG, "drawScreen: sdisply");
				if (isColor)
					drawNumberUcg(mTscreen, otaPinStr);
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
				else
					drawNumberU8g2(mTscreen, otaPinStr);
#endif
			}
			break;
		case sprogress:
			if (lcd_type != LCD_NONE)
			{
				if (isColor)
					drawProgressUcg(ota_progress_percent < 0 ? 0 : ota_progress_percent);
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
				else
					drawProgressU8g2(ota_progress_percent < 0 ? 0 : ota_progress_percent);
#endif
				break;
			}
		default:
			Screen(defaultStateScreen);
			//	  drawFrame();
		}
		//	if (mTscreen == MTREFRESH)
		mTscreen = MTNODISPLAY;
	}
}

// Show a short numeric string (PIN) on the device LCD for a few seconds
void showPin(const char *pin)
{
	if (lcd_type == LCD_NONE)
		return;
	if (!pin)
	{
		kprintf("cli.info");
		return;
	}
	event_lcd_t evt;
	size_t need = strlen("META#: - upload pin - ") + strlen(pin) + 1;
	char *meta = kmalloc(need);
	if (meta != NULL)
	{
		snprintf(meta, need, "META#: - upload pin - %s", pin);
		evt.lcmd = lmeta;
		evt.lline = meta;
		if (event_lcd != NULL)
		{
			if (xQueueSend(event_lcd, &evt, 0) != pdTRUE)
			{
				free(meta);
				meta = NULL;
			}
		}
		else
		{
			free(meta);
			meta = NULL;
		}
	}
	// If time screen is active, toggle time so main screen becomes visible
	if (stateScreen == stime)
		toggletime();
	timerScreen = 0;
	wakeLcd();
}

void stopStation()
{
	clientDisconnect("addon stop");
}
void startStation()
{
	playStationInt(futurNum);
	;
}
void startStop()
{
	if (_isRadio)
	{
		ESP_LOGD(TAG, "START/STOP State: %d", state);
		state ? stopStation() : startStation();
		return;
	}
#if CONFIG_BT_SPEAKER_MODE
	else
	{
		bt_pause_resume();
		return;
	}
#endif
}
void stationOk()
{
	ESP_LOGD(TAG, "STATION OK");
	if (strlen(irStr) > 0)
	{
		futurNum = atoi(irStr);
		playStationInt(futurNum);
	}
	else
	{
		startStop();
	}
	irStr[0] = 0;
}
void changeStation(int16_t value)
{
	currentValue = value;
	ESP_LOGD(TAG, "changeStation val: %d, futurnum: %d", value, futurNum);
	if (_isRadio)
	{
#if USE_PCNT_ENCODER
		futurNum += value;
		if (futurNum > 254)
			futurNum -= 254;
		else if (futurNum < 0)
			futurNum += 254;
#else
		if (value > 0)
			futurNum++;
		else if (value < 0)
			futurNum--;

		if (futurNum > 254)
			futurNum = 0;
		else if (futurNum < 0)
			futurNum = 254;
#endif
	}
#if CONFIG_BT_SPEAKER_MODE
	else
	{
		// Remember last direction for BT mode
		extern int8_t bt_sdir;
		if (value > 0)
			bt_sdir = 1;
		else if (value < 0)
			bt_sdir = -1;
		else
			bt_sdir = 0;
	}
#endif
	ESP_LOGD(TAG, "futurnum: %d", futurNum);
	// else if (value != 0) mTscreen = MTREFRESH;
}
// IR
// a number of station in progress...
void nbStation(char nb)
{
	if (strlen(irStr) >= 3)
		irStr[0] = 0;
	uint8_t id = strlen(irStr);
	irStr[id] = nb;
	irStr[id + 1] = 0;
	evtScreen(snumber);
}

//
static void evtClearScreen()
{
	event_lcd_t evt;
	evt.lcmd = eclrs;
	evt.lline = NULL;
	if (lcd_type != LCD_NONE)
		xQueueSend(event_lcd, &evt, 0);
}

static void evtScreen(typelcmd value)
{
	event_lcd_t evt;
	evt.lcmd = escreen;
	ESP_LOGD("ADDON_evtScreen", "evtScreen value: %d", value);
	evt.lline = (char *)((uint32_t)value);
	if (lcd_type != LCD_NONE)
		xQueueSend(event_lcd, &evt, 0);
}

static void evtStation(int16_t value)
{ // value +1 or -1
	event_lcd_t evt;
	evt.lcmd = estation;
	ESP_LOGD("ADDON_evtStation", "evtStation value: %d", value);
	if (_isRadio)
	{
		evt.lline = (char *)((uint32_t)value);
		if (lcd_type != LCD_NONE)
			xQueueSend(event_lcd, &evt, 0);
	}
#if CONFIG_BT_SPEAKER_MODE
	else
	{
		evt.lline = (char *)((uint32_t)value);
		if (lcd_type != LCD_NONE)
			xQueueSend(event_lcd, &evt, 0);
		// BT mode: next/previous track
		if (value > 0)
			bt_next_track();
		else if (value < 0)
			bt_prev_track();
	}
#endif
}

// toggle main / time
void toggletime()
{
	event_lcd_t evt;
	evt.lcmd = etoggle;
	evt.lline = NULL;
	if (lcd_type != LCD_NONE)
		xQueueSend(event_lcd, &evt, 0);
}

//----------------------------
// Adc read: keyboard buttons
//----------------------------

static adc1_channel_t channel = GPIO_NONE;
static adc1_channel_t chanBat = GPIO_NONE;
static bool inside = false;
#define DEFAULT_VREF 1100
void adcInit()
{
	gpio_get_adc(&channel, &chanBat);
	ESP_LOGD(TAG, "ADC Channel: %i, %i", channel, chanBat);
	if ((channel & chanBat) != GPIO_NONE)
	{
		adc1_config_width(ADC_WIDTH_BIT_12);
		if (channel != GPIO_NONE)
		{
			isAdcKeyboard = true;
			adc1_config_channel_atten(channel, ADC_ATTEN_DB_0);
		}
		if (chanBat != GPIO_NONE)
		{
			isAdcBatt = true;
			adc1_config_channel_atten(chanBat, ADC_ATTEN_DB_12);
			esp_adc_cal_value_t val_type = esp_adc_cal_characterize(ADC_UNIT_1, ADC_ATTEN_DB_12, ADC_WIDTH_BIT_12, DEFAULT_VREF, &characteristics);
			if (val_type == ESP_ADC_CAL_VAL_EFUSE_TP)
			{
				ESP_LOGI(TAG, "ADC: Characterized using Two Point Value");
			}
			else if (val_type == ESP_ADC_CAL_VAL_EFUSE_VREF)
			{
				ESP_LOGI(TAG, "ADC: Characterized using eFuse Vref");
			}
			else
			{
				ESP_LOGI(TAG, "ADC: Characterized using Default Vref");
			}
		}
	}
}

void adcBatLoop()
{
	if (isAdcBatt)
	{
		const int sampleCount = 8;

		uint32_t adcSample = 0;
		for (int i = 0; i < sampleCount; ++i)
		{
			// adcSample += adc1_to_voltage(ADC1_CHANNEL_0, &characteristics) * 0.001f;
			adcSample += esp_adc_cal_raw_to_voltage(adc1_get_raw(chanBat), &characteristics);
			vTaskDelay(pdMS_TO_TICKS(10));
		}
		adcSample /= sampleCount;

		if (adc_value == 0)
		{
			adc_value = adcSample;
		}
		else
		{
			adc_value += adcSample;
			adc_value /= 2;
		}

		const uint32_t voltageMv = (adc_value * getBatteryMultiplier100()) / 100;
		const int32_t fullVoltage = getBatteryFullMv();
		const int32_t emptyVoltage = getBatteryEmptyMv();

		out_state.millivolts = (int)voltageMv;
		out_state.percentage = (int)(((int32_t)voltageMv - emptyVoltage) * 100) /
							  (fullVoltage - emptyVoltage);
		ESP_LOGD(TAG, "ADC Batt: %d%%, millivolt: %d, Sample: %d, Value: %d ", out_state.percentage, out_state.millivolts, adcSample, adc_value);

		if (out_state.percentage > 100)
			out_state.percentage = 100;
		if (out_state.percentage < 0)
			out_state.percentage = 0;
	}
}
void adcLoop()
{
	if (isAdcKeyboard)
	{
		uint32_t voltage, voltage0, voltage1;
		bool wasVol = false;
		if (channel == GPIO_NONE)
			return; // no gpio specified
		voltage0 = (adc1_get_raw(channel) + adc1_get_raw(channel) + adc1_get_raw(channel) + adc1_get_raw(channel)) / 4;
		vTaskDelay(pdMS_TO_TICKS(10));
		voltage1 = (adc1_get_raw(channel) + adc1_get_raw(channel) + adc1_get_raw(channel) + adc1_get_raw(channel)) / 4;
		//		printf ("Volt0: %d, Volt1: %d\n",voltage0,voltage1);
		voltage = (voltage0 + voltage1) * 105 / (819);
		if (voltage < 40)
			return; // no panel
					//		printf("Voltage: %d\n",voltage);

		if (inside && (voltage0 > 3700))
		{
			inside = false;
			wasVol = false;
			return;
		}
		if (voltage0 > 3700)
		{
			wasVol = false;
		}
		if ((voltage0 > 3700) || (voltage1 > 3700))
			return; // must be two valid voltage

		if (voltage < 985)
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
			ESP_LOGD(TAG, "Voltage: %lu", voltage);
#else
			ESP_LOGD(TAG, "Voltage: %i", voltage);
#endif
		//			printf("VOLTAGE: %d\n",voltage);
		if ((voltage > 400) && (voltage < 590)) // volume +
		{
			setRelVolume(+1);
			wasVol = true;
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
			ESP_LOGD(TAG, "Volume+ : %lu", voltage);
#else
			ESP_LOGD(TAG, "Volume+ : %i", voltage);
#endif
		}
		else if ((voltage > 730) && (voltage < 830)) // volume -
		{
			setRelVolume(-1);
			wasVol = true;
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
			ESP_LOGD(TAG, "Volume- : %lu", voltage);
#else
			ESP_LOGD(TAG, "Volume- : %i", voltage);
#endif
		}
		else if ((voltage > 900) && (voltage < 985)) // station+
		{
			if (!wasVol)
			{
				evtStation(1);
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
				ESP_LOGD(TAG, "station+: %lu", voltage);
#else
				ESP_LOGD(TAG, "station+: %i", voltage);
#endif
			}
		}
		else if ((voltage > 620) && (voltage < 710)) // station-
		{
			if (!wasVol)
			{
				evtStation(-1);
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
				ESP_LOGD(TAG, "station-: %lu", voltage);
#else
				ESP_LOGD(TAG, "station-: %i", voltage);
#endif
			}
		}
		if (!inside)
		{
			if ((voltage > 100) && (voltage < 220)) // toggle time/info  old stop
			{
				inside = true;
				toggletime();
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
				ESP_LOGD(TAG, "toggle time: %lu", voltage);
#else
				ESP_LOGD(TAG, "toggle time: %i", voltage);
#endif
			}
			else if ((voltage > 278) && (voltage < 380)) // start stop toggle   old start
			{
				inside = true;
				startStop();
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
				ESP_LOGD(TAG, "start stop: %lu", voltage);
#else
				ESP_LOGD(TAG, "start stop: %i", voltage);
#endif
			}
		}
	}
}

//-----------------------
// Compute the Joystick
//----------------------
void joystickCompute(Joystick_t *enc, bool role)
{
	int16_t newValue = 0;
	{
		Button state1 = getJoystick(enc, 0);
		Button state2 = getJoystick(enc, 1);
		//		ESP_LOGD(TAG,"Button1: %i, Button2: %i",state1,state2);
		newValue = ((state1 != Open) ? 5 : 0) + ((state2 != Open) ? -5 : 0); // sstation take + or - in any value
		if (state1 != Open || state2 != Open)
			deepSleepActivity();
		typeScreen estate;
		if (role)
			estate = sstation;
		else
			estate = svolume;
		if ((stateScreen != estate) && (newValue != 0))
		{
			if (role)
				setRelVolume(newValue);
			else
				evtStation(-newValue);
			ESP_LOGD(TAG, "Button1: %i, Button2: %i, value: %i", state1, state2, newValue);
		}
		if ((stateScreen == estate) && (newValue != 0))
		{
			if (role)
				evtStation(-newValue);
			else
				setRelVolume(newValue);
			ESP_LOGD(TAG, "Button1: %i, Button2: %i, value: %i", state1, state2, newValue);
		}
	}
}

//-----------------------
// Compute the Buttons
//----------------------
void buttonCompute(Button_t *enc, uint8_t role)
{
	int16_t newValue = 0;
	Button state0;
	if (role != ECTRL)
	{
		state0 = getButtons(enc, 0);
		if (state0 != Open)
		{
			deepSleepActivity();
			ESP_LOGD(TAG, "Button0 state: %d", state0);
			if (state0 == Clicked)
			{
				if (customKeyAssignActive())
					customKeyAssignSkip();
				else
					startStop();
			}
			// double click = toggle time
			if (state0 == DoubleClicked)
			{
				toggletime();
			}
			if (state0 == Held)
			{
				if (stateScreen != ((role) ? sstation : svolume))
				{
					(role) ? evtStation(newValue) : setRelVolume(newValue);
				}
			}
		}
		else
		{
			Button state1 = getButtons(enc, 1);
			Button state2 = getButtons(enc, 2);
			if (state1 != Open || state2 != Open)
				deepSleepActivity();
			newValue = ((state1 != Open) ? 5 : 0) + ((state2 != Open) ? -5 : 0);
			typeScreen estate = snull;
			if ((isButton0 ^ isButton1) && (!isEsplay)) // one button and not Esplay
			{
				if (role)
					estate = sstation;
				else
					estate = svolume;
			}
			if ((state1 != Open) || (state2 != Open))
				ESP_LOGD(TAG, "Button1 state: %d, Button2 state: %d, newValue: %d, estate: %d, stateScreen: %d",
						 state1, state2, newValue, estate, stateScreen);
			if ((stateScreen != estate) && (newValue != 0))
			{
				if (role)
					setRelVolume(newValue);
				else
					evtStation(newValue);
			}
			if ((stateScreen == estate) && (newValue != 0))
			{
				if (role)
					evtStation(newValue);
				else
					setRelVolume(newValue);
			}
		}
	}
	else // Third control for Esplay
	{
		Button state1;
		state0 = getButtons(enc, 0);
		if (state0 == Clicked)
			toggletime();

		state0 = getButtons(enc, 1);
		state1 = getButtons(enc, 2);
		if (state0 != Open)
			blv -= 2;
		else if (state1 != Open)
			blv += 2;
		else
			return;
		if (blv > 100)
			blv = 100;
		if (blv < 2)
			blv = 2;
		wakeLcd();
		backlight_percentage_set(blv);
		option_set_lcd_blv(blv);
	}
}

void radioToggle(const bool restart)
{
	TOGGLE_RADIO(g_device->options);
	saveDeviceSettings(g_device);
	if (restart)
	{
		_reboot = true;
		onRatio = 50;
		cycleDuration = 100; // fast blinking
		if (_isRadio)
		{
			clientSilentDisconnect();
			renderer_stop();
			esp_err_t err = esp_wifi_stop(); // stop wifi before restart
			ESP_LOGD(TAG, "esp_wifi_stop returned: %s", esp_err_to_name(err));
			vTaskDelay(pdMS_TO_TICKS(200));
			err = esp_wifi_deinit(); // restart we do not need wifi anymore
			ESP_LOGD(TAG, "esp_wifi_deinit returned: %s", esp_err_to_name(err));
			extern bool dac_level;
			extern gpio_num_t dac;
			if (dac_level && dac != GPIO_NONE)
			{
				gpio_set_level(dac, dac_level ? 1 : 0);
			}
			vTaskDelay(pdMS_TO_TICKS(1000));
		}
#if CONFIG_BT_SPEAKER_MODE
		else
		{
			extern esp_a2d_audio_state_t m_audio_state;
			if (m_audio_state == ESP_A2D_AUDIO_STATE_STARTED)
			{
				esp_avrc_ct_send_passthrough_cmd(0, ESP_AVRC_PT_CMD_PAUSE, ESP_AVRC_PT_CMD_STATE_PRESSED);
				vTaskDelay(pdMS_TO_TICKS(10));
				esp_avrc_ct_send_passthrough_cmd(0, ESP_AVRC_PT_CMD_PAUSE, ESP_AVRC_PT_CMD_STATE_RELEASED);
				vTaskDelay(pdMS_TO_TICKS(10)); // Czas na przetworzenie pakietu przez stos BT
			}

			extern component_status_t player_status;

			if (player_status == RUNNING)
				renderer_stop();
			vTaskDelay(pdMS_TO_TICKS(500));
		}
#endif
		if (init_i2s())
		{
			i2s_zero_dma_buffer(I2S_NUM_0);
		}
		if (PIN_I2S_DATA >= 0 && PIN_I2S_DATA != GPIO_NONE)
		{
			gpio_set_level(PIN_I2S_DATA, 0);
			vTaskDelay(pdMS_TO_TICKS(10)); // Minimalny czas na ustabilizowanie linii
		}
		esp_restart();
	}
}
void setRelblv(int8_t delta)
{
	int cur = getBlv();
	int nb = cur + delta;
	if (nb > 100)
		nb = 100;
	if (nb < 18)
		nb = 18;
	backlight_percentage_set(nb);
	option_set_lcd_blv(nb);
	setBlv(nb);
	kprintf("##LCD blv is %d#\r\n", nb);
	evtScreen(sbrightness);
}

void deepSleepActivity(void)
{
	deepSleepLastActivity = xTaskGetTickCount();
}

static uint32_t deepSleepIdleMinutes(void)
{
	return g_device != NULL && g_device->deep_sleep_settings_magic == DEEP_SLEEP_SETTINGS_MAGIC
			   ? g_device->deep_sleep_idle_minutes
			   : 0;
}

static uint32_t deepSleepWakeMinutes(void)
{
	return g_device != NULL && g_device->deep_sleep_settings_magic == DEEP_SLEEP_SETTINGS_MAGIC
			   ? g_device->deep_sleep_wake_minutes
			   : 0;
}

static uint32_t deepSleepCommandValue(char *s)
{
	char *start = strstr(s, "(\"");
	if (start == NULL)
		return UINT32_MAX;
	char *end = strstr(start + 2, "\")");
	if (end == NULL)
		return UINT32_MAX;
	uint64_t value = strtoull(start + 2, &start, 10);
	if (start != end || value > UINT32_MAX)
		return UINT32_MAX;
	return (uint32_t)value;
}

static void saveDeepSleepSettings(uint32_t idleMinutes, uint32_t wakeMinutes)
{
	g_device->deep_sleep_idle_minutes = idleMinutes;
	g_device->deep_sleep_wake_minutes = wakeMinutes;
	g_device->deep_sleep_settings_magic = DEEP_SLEEP_SETTINGS_MAGIC;
	saveDeviceSettings(g_device);
}

void deepSleepTimerCommand(char *s)
{
	uint32_t value = deepSleepCommandValue(s);
	if (value == UINT32_MAX)
	{
		kprintf("##SYS.SLEEPT#: %u min\r\n", (unsigned)deepSleepIdleMinutes());
		return;
	}
	saveDeepSleepSettings(value, deepSleepWakeMinutes());
	deepSleepActivity();
	kprintf("##SYS.SLEEPT#: %u min\r\n", (unsigned)value);
}

void deepSleepWakeCommand(char *s)
{
	uint32_t value = deepSleepCommandValue(s);
	if (value == UINT32_MAX)
	{
		kprintf("##SYS.WAKE#: %u min\r\n", (unsigned)deepSleepWakeMinutes());
		return;
	}
	saveDeepSleepSettings(deepSleepIdleMinutes(), value);
	deepSleepActivity();
	kprintf("##SYS.WAKE#: %u min\r\n", (unsigned)value);
}

static void setEncoderVolume(Encoder_t *enc, int16_t delta)
{
	if (delta == 0)
		return;
	int8_t fastDirection = encoderConsumeFastAction(enc);
	if (fastDirection != 0)
	{
		bool shouldBeMuted = fastDirection < 0;
		if ((getIvol() == 0) != shouldBeMuted)
			mute();
		return;
	}
	setRelVolume(delta);
}

static bool hasSingleEncoder()
{
	return (isEncoder0 ^ isEncoder1) && !isEsplay;
}

static uint8_t menuItemCount()
{
#if CONFIG_IDF_TARGET_ESP32 && CONFIG_BT_SPEAKER_MODE
	return 3;
#else
	return 2;
#endif
}

static void menuActivity()
{
	menuLastActivity = xTaskGetTickCount();
}

static void openEncoderMenu()
{
	menuActive = true;
	menuAdjustBrightness = false;
	menuWaitForLongPressRelease = true;
	menuButtonPressed = false;
	menuSelection = 0;
	menuReturnScreen = (stateScreen == stime || stateScreen == smain) ? stateScreen : defaultStateScreen;
	menuActivity();
	evtScreen(smenu);
}

static void closeEncoderMenu()
{
	menuActive = false;
	menuAdjustBrightness = false;
	menuWaitForLongPressRelease = false;
	menuButtonPressed = false;
	heldRotateScreen = snull;
	heldRotateEncoder = NULL;
	evtScreen(menuReturnScreen);
}

static void confirmEncoderMenu(Encoder_t *enc)
{
	menuActivity();
	if (menuSelection == 0)
	{
		menuAdjustBrightness = true;
		heldRotateScreen = sbrightness;
		heldRotateEncoder = enc;
		evtScreen(sbrightness);
		return;
	}
	if (menuSelection == 1)
	{
		deepSleepStart();
		return;
	}
#if CONFIG_IDF_TARGET_ESP32 && CONFIG_BT_SPEAKER_MODE
	if (menuSelection == 2)
		radioToggle(true);
#endif
}

static void moveEncoderMenu(int16_t value)
{
	menuActivity();
	if (menuAdjustBrightness)
	{
		setRelblv(value);
		return;
	}
	else
		menuSelection = (menuSelection + (value > 0 ? 1 : menuItemCount() - 1)) % menuItemCount();
	evtScreen(smenu);
}

//-----------------------
// Compute the encoder
//----------------------
void encoderCompute(Encoder_t *enc, bool role)
{
	Button newButton = getButton(enc);
	if (newButton != Open)
		deepSleepActivity();

	if (menuActive)
	{
		bool buttonPressed = getPinState(enc) == getpinsActive(enc);

		if (menuWaitForLongPressRelease)
		{
			menuActivity();
			if (!buttonPressed)
			{
				menuWaitForLongPressRelease = false;
				resetEncoderButton(enc);
			}
			return;
		}

		if (buttonPressed)
		{
			menuActivity();
			menuButtonPressed = true;
			return;
		}

		if (menuButtonPressed)
		{
			menuButtonPressed = false;
			resetEncoderButton(enc);
			confirmEncoderMenu(enc);
			return;
		}

		if (newButton != Open)
		{
			resetEncoderButton(enc);
			return;
		}
	}

	// Handle encoder button actions
	if (newButton != Open)
	{
		if (!menuActive && heldRotateScreen == snull && newButton == Held_Long && hasSingleEncoder() && lcd_type != LCD_NONE)
		{
			openEncoderMenu();
			return;
		}
		if (newButton == Clicked)
		{
			if (customKeyAssignActive())
				customKeyAssignSkip();
			else
				startStop();
		}
		if (newButton == DoubleClicked)
		{
			toggletime();
		}
		if ((newButton == Held_Long) && heldRotateScreen == snull)
		{
			cycleDuration = 100; // fast blinking
			onRatio = 50;
#ifdef CONFIG_FREERTOS_USE_TRACE_FACILITY
			logAllTaskHighWaterMarks();
#endif
			vTaskDelay(pdMS_TO_TICKS(100)); // lets give chance ledTask to set Status LED
			extern player_t *player;

			// Stop playback and restart
			if (_isRadio)
			{
				clientSilentDisconnect();
			}
#if CONFIG_BT_SPEAKER_MODE
			else
			{
				// STEP 1: HARDWARE SILENCE FIRST (No clicks, no pops)
				if (init_i2s())
				{
					i2s_zero_dma_buffer(I2S_NUM_0);
				}
				if (PIN_I2S_DATA >= 0 && PIN_I2S_DATA != GPIO_NONE)
				{
					gpio_set_level(PIN_I2S_DATA, 0);
					vTaskDelay(pdMS_TO_TICKS(20));
				}

				// STEP 2: CIVILIZED AVRCP PAUSE HANDSHAKE
				extern esp_a2d_audio_state_t m_audio_state;
				if (m_audio_state == ESP_A2D_AUDIO_STATE_STARTED)
				{
					esp_avrc_ct_send_passthrough_cmd(0, ESP_AVRC_PT_CMD_PAUSE, ESP_AVRC_PT_CMD_STATE_PRESSED);
					vTaskDelay(pdMS_TO_TICKS(50));
					esp_avrc_ct_send_passthrough_cmd(0, ESP_AVRC_PT_CMD_PAUSE, ESP_AVRC_PT_CMD_STATE_RELEASED);
					vTaskDelay(pdMS_TO_TICKS(50));
				}
			}
			if ((CONFIG_BT_SPEAKER_MODE == 1) && (enc == encoder1))
			{
				radioToggle(true);
			}

#endif
			// STEP 3: SECURE DECODER TERMINATION
			if (player)
			{
				audio_player_stop();
			}
			// save the volume if needed on stop state
			if (g_device->vol != getIvol())
			{
				g_device->vol = getIvol();
				saveDeviceSettings(g_device);
			}
			// Encoder 0 long press: trigger deep sleep (no restart needed)
			if (enc == encoder0)
			{

				kprintf("Encoder 0 long press: triggering deep sleep\r\n");
				vTaskDelay(pdMS_TO_TICKS(50));
				deepSleepStart();
				return; // Safety return (deepSleepStart should not return)
			}

			// Encoder 1 or other: normal restart (for BT/WebRadio mode switching)
			_reboot = true; // Set reboot flag to avoid reconnecting to WiFi in app_main
			extern bool dac_level;
			extern gpio_num_t dac;
			if (dac_level && dac != GPIO_NONE)
			{
				gpio_set_level(dac, dac_level ? 1 : 0);
			}
			esp_err_t err = esp_wifi_stop(); // stop wifi before restart
			ESP_LOGD(TAG, "esp_wifi_stop returned: %s", esp_err_to_name(err));
			vTaskDelay(pdMS_TO_TICKS(1000));
			esp_restart(); // Restart the ESP32
		}
	}

	typeScreen estate = snull;
#if USE_PCNT_ENCODER
	// Process encoder movement every ENC_CYCLES
	if (enc->ReadCycleCount++ == ENC_CYCLES)
	{
		int16_t newValue = getValue(enc);
		if (newValue != 0) // no need to process if encoder was not moved
		{
			deepSleepActivity();
			if (menuActive)
			{
				moveEncoderMenu(newValue);
				enc->ReadCycleCount = 0;
				return;
			}
			if (enc->button == Held)
				enc->keyDownTicks = 0;					  // reset long press detection counter (single encoder secondary function )
			bool heldRotate = newButton == Held || getPinState(enc) == getpinsActive(enc);
			typeScreen secondaryScreen = role ? sstation : svolume;
			if (isEncoder0 && isEncoder1 && enc == encoder0 && bl_gpio != GPIO_NONE)
				secondaryScreen = sbrightness;
			if (heldRotate && heldRotateScreen == snull)
			{
				heldRotateScreen = secondaryScreen;
				heldRotateEncoder = enc;
			}
			if ((isEncoder0 ^ isEncoder1) && (!isEsplay)) // one encoder and not esplay
			{
				if (role)
					estate = sstation;
				else
					estate = svolume;
			}
			// held and rotate logic - secondary function
			if (heldRotateScreen == secondaryScreen && heldRotateEncoder == enc)
			{
				if (secondaryScreen == sstation)
					evtStation(newValue);
				else if (secondaryScreen == svolume)
					setEncoderVolume(enc, newValue);
				else
					setRelblv(newValue);
			}
			else if (heldRotate)
			{
				// If two encoders are present and this is the volume encoder (encoder0),
				// and a backlight GPIO is configured, use held+rotate to control LCD backlight
				// instead of station/volume swap. Otherwise fall back to original behavior.
				if ((enc == encoder0) && isEncoder0 && isEncoder1)
				{
					if (bl_gpio != GPIO_NONE)
					{
						setRelblv(newValue);
					}
					else
					{
						if (stateScreen != (role ? sstation : svolume))
							role ? evtStation(newValue) : setEncoderVolume(enc, newValue);
					}
				}
				else
				{
					if (stateScreen != (role ? sstation : svolume))
						role ? evtStation(newValue) : setEncoderVolume(enc, newValue);
				}
			}
			else // if not Held - main ecnoder function
			{
				if ((stateScreen != estate) && (newValue != 0))
				{
					if (role)
						setEncoderVolume(enc, newValue);
					else
						evtStation(newValue);
				}
				else if ((stateScreen == estate) && (newValue != 0))
				{
					if (role)
						evtStation(newValue);
					else
						setEncoderVolume(enc, newValue);
				}
			}
		} // encoder was moved
		enc->ReadCycleCount = 0; // Encoder value processed, we can clear it.
	} // end of PCNT read cycle
#else
	int16_t newValue = -getValue(enc);
	if (newValue != 0)
		deepSleepActivity();
	if (menuActive && newValue != 0)
	{
		moveEncoderMenu(newValue);
		return;
	}
	if (newValue != 0)
		ESP_LOGD(TAG, "encoder value: %d, stateScreen: %d", newValue, stateScreen);
	bool heldRotate = (newButton == Held) && (getPinState(enc) == getpinsActive(enc));
	typeScreen secondaryScreen = role ? sstation : svolume;
	if (isEncoder0 && isEncoder1 && enc == encoder0 && bl_gpio != GPIO_NONE)
		secondaryScreen = sbrightness;
	if (newValue != 0 &&
		(heldRotate || (heldRotateScreen == secondaryScreen && heldRotateEncoder == enc)))
	{
		heldRotateScreen = secondaryScreen;
		heldRotateEncoder = enc;
		if (secondaryScreen == sstation)
			evtStation(newValue);
		else if (secondaryScreen == svolume)
			setEncoderVolume(enc, newValue);
		else
			setRelblv(newValue);
		return;
	}
	if (heldRotate)
	{
		// Two-encoder case: held+rotate on volume encoder adjusts backlight if backlight GPIO configured
		if ((enc == encoder0) && isEncoder0 && isEncoder1)
		{
			if (bl_gpio != GPIO_NONE)
			{
				setRelblv(newValue);
			}
			else
			{
				if (newValue != 0 && stateScreen != (role ? sstation : svolume))
					role ? evtStation(newValue) : setEncoderVolume(enc, newValue);
			}
		}
		else
		{
			if (stateScreen != (role ? sstation : svolume))
				role ? evtStation(newValue) : setEncoderVolume(enc, newValue);
		}
	}
	else
	//  no event on button switch
	{
		typeScreen estate = snull;
		if ((isEncoder0 ^ isEncoder1) && (!isEsplay)) // one button and not esplay
		{
			if (role)
				estate = sstation;
			else
				estate = svolume;
		}

		if ((stateScreen != estate) && (newValue != 0))
		{
			if (role)
				setEncoderVolume(enc, newValue);
			else
				evtStation(newValue);
		}
		if ((stateScreen == estate) && (newValue != 0))
		{
			if (role)
				evtStation(newValue);
			else
				setEncoderVolume(enc, newValue);
		}
	}

#endif
}
void periphLoop()
{
	// encoder0 = volume control or station when pushed
	// encoder1 = station control or volume when pushed
	// button0 = volume control or station when pushed
	// button1 = station control or volume when pushed
	if (isButton0)
		buttonCompute(button0, VCTRL);
	if (isButton1)
		buttonCompute(button1, SCTRL);
	if (!isEsplay)
	{
		if (isEncoder0)
			encoderCompute(encoder0, VCTRL);
		if (isEncoder1)
			encoderCompute(encoder1, SCTRL);
		if (isJoystick0)
			joystickCompute(joystick0, VCTRL);
		if (isJoystick1)
			joystickCompute(joystick1, SCTRL);
	}
	else
	{
		buttonCompute(expButton0, VCTRL);
		buttonCompute(expButton1, SCTRL);
		buttonCompute(expButton2, ECTRL);
	}
}

static void customKeyAssignEvent(uint32_t code);

static bool isIR()
{
	gpio_num_t ir;
	gpio_get_ir_signal(&ir);
	if (ir != GPIO_NONE)
	{
		ESP_LOGD(TAG, "IR GPIO: %d", ir);
		return true;
	}
	else
	{
		ESP_LOGI(TAG, "No IR GPIO defined");
		return false;
	}
}
//-----------------------
// Compute the ir code
//----------------------

void irLoop()
{
	// IR
	event_ir_t evt;
	ir_loop_called = true; // Mark that irLoop has been called
	ESP_LOGV(TAG, "Checking IR events...%d", isCustomKey);
	while (xQueueReceive(event_ir, &evt, 0))
	{
		deepSleepActivity();
		ir_event_count++; // Increment event counter
		uint32_t evtir = ((evt.addr) << 8) | (evt.cmd & 0xFF);

		// Store event in log buffer
		ir_event_log[ir_event_log_idx].code = evtir;
		ir_event_log[ir_event_log_idx].addr = evt.addr;
		ir_event_log[ir_event_log_idx].cmd = evt.cmd;
		ir_event_log[ir_event_log_idx].repeat = evt.repeat_flag;
		ir_event_log[ir_event_log_idx].timestamp = xTaskGetTickCount();
		ir_event_log_idx = (ir_event_log_idx + 1) % IR_EVENT_LOG_SIZE;

		wakeLcd();
		if (getLogLevel() >= ESP_LOG_INFO)
		{
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
			kprintf("IR event: Channel: %x, ADDR: 0x%04lx, CMD: 0x%04lx Code: 0x%lX, REPEAT: %d\r\n",
					evt.channel, (unsigned long)evt.addr, (unsigned long)evt.cmd, (unsigned long)evtir, evt.repeat_flag);
#else
			kprintf("IR event: Channel: %x, ADDR: 0x%04x, CMD: 0x%04x Code: 0x%X, REPEAT: %d\r\n",
					evt.channel, evt.addr, evt.cmd, evtir, evt.repeat_flag);
#endif
		}
		if (assignIdx >= 0)
		{
			if (!evt.repeat_flag)
				customKeyAssignEvent(evtir);
			continue;
		}
		if (!isCustomKey || evtir == 0)
			continue;
		const bool repeat = evt.repeat_flag;
		int key;
		for (key = KEY_UP; key < KEY_MAX; key++)
		{
			if ((evtir == customKey[key][0]) || (evtir == customKey[key][1]))
				break;
		}
		switch (key)
		{
		case KEY_CHANUP:
			evtStation(+1);
			break;
		case KEY_UP:
			evtStation(+1);
			break;
		case KEY_LEFT:
			setRelVolume(-5);
			break;
		case KEY_OK:
			if (!repeat)
				stationOk();
			break;
		case KEY_RIGHT:
			setRelVolume(+5);
			break;
		case KEY_CHANDOWN:
			evtStation(-1);
			break;
		case KEY_DOWN:
			evtStation(-1);
			break;
		case KEY_0:
		case KEY_1:
		case KEY_2:
		case KEY_3:
		case KEY_4:
		case KEY_5:
		case KEY_6:
		case KEY_7:
		case KEY_8:
		case KEY_9:
			if (!repeat)
				nbStation('0' + (key - KEY_0));
			break;
		case KEY_INPUT:
			if (!repeat)
			{
#if CONFIG_BT_SPEAKER_MODE
				if (!_isRadio)
					radioToggle(true);
				else
#endif
					playStationInt(futurNum);
			}
			break;
		case KEY_STOP:
			if (!repeat)
				stopStation();
			break;
		case KEY_INFO:
			if (!repeat)
				toggletime();
			break;
		case KEY_WAKE:
		case KEY_SLEEP:
			if (!repeat)
				checkCommand(9, "sys.sleep");
			break;
		case KEY_VOLUP:
			setRelVolume(+1);
			break;
		case KEY_VOLDOWN:
			setRelVolume(-1);
			break;
		case KEY_MUTE:
			if (!repeat)
				mute();
			break;
		case KEY_BOOT:
			if (!repeat)
				checkCommand(8, "sys.boot");
			break;
		case KEY_PLAY:
			if (!repeat)
				playStationInt(futurNum);
			break;
		case KEY_FAV:
			if (!repeat)
				playStationInt(1);
			break;
		default:
			break;
		}
	}
}

void initButtonDevices()
{
	//	struct device_settings *device;
	gpio_num_t enca0;
	gpio_num_t encb0;
	gpio_num_t encbtn0;
	gpio_num_t enca1;
	gpio_num_t encb1;
	gpio_num_t encbtn1;
	bool abtn0, abtn1;
	gpio_get_encoders(&enca0, &encb0, &encbtn0, &enca1, &encb1, &encbtn1);
	if ((enca1 == GPIO_NONE))
		isEncoder1 = false; // no encoder
	else
#if USE_PCNT_ENCODER
		encoder1 = ClickEncoderInit(enca1, encb1, encbtn1, ((g_device->options32 & T_ENC1) == 0) ? false : true, 1, PCNT_UNIT_1);
#else
		encoder1 = ClickEncoderInit(enca1, encb1, encbtn1, ((g_device->options32 & T_ENC1) == 0) ? false : true, 1);
#endif
	// Initialize encoder 0
	if (enca0 == GPIO_NONE)
		isEncoder0 = false; // no encoder
	else
#if USE_PCNT_ENCODER
		encoder0 = ClickEncoderInit(enca0, encb0, encbtn0, ((g_device->options32 & T_ENC0) == 0) ? false : true, 0, PCNT_UNIT_0);
#else
		encoder0 = ClickEncoderInit(enca0, encb0, encbtn0, ((g_device->options32 & T_ENC0) == 0) ? false : true, 0);
#endif
	// Get button GPIO pins
	gpio_get_buttons(&enca0, &encb0, &encbtn0, &enca1, &encb1, &encbtn1);
	gpio_get_active_buttons(&abtn0, &abtn1);
	// Initialize button 1
	if (enca1 == GPIO_NONE)
		isButton1 = false; // no buttons
	else
		button1 = ClickButtonsInit(enca1, encb1, encbtn1, abtn1);
	// Initialize button 0
	if (enca0 == GPIO_NONE)
		isButton0 = false; // No button 0
	else
		button0 = ClickButtonsInit(enca0, encb0, encbtn0, abtn0);

	if (!option_get_esplay())
	{
		gpio_get_joysticks(&enca0, &enca1);
		if (enca0 == GPIO_NONE)
			isJoystick0 = false; // no joystick
		else
			joystick0 = ClickJoystickInit(enca0);
		if (enca1 == GPIO_NONE)
			isJoystick1 = false; // no joystick
		else
			joystick1 = ClickJoystickInit(enca1);
	}
	else // Esplay joystick on simple expanded GPIO buttons
	{
		// PCF8574 GPIO expander
		// 1: start, 2: select, 3: up, 4: down, 5: left, 6: right, 7: A, 8: B
		isEsplay = true;
		expButton0 = ClickexpButtonsInit(1, 6, 5, 0);
		expButton1 = ClickexpButtonsInit((int8_t)GPIO_NONE, 3, 4, 0);
		expButton2 = ClickexpButtonsInit(2, 7, 8, 0);
	}
}

// custom ir code init from hardware nvs partition
#define hardware "hardware"
void customKeyInit()
{
	customKey_t index;
	nvs_handle handle;

	memset(&customKey, 0, sizeof(uint32_t) * 2 * KEY_MAX);

	if (open_partition(hardware, "custom_ir_space", NVS_READONLY, &handle) != ESP_OK)
		return;

	for (index = KEY_UP; index < KEY_MAX; index++)
	{
		if (index >= KEY_MAX || klab[index] == NULL)
		{
			continue;
		}

		if (!gpio_get_ir_key(handle, klab[index], (uint32_t *)&(customKey[index][0]), (uint32_t *)&(customKey[index][1])))
		{
			close_partition(handle, hardware);

			if (open_partition(hardware, "custom_ir_space", NVS_READWRITE, &handle) == ESP_OK)
			{
				if (nvs_set_str(handle, klab[index], " ") == ESP_OK)
				{
					nvs_commit(handle);
					ESP_LOGI(TAG, "NVS Auto-Template: Missing key '%s' initialized as empty template", klab[index]);
				}
				close_partition(handle, hardware);
			}

			if (open_partition(hardware, "custom_ir_space", NVS_READONLY, &handle) != ESP_OK)
			{
				return;
			}
		}

		isCustomKey = true;
		taskYIELD();
	}
	close_partition(handle, hardware);
}

void customKeyClear()
{
	customKey_t index;
	nvs_handle handle;

	memset(&customKey, 0, sizeof(uint32_t) * 2 * KEY_MAX);
	isCustomKey = false;

	if (open_partition(hardware, "custom_ir_space", NVS_READWRITE, &handle) != ESP_OK)
		return;

	for (index = KEY_UP; index < KEY_MAX; index++)
	{
		if (index >= KEY_MAX || klab[index] == NULL)
		{
			continue;
		}
		nvs_set_str(handle, klab[index], " ");
		ESP_LOGI(TAG, "NVS Clear: Key name '%s' preserved with empty value", klab[index]);
		taskYIELD();
	}

	nvs_commit(handle);
	close_partition(handle, hardware);
}

// interactive assignment of IR codes
static void customKeyAssignPrompt()
{
	kprintf("##IR assign: press the button for %s (current: %lx %lx), ir.skip or encoder click = skip, ir.stop = end#\r\n",
			klab[assignIdx], (unsigned long)customKey[assignIdx][0], (unsigned long)customKey[assignIdx][1]);
}

static void customKeyAssignNext()
{
	if (assignIdx + 1 < KEY_MAX)
	{
		assignIdx++;
		customKeyAssignPrompt();
	}
	else
	{
		assignIdx = -1;
		kprintf("##IR assign: done#\r\n");
	}
}

static void customKeyStore(customKey_t index)
{
	nvs_handle handle;
	char value[24];

	if (open_partition(hardware, "custom_ir_space", NVS_READWRITE, &handle) != ESP_OK)
	{
		kprintf("##IR assign: NVS error#\r\n");
		return;
	}
	snprintf(value, sizeof(value), "%lx %lx", (unsigned long)customKey[index][0], (unsigned long)customKey[index][1]);
	if (nvs_set_str(handle, klab[index], value) == ESP_OK)
		nvs_commit(handle);
	close_partition(handle, hardware);
}

// Assign the received code to the current key: an empty key gets the code twice,
// a key that already has a code gets the code as its second value.
static void customKeyAssignEvent(uint32_t code)
{
	customKey_t index = (customKey_t)assignIdx;

	if (customKey[index][0] == 0)
	{
		customKey[index][0] = code;
		customKey[index][1] = code;
	}
	else
		customKey[index][1] = code;
	if (code != 0)
	{
		customKeyStore(index);
		isCustomKey = true;
		kprintf("##IR assign: %s = %lx %lx#\r\n", klab[index], (unsigned long)customKey[index][0], (unsigned long)customKey[index][1]);
		customKeyAssignNext();
	}
}

// ir.assign: start from the first key
void customKeyAssign()
{
	assignIdx = KEY_UP;
	customKeyAssignPrompt();
}

// ir.skip (or encoder click): leave the current key unchanged, go to the next one
void customKeyAssignSkip()
{
	if (assignIdx < 0)
		kprintf("##IR assign: not active#\r\n");
	else
		customKeyAssignNext();
}

// ir.stop
void customKeyAssignStop()
{
	if (assignIdx < 0)
		return;
	assignIdx = -1;
	kprintf("##IR assign: stopped#\r\n");
}

bool customKeyAssignActive()
{
	return assignIdx >= 0;
}

void customKeyList()
{
	kprintf("##IR keys: name  code1  code2 (- = not assigned)#\r\n");
	for (int i = KEY_UP; i < KEY_MAX; i++)
	{
		char c0[12] = "-", c1[12] = "-";
		if (customKey[i][0])
			snprintf(c0, sizeof(c0), "%06X", (unsigned)customKey[i][0]);
		if (customKey[i][1])
			snprintf(c1, sizeof(c1), "%06X", (unsigned)customKey[i][1]);
		kprintf("##IR %-9s %s %s#\r\n", klab[i], c0, c1);
	}
}

void ActiveAction(uint8_t action)
{
	switch (action)
	{
	case 1: // top left
		evtStation(+1);
		if (rptInterval == 0)
			rptInterval = LOREPEAT;
		break;
	case 2: // top middle
		toggletime();
		break;
	case 3: // top right
		setRelVolume(+1);
		if (rptInterval == 0)
			rptInterval = LOREPEAT;
		break;
	case 4: // middle right
		setRelblv(+2);
		if (rptInterval == 0)
			rptInterval = SHREPEAT;
		break;
	case 5: // bottom right
		setRelVolume(-1);
		if (rptInterval == 0)
			rptInterval = LOREPEAT;
		break;
	case 6: // bottom middle
		if (itLcdOut == 0)
		{
			itLcdOut = 1;
		}
		if (itLcdOut == 2)
		{
			wakeLcd();
		}

		break;
	case 7: // bottom left
		evtStation(-1);
		if (rptInterval == 0)
			rptInterval = LOREPEAT;
		break;
	case 8: // middle left
		setRelblv(-2);
		if (rptInterval == 0)
			rptInterval = SHREPEAT;
		break;
	case 9: // center
		startStop();
		rptInterval = 0; // no repeat for center
		break;
	default:
		break;
	}
}

// touch loop
#ifndef CONFIG_NO_XPT2046
void touchLoop()
{
	if (haveTouch())
	{
		static TouchState tState = RELEASED;
		static TouchState lastState = RELEASED;
		static TickType_t lastTick = 0;
		static TickType_t pressStart = 0;
		static uint8_t activeAction = 0;
		static bool actionHandled = false;

		int tx, ty;
		bool touched = xpt_read_touch(&tx, &ty, 0);
		TickType_t now = xTaskGetTickCount();

		if (!touched)
		{
			tState = RELEASED;
			actionHandled = false;
			lastState = RELEASED;
			rptInterval = 0; // reset interval przy RELEASE
			return;
		}
		else
		{
			deepSleepActivity();
			if (tState == RELEASED)
			{
				ESP_LOGD(TAG, "tx: %d, ty: %d", tx, ty);
				uint16_t width = GetWidth();
				uint16_t height = GetHeight();
				uint16_t x1 = width / 3;
				uint16_t x2 = 2 * width / 3;
				uint16_t y1 = height / 3;
				uint16_t y2 = 2 * height / 3;
				if (ty < y1)
				{
					if (tx < x1)
						activeAction = 1;
					else if (tx < x2)
						activeAction = 2;
					else
						activeAction = 3;
				}
				else if (ty < y2)
				{
					if (tx > x2)
						activeAction = 4;
					else if (tx < x1)
						activeAction = 8;
					else
						activeAction = 9;
				}
				else
				{
					if (tx > x2)
						activeAction = 5;
					else if (tx < x1)
						activeAction = 7;
					else
						activeAction = 6;
				}
				if (tState == RELEASED)
				{
					tState = CLICK;
					pressStart = now;
					if (!actionHandled)
					{
						ActiveAction(activeAction);
						actionHandled = true;
					}
					return;
				}
			}
			if (tState == CLICK && (now - pressStart > RPTTRESHOLD))
			{
				if (activeAction != 9)
					tState = HOLD;
			}
			if (tState == HOLD && rptInterval > 0)
			{
				if (lastState != HOLD)
				{
					ActiveAction(activeAction);
					lastTick = now;
				}
				else if ((now - lastTick) >= rptInterval)
				{
					ActiveAction(activeAction);
					lastTick = now;
				}
			}

			lastState = tState;
		}
	}
}
#endif
static uint8_t divide = 0;
// indirect call to service
IRAM_ATTR void multiService() // every 1ms
{
#if USE_PCNT_ENCODER == 0
	// ISR need to check encoders evry 1ms
	if (isEncoder0)
		service(encoder0);
	if (isEncoder1)
		service(encoder1);
#endif
	if (divide++ == 10) // only every 10ms
	{
#if USE_PCNT_ENCODER
		// with PCNT dont't need to check encoders evry 1ms
		if (isEncoder0)
			service(encoder0);
		if (isEncoder1)
			service(encoder1);
#endif
		// Process buttons and joysticks
		if (isButton0)
			serviceBtn(button0);
		if (isButton1)
			serviceBtn(button1);
		if (!isEsplay)
		{
			if (isJoystick0)
				serviceJoystick(joystick0);
			if (isJoystick1)
				serviceJoystick(joystick1);
		}
		else
		{
			serviceBtn(expButton0);
			serviceBtn(expButton1);
			serviceBtn(expButton2);
		}
		divide = 0;
	}
}
//--------------------
// LCD display task
//--------------------

void task_lcd(void *pvParams)
{
	event_lcd_t evt;  // lcd event
	evt.lline = NULL; // no line
	event_lcd_t evt1; // lcd event
	ESP_LOGD(TAG, "task_lcd Started, LCD Type %d", lcd_type);
	defaultStateScreen = (g_device->options32 & T_TOGGLETIME) ? stime : smain;
	volume = getIvol();
	static time_t last_lcd_ts = 0;
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
	if (isColor)
		setVolumeUcg(volume);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
	if (!isColor)
		setVolumeU8g2(volume);
#endif
	option_get_lcd_blv(&blv); // init backlight value;
	ESP_LOGD(TAG, "lcd backlight %d", blv);
	if (blv > 100)
	{
		blv = 100;
	}
	backlight_percentage_set(blv);

	if (lcd_type != LCD_NONE)
		drawFrame();

	while (1)
	{

		if (itLcdOut == 1) // switch off the lcd
		{
			sleepLcd();
		}

		if (lcd_type != LCD_NONE)
		{
			if (stateScreen == stime)
			{
				if (timestamp != last_lcd_ts)
				{
					last_lcd_ts = timestamp;
					mTscreen = MTREFRESH;
					drawScreen();
				}
#if defined(CONFIG_DISPLAY_TYPE_COLOR) || defined(CONFIG_DISPLAY_TYPE_ALL)
				if (isColor && !itLcdOut && timerScroll >= UCG_FAST_REFRESH_INTERVAL_MS)
				{
					drawAudioLevelMeterUcg();
					timerScroll = 0;
				}
#endif
			}
			else
			{
				unsigned scroll_interval = 500;
#if defined(CONFIG_DISPLAY_TYPE_COLOR) || defined(CONFIG_DISPLAY_TYPE_ALL)
				if (stateScreen == smain && isColor && smoothScrollUcgSupported())
					scroll_interval = UCG_FAST_REFRESH_INTERVAL_MS;
#endif
				if (timerScroll >= scroll_interval)
				{
					if (stateScreen == smain)
					{
						scroll();
						mTscreen = MTREFRESH;
					} // display time
					drawScreen();
					timerScroll = 0;
				}
			}
		}


		if (event_lcd != NULL)
			while (xQueueReceive(event_lcd, &evt, 0))
			{
				//			if (lcd_type == LCD_NONE) continue;
				if (evt.lcmd != lmeta)
					ESP_LOGD(TAG, "event_lcd: %d, %d, mTscreen: %d", evt.lcmd, (int)evt.lline, mTscreen);
				else
					ESP_LOGD(TAG, "event_lcd: %d,  %s, mTscreen: %d", evt.lcmd, evt.lline, mTscreen);
				switch (evt.lcmd)
				{
				case lmeta:
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
					if (isColor)
						metaUcg(evt.lline);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
					if (!isColor)
						metaU8g2(evt.lline);
#endif
					wakeLcd();
					// Only free evt.lline if it was allocated
					if (evt.lline != NULL)
					{
						free(evt.lline);
						evt.lline = NULL;
					}
					break;
				case licy4:
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
					if (isColor)
						icy4Ucg(evt.lline);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
					if (!isColor)
						icy4U8g2(evt.lline);
#endif
					if (evt.lline != NULL)
					{
						free(evt.lline);
						evt.lline = NULL;
					}
					break;
				case licy0:
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
					if (isColor)
						icy0Ucg(evt.lline);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
					if (!isColor)
						icy0U8g2(evt.lline);
#endif
					if (evt.lline != NULL)
					{
						free(evt.lline);
						evt.lline = NULL;
					}
					break;
				case lnameset:
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
					if (isColor)
					{
						namesetUcg(evt.lline);
						statusUcg("STARTING");
					}
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
					if (!isColor)
					{
						namesetU8g2(evt.lline);
						statusU8g2("STARTING");
					}
#endif
					if (defaultStateScreen != stime)
						Screen(smain);
					wakeLcd();
					if (evt.lline != NULL && evt.lline != g_device->BTname)
					{
						free(evt.lline);
						evt.lline = NULL;
					}
					break;
				case lstop:
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
					if (isColor)
						statusUcg(stopped);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
					if (!isColor)
						statusU8g2(stopped);
#endif
					if (defaultStateScreen != stime)
						Screen(smain);
					wakeLcd();
					break;
				case lplay:
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
					if (isColor)
						playingUcg();
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
					if (!isColor)
						playingU8g2();
#endif
					break;
				case lvol:
					// ignore it if the next is a lvol
					if (xQueuePeek(event_lcd, &evt1, 0))
						if (evt1.lcmd == lvol)
							break;
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
					if (isColor)
						setVolumeUcg(volume);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
					if (!isColor)
						setVolumeU8g2(volume);
#endif
					if (dvolume)
					{
						Screen(svolume);
						wakeLcd();
					}
					dvolume = true;
					break;
				case lovol:
					dvolume = false; // don't show volume on start station
					break;
				case estation:
					if (xQueuePeek(event_lcd, &evt1, 0))
						if (evt1.lcmd == estation)
						{
							evt.lline = NULL;
							break;
						}
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
					ESP_LOGD(TAG, "estation val: %lu", (uint32_t)evt.lline);
#else
					ESP_LOGD(TAG, "estation val: %d", (uint32_t)evt.lline);
#endif
					changeStation((uint32_t)evt.lline);
					Screen(sstation);
					wakeLcd();
					evt.lline = NULL; // just a number
					break;
				case eclrs:
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
					if (isColor)
						ucg_ClearScreen(&ucg);
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
					if (!isColor)
						u8g2_ClearDisplay(&u8g2);
#endif
					break;
				case escreen:
					Screen((uint32_t)evt.lline);
					wakeLcd();
					evt.lline = NULL; // just a number Don't free
					break;
				case etoggle:
					defaultStateScreen = (stateScreen == smain) ? stime : smain;
					(stateScreen == smain) ? Screen(stime) : Screen(smain);
					g_device->options32 = (defaultStateScreen == smain) ? g_device->options32 & NT_TOGGLETIME : g_device->options32 | T_TOGGLETIME;
					wakeLcd();
					saveDeviceSettings(g_device);
					break;
				default:;
				}
				if (evt.lline != NULL)
					vTaskDelay(pdMS_TO_TICKS(10));
				evt.lline = NULL;
				vTaskDelay(pdMS_TO_TICKS(10));
			}
		if ((event_lcd) && (!uxQueueMessagesWaiting(event_lcd)))
			vTaskDelay(pdMS_TO_TICKS(20));
		vTaskDelay(pdMS_TO_TICKS(10));
	}
	vTaskDelete(NULL);
}

//-------------------
// Main task of addon
//-------------------
#ifndef CONFIG_NO_IRNEC
extern void rmt_nec_rx_task();
#endif
void task_addon(void *pvParams)
{
	xTaskHandle pxCreatedTask;
	deepSleepActivity();
	customKeyInit();
	initButtonDevices();
	adcInit();
	gpio_get_lcd_backlightl(&bl_gpio);
	serviceAddon = &multiService;
	; // connect the 1ms interruption
	futurNum = getCurrentStation();
	bool _isIR = isIR();
	if (_isIR) // don't start task if there is no IR
	{
		ESP_LOGD(TAG, "IR TASK STARTING");
		// ir
		//  queue for events of the IR nec rx
		event_ir = xQueueCreate(5, sizeof(event_ir_t));
		ESP_LOGD(TAG, "event_ir: %x", (int)event_ir);
#ifndef CONFIG_NO_IRNEC
		xTaskCreatePinnedToCore(rmt_nec_rx_task, "rmt_nec_rx_task", 2148, NULL, PRIO_RMT, &pxCreatedTask, CPU_RMT);
		ESP_LOGD(TAG, "%s task: %x", "rmt_nec_rx_task", (unsigned int)pxCreatedTask);
#endif
	}
	else
	{
		ESP_LOGI(TAG, "No IR GPIO defined, IR task will not start");
	}

#if !CONFIG_DISPLAY_TYPE_NONE
	if (g_device->lcd_type != LCD_NONE)
	{
		// queue for events of the lcd
		event_lcd = xQueueCreate(32, sizeof(event_lcd_t));
		ESP_LOGD(TAG, "event_lcd: %x", (int)event_lcd);
#if CONFIG_IDF_TARGET_ESP32S3
		xTaskCreatePinnedToCore(task_lcd, "task_lcd", 2800, NULL, PRIO_LCD, &pxTaskLcd, CPU_LCD); // #memchange 2304
#else
		xTaskCreatePinnedToCore(task_lcd, "task_lcd", 4096, NULL, PRIO_LCD, &pxTaskLcd, CPU_LCD); // #memchange 2304
#endif
		ESP_LOGD(TAG, "%s task: %x", "task_lcd", (unsigned int)pxTaskLcd);
#ifndef CONFIG_NO_XPT2046
		getTaskLcd(&pxTaskLcd); // give the handle to xpt
#endif
	}
#endif

	while (1)
	{
		adcLoop();	  // compute the adc keyboard and battery
		periphLoop(); // compute the encoder the buttons and joysticks
#ifndef CONFIG_NO_IRNEC
		if (_isIR)
			irLoop(); // compute the ir if task started
#endif
#ifndef CONFIG_NO_XPT2046
		touchLoop(); // compute the touch screen
#endif
		if (itAskTime) // time to ntp. Don't do that in interrupt.
		{
			if (ntp_get_time(&dt))
			{
				applyTZ(dt);
				timestamp = mktime(dt);
				syncTime = true;
			}
		}

		TickType_t deepSleepNow = xTaskGetTickCount();
		bool streamActive = _isRadio ? state : bt_connected;
		if (_inAPmode || streamActive)
			deepSleepLastActivity = deepSleepNow;

		uint32_t idleMinutes = deepSleepIdleMinutes();
		if (!_inAPmode && !streamActive && idleMinutes > 0 &&
			((uint64_t)(deepSleepNow - deepSleepLastActivity) * portTICK_PERIOD_MS) >=
				((uint64_t)idleMinutes * 60000ULL))
		{
			ESP_LOGI(TAG, "Inactivity timeout reached after %u min; entering deep sleep", (unsigned)idleMinutes);
			deepSleepStart();
		}

		if (menuActive && (TickType_t)(xTaskGetTickCount() - menuLastActivity) >= pdMS_TO_TICKS(2000))
			closeEncoderMenu();

		if (timerScreen >= 3) //  sec timeout transient screen
		{
			adcBatLoop(); // every 3 sec, check battery
			timerScreen = 0;

			// Only in BT mode
			if (!_isRadio)
			{
				// If current screen is not smain or stime, allow timer to switch back
				if (stateScreen != smain && stateScreen != stime && stateScreen != snull && stateScreen != smenu)
				{
					evtScreen(defaultStateScreen);
				}
				// Do NOT auto-switch between smain <-> stime in BT mode
			}
			else
			{
				// Original radio mode logic
				if ((stateScreen != defaultStateScreen) && (stateScreen != snull) && (stateScreen != smenu))
				{
					// Play the changed station on return to main screen
					if (strlen(irStr) > 0)
					{
						futurNum = atoi(irStr);
						if (futurNum > 254)
							futurNum = 0;
						playable = true;
						// clear the number
						irStr[0] = 0;
					}
					if ((strlen(
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
							 isColor ? getNameNumUcg() :
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
							 !isColor ? getNameNumU8g2()
									  :
#endif
									  "") != 0) &&
						playable
#if CONFIG_DISPLAY_TYPE_COLOR || CONFIG_DISPLAY_TYPE_ALL
						&& (!isColor || (futurNum != atoi(getNameNumUcg())))
#endif
#if CONFIG_DISPLAY_TYPE_MONO || CONFIG_DISPLAY_TYPE_ALL
						&& (isColor || (futurNum != atoi(getNameNumU8g2())))
#endif
					)
					{
						playStationInt(futurNum);
						vTaskDelay(pdMS_TO_TICKS(20));
					}
					if (!itAskStime)
					{
						if (stateScreen != defaultStateScreen)
							evtScreen(defaultStateScreen);
					}
				}
				if (itAskStime && (stateScreen != stime))
					evtScreen(stime);
			}
		}
		vTaskDelay(pdMS_TO_TICKS(20));
	}
	vTaskDelete(NULL);
}

// force a new dt ntp fetch
void addonDt()
{
	if (_isRadio)
	{
		syncTime = false; // ntp sync once per hour should be enough
	}
	else
	{
		syncTime = true; // syncTime is Always valid in BT
	}
}

////////////////////////////////////////
// parse the karadio received line and do the job
void addonParse(const char *fmt, ...)
{
	event_lcd_t evt;
	char *line = NULL;
	int rlen;
	line = (char *)kmalloc(1024);
	if (line == NULL)
		return;
	line[0] = 0;
	strcpy(line, "ok\n");

	va_list ap;
	va_start(ap, fmt);
	rlen = vsnprintf(line, 1024, fmt, ap);
	va_end(ap);
	if (rlen < 0 || rlen >= 1024)
	{
		free(line);
		return;
	}
	char *tmp = realloc(line, rlen + 1);
	if (tmp == NULL)
	{
		free(line);
		return;
	}
	line = tmp;
	ESP_LOGV(TAG, "LINE: %s", line);
	evt.lcmd = -1;
	char *ici;

	////// Meta title  ##CLI.META#:
	if ((ici = strstr(line, "META#: ")) != NULL)
	{
		evt.lcmd = lmeta;
		evt.lline = kmalloc(strlen(ici) + 1);
		strcpy(evt.lline, ici);
	}
	else
		////// ICY4 Description  ##CLI.ICY4#:
		if ((ici = strstr(line, "ICY4#: ")) != NULL)
		{
			evt.lcmd = licy4;
			evt.lline = kmalloc(strlen(ici) + 1);
			strcpy(evt.lline, ici);
		}
		else
			////// ICY0 station name   ##CLI.ICY0#:
			if ((ici = strstr(line, "ICY0#: ")) != NULL)
			{
				evt.lcmd = licy0;
				evt.lline = kmalloc(strlen(ici) + 1);
				strcpy(evt.lline, ici);
			}
			else
				////// STOPPED  ##CLI.STOPPED#
				if (((ici = strstr(line, "STOPPED")) != NULL) && (strstr(line, "C_HDER") == NULL) && (strstr(line, "C_PLIST") == NULL))
				{
					state = false;
					evt.lcmd = lstop;
					evt.lline = NULL;
				}
				else
					//////Nameset    ##CLI.NAMESET#:
					if ((ici = strstr(line, "MESET#: ")) != NULL)
					{
						evt.lcmd = lnameset;
						evt.lline = kmalloc(strlen(ici) + 1);
						strcpy(evt.lline, ici);
						ESP_LOGD(TAG, "Debug: Nameset: %s", evt.lline);
					}
					else
						//////Playing    ##CLI.PLAYING#
						if ((ici = strstr(line, "YING#")) != NULL)
						{
							state = true;
							itAskStime = false;
							evt.lcmd = lplay;
							evt.lline = NULL;
						}
						else
							//////Volume   ##CLI.VOL#:
							if ((ici = strstr(line, "VOL#:")) != NULL)
							{
								if (*(ici + 6) != 'x') // ignore help display.
								{
									uint16_t new_volume = atoi(ici + 6);
									if (new_volume != volume)
									{
										volume = new_volume;
										evt.lcmd = lvol;
										evt.lline = NULL;
									}
								}
							}
							else
								//////Volume offset    ##CLI.OVOLSET#:
								if ((ici = strstr(line, "OVOLSET#:")) != NULL)
								{
									evt.lcmd = lovol;
									evt.lline = NULL;
								}

	if (evt.lcmd != -1 && lcd_type != LCD_NONE && event_lcd != NULL)
	{
		if (xQueueSend(event_lcd, &evt, 0) != pdTRUE)
		{
			// If send fails, free evt.lline to avoid memory leak
			if (evt.lline != NULL)
			{
				free(evt.lline);
				evt.lline = NULL;
			}
		}
		else if (pxTaskLcd == NULL) // evt.lline is cleaned in task_lcd but if task is not running
		{
			free(evt.lline);
			evt.lline = NULL;
		}
	}
	free(line);
}
// Helper: return true if GPIO can be used as RTC IO (required for EXT1 wake)
bool is_rtc_gpio(gpio_num_t g)
{
#if CONFIG_IDF_TARGET_ESP32S3
	return ((g >= GPIO_NUM_0 && g <= GPIO_NUM_18) || g == GPIO_NUM_21);
#else
	switch (g)
	{
	case GPIO_NUM_0:
	case GPIO_NUM_2:
	case GPIO_NUM_4:
	case GPIO_NUM_12:
	case GPIO_NUM_13:
	case GPIO_NUM_14:
	case GPIO_NUM_15:
	case GPIO_NUM_25:
	case GPIO_NUM_26:
	case GPIO_NUM_27:
	case GPIO_NUM_32:
	case GPIO_NUM_33:
	case GPIO_NUM_34:
	case GPIO_NUM_35:
	case GPIO_NUM_36:
	case GPIO_NUM_37:
	case GPIO_NUM_38:
	case GPIO_NUM_39:
		return true;
	default:
		return false;
	}
#endif
}
/** Enter ESP32 Deep Sleep with the configured wakeup options, and powerdown peripherals, */
void deepSleepStart(void)
{
	if (itLcdOut != 2)
		sleepLcd();
	extern bool dac_level;
	extern gpio_num_t dac;
	if (dac_level && dac != GPIO_NONE)
	{
		gpio_set_level(dac, dac_level ? 0 : 1);
	}
	// save the volume if needed on stop state
	bool static isWakext0 = false;
	bool static isWakext1 = false;
	bool static isWakeTimer = false;
	gpio_num_t deepSleep_io;
	bool deepSleepLevel;
	gpio_get_pinSleep(&deepSleep_io, &deepSleepLevel);
	uint32_t wake_code_alt = customKey[KEY_WAKE][1];
	uint32_t wake_code = customKey[KEY_WAKE][0];
	set_stub_ir_codes(wake_code, wake_code_alt);
	if ((IR_WAKE_CMD != 0 || IR_WAKE_CMD_ALT != 0) && rtc_ir_pin >= 0 && is_rtc_gpio((gpio_num_t)rtc_ir_pin))
	{
		rtc_ir_flipped = 0;
		uint64_t ext1_pin_mask = (1ULL << rtc_ir_pin);
#if CONFIG_IDF_TARGET_ESP32S3
		esp_sleep_enable_ext1_wakeup(ext1_pin_mask, ESP_EXT1_WAKEUP_ANY_LOW);
#elif CONFIG_IDF_TARGET_ESP32
		esp_sleep_enable_ext1_wakeup(ext1_pin_mask, ESP_EXT1_WAKEUP_ALL_LOW);
#endif
		ESP_LOGI(TAG, "sleep: EXT1 armed for IR. Primary: 0x%08lX, Alt: 0x%08lX",
				 (unsigned long)IR_WAKE_CMD, (unsigned long)IR_WAKE_CMD_ALT);
		isWakext1 = true;
	}
	else
	{
		isWakext1 = false;
		ESP_LOGI(TAG, "sleep: EXT1 bypassed. No valid IR wake codes or invalid RTC pin");
		// ESP_LOGW(TAG, "IR_WAKE_CMD: 0x%08lX, IR_WAKE_CMD_ALT: 0x%08lX, rtc_ir_pin: %d", (unsigned long)IR_WAKE_CMD, (unsigned long)IR_WAKE_CMD_ALT, rtc_ir_pin);
	}

	uint64_t current_counter = 0;
	uint64_t alarm_value = 0;
	uint64_t wake_time_us = 0;
	uint32_t seconds = 0;
	uint32_t minutes = 0;
	char buf[16];

	timer_get_alarm_value(TIMERGROUP, wakeTimer, &alarm_value);

	if (alarm_value > 0ULL)
	{
		timer_get_counter_value(TIMERGROUP, wakeTimer, &current_counter);
		if (alarm_value > current_counter)
		{
			wake_time_us = (alarm_value - current_counter) / 5ULL;
			esp_sleep_enable_timer_wakeup(wake_time_us);
			isWakeTimer = true;
			wake_time_us /= 1000000ULL; // timer armed convert to seconds
			minutes = (uint32_t)(wake_time_us / 60ULL);
			seconds = (uint32_t)(wake_time_us % 60ULL);
			sprintf(buf, " %u m  %u s", minutes, seconds);
		}
		else
		{
			isWakeTimer = false;
		}
	}
	else
	{
		isWakeTimer = false;
	}

	uint32_t configuredWakeMinutes = deepSleepWakeMinutes();
	if (configuredWakeMinutes > 0)
	{
		wake_time_us = (uint64_t)configuredWakeMinutes * 60ULL * 1000000ULL;
		esp_sleep_enable_timer_wakeup(wake_time_us);
		isWakeTimer = true;
		minutes = configuredWakeMinutes;
		seconds = 0;
		sprintf(buf, " %u m", minutes);
	}
	if (deepSleep_io != GPIO_NONE && is_rtc_gpio(deepSleep_io))
	{
		if (gpio_get_level(deepSleep_io) == !deepSleepLevel)
		{
			bool hit = false;
			for (int i = 0; i < 5; ++i)
			{
				if (gpio_get_level(deepSleep_io) == !deepSleepLevel)
				{
					hit = true;
					break;
				}
				vTaskDelay(pdMS_TO_TICKS(10));
			}
			if (hit)
			{
				esp_sleep_enable_ext0_wakeup(deepSleep_io, !deepSleepLevel);
				ESP_LOGI(TAG, "sleep: EXT0 armed for Wakeup (line stabilized)");
				isWakext0 = true;
			}
			else
			{
				ESP_LOGI(TAG, "sleep: Deep Sleep GPIO already triggered, bypassing EXT0 wake.");
				isWakext0 = false;
			}
		}
		else
		{
			esp_sleep_enable_ext0_wakeup(deepSleep_io, !deepSleepLevel);
			ESP_LOGI(TAG, "sleep: EXT0 armed for Wakeup");
			isWakext0 = true;
		}
		vTaskDelay(pdMS_TO_TICKS(50));
	}

	if (!isWakext0 && !isWakext1 && !isWakeTimer)
	{
		ESP_LOGW(TAG, "sleep: No wake source configured");
	}
	else
	{
		ESP_LOGI(TAG, "sleep: Entering deep sleep ext0: %s, %d, %d, ext1: %s, %d, timer: %s, %s",
				 isWakext0 ? "armed" : "bypassed", deepSleep_io, !deepSleepLevel,
				 isWakext1 ? "armed" : "bypassed", rtc_ir_pin,
				 isWakeTimer ? "armed" : "bypassed", buf);
		if (g_device->vol != getIvol())
		{
			g_device->vol = getIvol();
			saveDeviceSettings(g_device);
			vTaskDelay(pdMS_TO_TICKS(50));
		}
		vTaskDelay(pdMS_TO_TICKS(500));
		gettimeofday(&sleep_enter_time, NULL);
		esp_deep_sleep_start();
	}
}

// IR diagnostics
uint32_t ir_get_event_count(void)
{
	return ir_event_count;
}

bool ir_is_loop_called(void)
{
	return ir_loop_called;
}

bool ir_get_is_custom_key(void)
{
	return isCustomKey;
}

void ir_get_last_events(ir_event_log_t *events, uint8_t *count)
{
	*count = IR_EVENT_LOG_SIZE;
	for (uint8_t i = 0; i < IR_EVENT_LOG_SIZE; i++)
	{
		events[i] = ir_event_log[i];
	}
}
