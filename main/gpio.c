/******************************************************************************
 *
 * Copyright 2017 karaw(http://www.karawin.fr)
 *
 *******************************************************************************/

#define TAG "GPIO"
// #define LOG_LOCAL_LEVEL ESP_LOG_DEBUG

#include "driver/gpio.h"
#include "gpio.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_types.h"
#include "string.h"
#include "app_main.h"
#include "eeprom.h"
#include "driver/spi_master.h"

spi_device_handle_t vsspi;  // the evice handle of the vs1053 spi
spi_device_handle_t hvsspi; // the device handle of the vs1053 spi high speed
#ifndef CONFIG_USE_VS1053
xSemaphoreHandle vsSPI = NULL;
xSemaphoreHandle hsSPI = NULL;
#else
extern xSemaphoreHandle vsSPI;
extern xSemaphoreHandle hsSPI;
#endif
static xSemaphoreHandle muxnvs = NULL;
const char hardware[] = {"hardware"};
const char option_space[] = {"option_space"};
const char gpio_space[] = {"gpio_space"};
const char label_space[] = {"label_space"};

// init a gpio as output
void gpio_output_conf(gpio_num_t gpio)
{
	gpio_config_t gpio_conf;
	gpio_conf.pin_bit_mask = ((uint64_t)(((uint64_t)1) << gpio));
	gpio_conf.mode = GPIO_MODE_OUTPUT;
	gpio_conf.pull_up_en = GPIO_PULLUP_DISABLE;
	gpio_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
	gpio_conf.intr_type = GPIO_INTR_DISABLE;
	gpio_config(&gpio_conf);
	gpio_set_level(gpio, 1);
}

// open and read the gpio hardware setting
//
esp_err_t open_partition(const char *partition_label, const char *namespace, nvs_open_mode open_mode, nvs_handle *handle)
{
	esp_err_t err;
	if (muxnvs == NULL)
		muxnvs = xSemaphoreCreateMutex();
	xSemaphoreTake(muxnvs, portMAX_DELAY);
	err = nvs_flash_init_partition(partition_label);
	if (err != ESP_OK)
	{
		ESP_LOGD(TAG, "Hardware partition not found");
		return err;
	}
	//	ESP_ERROR_CHECK(nvs_open_from_partition(partition_label, namespace, open_mode, handle));
	err = nvs_open_from_partition(partition_label, namespace, open_mode, handle);
	if (err != ESP_OK)
	{
		ESP_LOGD(TAG, "Namespace %s not found, ERR: %x", namespace, err);
		nvs_flash_deinit_partition(partition_label);
		xSemaphoreGive(muxnvs);
	}
	return err;
}
void close_partition(nvs_handle handle, const char *partition_label)
{
	nvs_commit(handle); // if a write is pending
	nvs_close(handle);
	nvs_flash_deinit_partition(partition_label);
	xSemaphoreGive(muxnvs);
}

void gpio_get_label(char **label)
{
	size_t required_size;
	nvs_handle hardware_handle;
	*label = NULL;
	if (open_partition(hardware, label_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "get label");
		return;
	}
	nvs_get_str(hardware_handle, "L_LABEL", NULL, &required_size);
	if (required_size > 1)
	{
		*label = kmalloc(required_size);
		nvs_get_str(hardware_handle, "L_LABEL", *label, &required_size);
		ESP_LOGV(TAG, "Label: \"%s\"\n Required size: %d", *label, required_size);
	}
	close_partition(hardware_handle, hardware);
}

void gpio_get_comment(char **label)
{
	size_t required_size;
	nvs_handle hardware_handle;
	*label = NULL;
	if (open_partition(hardware, label_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "get comment");
		return;
	}
	nvs_get_str(hardware_handle, "L_COMMENT", NULL, &required_size);
	if (required_size > 1)
	{
		*label = kmalloc(required_size);
		nvs_get_str(hardware_handle, "L_COMMENT", *label, &required_size);
		ESP_LOGV(TAG, "Label: \"%s\"\n Required size: %d", *label, required_size);
	}
	close_partition(hardware_handle, hardware);
}

void gpio_get_spi_bus(uint8_t *spi_no, gpio_num_t *miso, gpio_num_t *mosi, gpio_num_t *sclk)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	if (miso != NULL)
		*miso = PIN_NUM_MISO;
	if (mosi != NULL)
		*mosi = PIN_NUM_MOSI;
	if (sclk != NULL)
		*sclk = PIN_NUM_CLK;
#ifndef CONFIG_IDF_TARGET_ESP32S3
	if (spi_no != NULL)
		*spi_no = VSPI_HOST;
#else // for ESP32S3
	if (spi_no != NULL)
		*spi_no = SPI3_HOST;
#endif
	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "spi_bus");
		return;
	}
	err = ESP_OK;
	if (spi_no != NULL)
		err = nvs_get_u8(hardware_handle, "K_SPI", (uint8_t *)spi_no);
	if (miso != NULL)
		err |= nvs_get_u8(hardware_handle, "P_MISO", (uint8_t *)miso);
	if (mosi != NULL)
		err |= nvs_get_u8(hardware_handle, "P_MOSI", (uint8_t *)mosi);
	if (sclk != NULL)
		err |= nvs_get_u8(hardware_handle, "P_CLK", (uint8_t *)sclk);
	if (err != ESP_OK)
		ESP_LOGD(TAG, "g_get_spi_bus err 0x%x", err);
	close_partition(hardware_handle, hardware);
}

void gpio_get_vs1053(gpio_num_t *xcs, gpio_num_t *rst, gpio_num_t *xdcs, gpio_num_t *dreq)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	*xcs = PIN_NUM_XCS;
	*rst = PIN_NUM_RST;
	*xdcs = PIN_NUM_XDCS;
	*dreq = PIN_NUM_DREQ;

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "vs1053");
		return;
	}
	err = nvs_get_u8(hardware_handle, "P_XCS", (uint8_t *)xcs);
	err |= nvs_get_u8(hardware_handle, "P_RST", (uint8_t *)rst);
	err |= nvs_get_u8(hardware_handle, "P_XDCS", (uint8_t *)xdcs);
	err |= nvs_get_u8(hardware_handle, "P_DREQ", (uint8_t *)dreq);
	if (err != ESP_OK)
		ESP_LOGD(TAG, "g_get_vs1053 err 0x%x", err);
	close_partition(hardware_handle, hardware);
}

void option_get_audio_output(output_mode_t *oom)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	*oom = I2S;
	if (open_partition(hardware, option_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "get_audio");
		return;
	}
	err = nvs_get_u8(hardware_handle, "O_AUDIO", (uint8_t *)oom);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "get_audio err 0x%x", err);
	close_partition(hardware_handle, hardware);
}

bool option_get_esplay()
{
	esp_err_t err;
	bool ret = false;
	nvs_handle hardware_handle;

	if (open_partition(hardware, option_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "get_esplay");
		return ret;
	}
	err = nvs_get_u8(hardware_handle, "O_ESPLAY", (uint8_t *)&ret);
	if (err != ESP_OK)
		ESP_LOGD(TAG, "get_esplay err 0x%x", err);
	close_partition(hardware_handle, hardware);
	return ret;
}

void option_get_lcd_info(uint8_t *enca, uint8_t *rt)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	uint8_t typ, rot;
	// init default
	*enca = g_device->lcd_type;
	*rt = ((g_device->options32) & T_ROTAT) ? 1 : 0;
	if (open_partition(hardware, option_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "lcd_info");
		return;
	}

	err = nvs_get_u8(hardware_handle, "O_LCD_TYPE", (uint8_t *)&typ);
	err |= nvs_get_u8(hardware_handle, "O_LCD_ROTA", (uint8_t *)&rot);
	if (typ != 255)
		*enca = typ;
	if (rot != 255)
		*rt = rot;
	if (*rt)
		*rt = 1;
	if (err != ESP_OK)
		ESP_LOGD(TAG, "oget_lcd_info err 0x%x", err);
	close_partition(hardware_handle, hardware);
}
void option_set_lcd_info(uint8_t enca, uint8_t rt)
{
	esp_err_t err;
	nvs_handle hardware_handle;

	if (open_partition(hardware, option_space, NVS_READWRITE, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "set lcd_info");
		return;
	}

	err = nvs_set_u8(hardware_handle, "O_LCD_TYPE", enca);
	err |= nvs_set_u8(hardware_handle, "O_LCD_ROTA", rt ? 1 : 0);
	if (err != ESP_OK)
		ESP_LOGD(TAG, "oset_lcd_info err 0x%x", err);

	close_partition(hardware_handle, hardware);
}

void option_get_ddmm(uint8_t *enca)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	uint8_t dmm;
	// init default
	*enca = ((g_device->options32) & T_DDMM) ? 1 : 0;
	;

	if (open_partition(hardware, option_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "ddmm");
		return;
	}

	err = nvs_get_u8(hardware_handle, "O_DDMM_FLAG", (uint8_t *)&dmm);

	if (err != ESP_OK)
		ESP_LOGD(TAG, "oget_ddmm err 0x%x", err);
	else
	{
		if (dmm != 255)
			*enca = dmm;
		if (*enca)
			*enca = 1;
	}

	close_partition(hardware_handle, hardware);
}
void option_set_ddmm(uint8_t enca)
{
	esp_err_t err;
	nvs_handle hardware_handle;

	if (open_partition(hardware, option_space, NVS_READWRITE, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "set_ddmm");
		return;
	}

	err = nvs_set_u8(hardware_handle, "O_DDMM_FLAG", enca ? 1 : 0);
	if (err != ESP_OK)
		ESP_LOGD(TAG, "oset_ddmm err 0x%x", err);

	close_partition(hardware_handle, hardware);
}

void option_set_lcd_out(uint32_t enca)
{
	esp_err_t err;
	nvs_handle hardware_handle;

	if (open_partition(hardware, option_space, NVS_READWRITE, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "set_lcd_out");
		return;
	}

	err = nvs_set_u32(hardware_handle, "O_LCD_OUT", enca);
	if (err != ESP_OK)
		ESP_LOGD(TAG, "oset_lcd_out err 0x%x", err);

	close_partition(hardware_handle, hardware);
}
void option_set_lcd_stop(uint32_t enca)
{
	esp_err_t err;
	nvs_handle hardware_handle;

	if (open_partition(hardware, option_space, NVS_READWRITE, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "set_lcd_stop");
		return;
	}

	err = nvs_set_u32(hardware_handle, "O_LCD_STOP", enca);
	if (err != ESP_OK)
		ESP_LOGD(TAG, "oset_lcd_stop err 0x%x", err);

	close_partition(hardware_handle, hardware);
}
void option_set_lcd_blv(int blv)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	if (open_partition(hardware, option_space, NVS_READWRITE, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "set_lcd_blv");
		return;
	}
	err = nvs_set_i32(hardware_handle, "O_LCD_BLV", blv);
	if (err != ESP_OK)
		ESP_LOGD(TAG, "oset_lcd_blv err 0x%x", err);
	close_partition(hardware_handle, hardware);
}

void option_get_lcd_out(uint32_t *enca, uint32_t *encb)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	uint32_t lout;

	// init default lcd_out
	//		*enca = g_device->lcd_out;
	*enca = 0;
	// init default lcd_stop
	*encb = 0;

	if (open_partition(hardware, option_space, NVS_READWRITE, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "lcd_out");
		return;
	}

	err = nvs_get_u32(hardware_handle, "O_LCD_OUT", (uint32_t *)&lout);
	if (err == ESP_ERR_NVS_NOT_FOUND)
	{
		err = nvs_set_u32(hardware_handle, "O_LCD_OUT", *enca);
		lout = *enca;
	}
	if (err != ESP_OK)
	{
		ESP_LOGD(TAG, "oget_lcd_out err 0x%x", err);
	}
	else
	{
		if (lout == 255)
			lout = 0; // special case
		*enca = lout;
	}

	err = nvs_get_u32(hardware_handle, "O_LCD_STOP", (uint32_t *)&lout);
	if (err == ESP_ERR_NVS_NOT_FOUND)
	{
		err = nvs_set_u32(hardware_handle, "O_LCD_STOP", *encb);
		lout = *encb;
	}
	if (err != ESP_OK)
	{
		ESP_LOGI(TAG, "oget_lcd_STOP err 0x%x", err);
	}
	else
	{
		if (lout == 255)
			lout = 0; // special case
		*encb = lout;
	}
	close_partition(hardware_handle, hardware);
}
void option_get_lcd_blv(int *blv)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	int lout;
	*blv = 100;
	if (open_partition(hardware, option_space, NVS_READWRITE, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "lcd_blv");
		return;
	}

	err = nvs_get_i32(hardware_handle, "O_LCD_BLV", (int32_t *)&lout);
	if (err == ESP_ERR_NVS_NOT_FOUND)
	{
		err = nvs_set_i32(hardware_handle, "O_LCD_BLV", *blv);
		//		option_set_lcd_blv(*blv); err = 0;
	}
	if (err != ESP_OK)
	{
		ESP_LOGD(TAG, "oget_lcd_blv err 0x%x", err);
	}
	else
	{
		if (lout == 255)
			lout = 100; // special case
		ESP_LOGV(TAG, "lcd_blv set successfully, value: %d", lout);
		*blv = lout;
	}
	close_partition(hardware_handle, hardware);
}

void gpio_get_ledgpio(gpio_num_t *enca)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	*enca = g_device->led_gpio;

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGD(TAG, "ledgpio");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_LED_GPIO", (uint8_t *)enca);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_ledgpio err 0x%x", err);
	close_partition(hardware_handle, hardware);
}

void gpio_set_ledgpio(gpio_num_t enca)
{
	esp_err_t err;
	nvs_handle hardware_handle;

	if (open_partition(hardware, gpio_space, NVS_READWRITE, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "set_ledgpio");
		return;
	}

	err = nvs_set_u8(hardware_handle, "P_LED_GPIO", enca);
	// err = nvs_set_u8(hardware_handle, "K_SPI", 2);
	
	if (err != ESP_OK)
		ESP_LOGW(TAG, "gpio_set_ledgpio err 0x%x", err);
	
	close_partition(hardware_handle, hardware);

}
void gpio_get_joysticks(gpio_num_t *enca, gpio_num_t *enca1)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	*enca = PIN_JOY_0;
	*enca1 = PIN_JOY_1;

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "joys");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_JOY_0", (uint8_t *)enca);
	err = nvs_get_u8(hardware_handle, "P_JOY_1", (uint8_t *)enca1);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_joysticks err 0x%x", err);

	close_partition(hardware_handle, hardware);
}

// get the active level of buttons
void gpio_get_active_buttons(bool *abtn0, bool *abtn1)
{
	esp_err_t err;
	nvs_handle hardware_handle;

	*abtn0 = 0;
	*abtn1 = 0;
	if (open_partition(hardware, option_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "buttons");
		return;
	}
	err = nvs_get_u8(hardware_handle, "O_BTN0", (uint8_t *)abtn0);
	err = nvs_get_u8(hardware_handle, "O_BTN1", (uint8_t *)abtn1);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_active_buttons err 0x%x", err);

	close_partition(hardware_handle, hardware);
}

void gpio_get_buttons(gpio_num_t *enca, gpio_num_t *encb, gpio_num_t *encc, gpio_num_t *enca1, gpio_num_t *encb1, gpio_num_t *encc1)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	*enca = PIN_BTN0_A;
	*encb = PIN_BTN0_B;
	*encc = PIN_BTN0_C;
	*enca1 = PIN_BTN1_A;
	*encb1 = PIN_BTN1_B;
	*encc1 = PIN_BTN1_C;

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "buttons");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_BTN0_A", (uint8_t *)enca);
	err |= nvs_get_u8(hardware_handle, "P_BTN0_B", (uint8_t *)encb);
	err |= nvs_get_u8(hardware_handle, "P_BTN0_C", (uint8_t *)encc);
	err |= nvs_get_u8(hardware_handle, "P_BTN1_A", (uint8_t *)enca1);
	err |= nvs_get_u8(hardware_handle, "P_BTN1_B", (uint8_t *)encb1);
	err |= nvs_get_u8(hardware_handle, "P_BTN1_C", (uint8_t *)encc1);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_buttons err 0x%x", err);

	close_partition(hardware_handle, hardware);
}

void gpio_get_encoders(gpio_num_t *enca, gpio_num_t *encb, gpio_num_t *encbtn, gpio_num_t *enca1, gpio_num_t *encb1, gpio_num_t *encbtn1)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	if (bigSram()) // default is not compatible (gpio 16 & 17)
	{
		*enca = GPIO_NONE;
		*encb = GPIO_NONE;
		*encbtn = GPIO_NONE;
		*enca1 = GPIO_NONE;
		*encb1 = GPIO_NONE;
		*encbtn1 = GPIO_NONE;
	}
	else
	{
		*enca = PIN_ENC0_A;
		*encb = PIN_ENC0_B;
		*encbtn = PIN_ENC0_BTN;
		*enca1 = PIN_ENC1_A;
		*encb1 = PIN_ENC1_B;
		*encbtn1 = PIN_ENC1_BTN;
	}

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "enc");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_ENC0_A", (uint8_t *)enca);
	err |= nvs_get_u8(hardware_handle, "P_ENC0_B", (uint8_t *)encb);
	err |= nvs_get_u8(hardware_handle, "P_ENC0_BTN", (uint8_t *)encbtn);
	err |= nvs_get_u8(hardware_handle, "P_ENC1_A", (uint8_t *)enca1);
	err |= nvs_get_u8(hardware_handle, "P_ENC1_B", (uint8_t *)encb1);
	err |= nvs_get_u8(hardware_handle, "P_ENC1_BTN", (uint8_t *)encbtn1);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_encoder0 err 0x%x", err);

	close_partition(hardware_handle, hardware);
}
void gpio_get_i2c(gpio_num_t *scl, gpio_num_t *sda, gpio_num_t *rsti2c)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	*scl = PIN_I2C_SCL;
	*sda = PIN_I2C_SDA;
	*rsti2c = PIN_I2C_RST;

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "i2c");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_I2C_SCL", (uint8_t *)scl);
	err |= nvs_get_u8(hardware_handle, "P_I2C_SDA", (uint8_t *)sda);
	err |= nvs_get_u8(hardware_handle, "P_I2C_RST", (uint8_t *)rsti2c);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_i2c err 0x%x", err);

	close_partition(hardware_handle, hardware);
}

void gpio_get_spi_lcd(gpio_num_t *cs, gpio_num_t *a0, gpio_num_t *rstlcd)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	*cs = PIN_LCD_CS;
	*a0 = PIN_LCD_A0;
	*rstlcd = PIN_LCD_RST;

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "spi_lcd");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_LCD_CS", (uint8_t *)cs);
	err |= nvs_get_u8(hardware_handle, "P_LCD_A0", (uint8_t *)a0);
	err |= nvs_get_u8(hardware_handle, "P_LCD_RST", (uint8_t *)rstlcd);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_spi_lcd err 0x%x", err);

	close_partition(hardware_handle, hardware);
}

void gpio_get_ir_signal(gpio_num_t *ir)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	*ir = PIN_IR_SIGNAL;

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "ir");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_IR_SIGNAL", (uint8_t *)ir);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_ir_signal err 0x%x", err);

	close_partition(hardware_handle, hardware);
}

void gpio_get_adc(adc1_channel_t *channel, adc1_channel_t *chanbatt)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default keyboard gpio
	*channel = PIN_ADC;
	*channel = gpioToChannel(*channel);
	// battery gpio
	*chanbatt = PIN_BAT;
	*chanbatt = gpioToChannel(*channel);

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "adc");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_ADC_KBD", (uint8_t *)channel);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_adc kbd err 0x%x", err);
	else
		*channel = gpioToChannel(*channel);

	err = nvs_get_u8(hardware_handle, "P_ADC_BAT", (uint8_t *)chanbatt);
	if (err == ESP_ERR_NVS_NOT_FOUND)
	{
		nvs_set_u8(hardware_handle, "P_ADC_BAT", PIN_BAT);
	}
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_adc bat err 0x%x", err);
	else
		*chanbatt = gpioToChannel(*chanbatt);

	close_partition(hardware_handle, hardware);
}

void gpio_get_i2s(gpio_num_t *lrck, gpio_num_t *bclk, gpio_num_t *i2sdata)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	*lrck = PIN_I2S_LRCK;
	*bclk = PIN_I2S_BCLK;
	*i2sdata = PIN_I2S_DATA;

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "i2s");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_I2S_LRCK", (uint8_t *)lrck);
	err |= nvs_get_u8(hardware_handle, "P_I2S_BCLK", (uint8_t *)bclk);
	err |= nvs_get_u8(hardware_handle, "P_I2S_DATA", (uint8_t *)i2sdata);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_i2s err 0x%x", err);

	close_partition(hardware_handle, hardware);
}

void gpio_get_lcd_backlightl(gpio_num_t *lcdb)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	*lcdb = PIN_LCD_BACKLIGHT;

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "lcdback");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_BACKLIGHT", (uint8_t *)lcdb);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_lcd_backlightl err 0x%x", err);

	close_partition(hardware_handle, hardware);
}

void gpio_get_touch(gpio_num_t *cs)
{
	esp_err_t err;
	nvs_handle hardware_handle;
	// init default
	*cs = PIN_TOUCH_CS;

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "touch");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_TOUCH_CS", (uint8_t *)cs);
	if (err != ESP_OK)
		ESP_LOGW(TAG, "g_get_touch err 0x%x", err);

	close_partition(hardware_handle, hardware);
}

uint8_t gpioToChannel(uint8_t gpio)
{
	if (gpio == GPIO_NONE)
		return GPIO_NONE;
	if (gpio >= 38)
		return (gpio - 36);
	else
		return (gpio - 28);
}

bool gpio_get_ir_key(nvs_handle handle, const char *key, uint32_t *out_value1, uint32_t *out_value2)
{
	bool ret = false;
	*out_value1 = 0;
	*out_value2 = 0;
	size_t required_size = 0;

	// Strictly verify the return code from NVS API
	if (nvs_get_str(handle, key, NULL, &required_size) == ESP_OK && required_size > 1)
	{
		char *string = kmalloc(required_size);
		if (string != NULL) {
			nvs_get_str(handle, key, string, &required_size);
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
			sscanf(string, "%lx %lx", out_value1, out_value2);
#else
			sscanf(string, "%x %x", out_value1, out_value2);
#endif
			free(string);
			ret = true;
		}
	}

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
	ESP_LOGV(TAG, "Key: %s, value1: %lx, value2: %lx, ret: %d", key, *out_value1, *out_value2, ret);
#else
	ESP_LOGV(TAG, "Key: %s, value1: %x, value2: %x, ret: %d", key, *out_value1, *out_value2, ret);
#endif

	return ret;
}

void spi_init()
{
	esp_err_t ret;
	gpio_num_t miso;
	gpio_num_t mosi;
	gpio_num_t sclk;

	uint8_t spi_no; // the spi bus to use
					//	if(!vsSPI) vSemaphoreCreateBinary(vsSPI);
	if (!vsSPI)
		vsSPI = xSemaphoreCreateMutex();
	if (!hsSPI)
		hsSPI = xSemaphoreCreateMutex();
	;

	gpio_get_spi_bus(&spi_no, &miso, &mosi, &sclk);
	if (spi_no > 2)
		return; // Only VSPI and HSPI are valid spi modules.

	spi_bus_config_t buscfg = {
		.miso_io_num = (miso != GPIO_NONE) ? miso : -1,
		.mosi_io_num = mosi,
		.sclk_io_num = sclk,
		.quadwp_io_num = -1,
		.quadhd_io_num = -1,
		//		.flags = SPICOMMON_BUSFLAG_NATIVE_PINS|SPICOMMON_BUSFLAG_MASTER
		.flags = SPICOMMON_BUSFLAG_MASTER };
#ifndef CONFIG_IDF_TARGET_ESP32S3
	ret = spi_bus_initialize(spi_no, &buscfg, 1); // dma
#else
	ret = spi_bus_initialize(spi_no, &buscfg, SPI_DMA_CH_AUTO); // dma
#endif
	assert(ret == ESP_OK);
}

/** Get the GPIO (P_SLEEP) for Deep Sleep power saving mode. */
/*  Get the level (P_LEVEL_SLEEP) of pin (P_SLEEP) that triggers power saving. */
void gpio_get_pinSleep(gpio_num_t *pin, bool *aLevel)
{
	esp_err_t err;
	nvs_handle hardware_handle;

	// init defaults from gpio.h
	*pin = PIN_SLEEP;
	*aLevel = LEVEL_SLEEP;

	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "buttons");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_SLEEP", (uint8_t *)pin);
	err |= nvs_get_u8(hardware_handle, "P_LEVEL_SLEEP", (uint8_t *)aLevel);

	if (err != ESP_OK)
		ESP_LOGW(TAG, "gpio_get_pinDeepSleep err 0x%x", err);

	close_partition(hardware_handle, hardware);
}
void gpio_get_DAC(gpio_num_t *dac, bool *aLevel)
{
	esp_err_t err;
	nvs_handle hardware_handle;

	// init defaults from gpio.h
	*dac = PIN_DAC;
	*aLevel = LEVEL_DAC;
	if (open_partition(hardware, gpio_space, NVS_READONLY, &hardware_handle) != ESP_OK)
	{
		ESP_LOGW(TAG, "DAC Power pin not found");
		return;
	}

	err = nvs_get_u8(hardware_handle, "P_DAC", (uint8_t *)dac);
	err |= nvs_get_u8(hardware_handle, "P_LEVEL_DAC", (uint8_t *)aLevel);

	if (err != ESP_OK)
		ESP_LOGW(TAG, "gpio_get_pinDAC err 0x%x", err);

	close_partition(hardware_handle, hardware);
}


#if CONFIG_BT_SPEAKER_MODE
void gpio_get_bt_bonded_list(bt_bonded_list_t *list)
{
	nvs_handle handle;
	esp_err_t err;
	memset(list, 0, sizeof(bt_bonded_list_t));
	if (open_partition(hardware, BT_PAIRING_NAMESPACE, NVS_READONLY, &handle) != ESP_OK)
		return;
	for (int i = 0; i < MAX_BT_BONDS; ++i)
	{
		char mac_key[40], name_key[40];
		snprintf(mac_key, sizeof(mac_key), "BT_MAC_%d", i);
		snprintf(name_key, sizeof(name_key), "BT_NAME_%d", i);
		size_t mac_len = 6;
		size_t name_len = BT_BOND_NAME_LEN + 1;
		uint8_t mac[6] = {0};
		char name[BT_BOND_NAME_LEN + 1] = {0};
		err = nvs_get_blob(handle, mac_key, mac, &mac_len);
		err |= nvs_get_str(handle, name_key, name, &name_len);
		if (err == ESP_OK && mac_len == 6 && mac[0] != 0)
		{
			memcpy(list->devices[list->count].mac, mac, 6);
			strncpy(list->devices[list->count].name, name, BT_BOND_NAME_LEN + 1);
			list->devices[list->count].name[BT_BOND_NAME_LEN] = 0;
			list->count++;
		}
	}
	close_partition(handle, hardware);
}

void gpio_set_bt_bonded_list(const bt_bonded_list_t *list)
{
	nvs_handle handle;
	if (list == NULL)
	{
		if (nvs_open(hardware, NVS_READWRITE, &handle) == ESP_OK)
		{
			nvs_erase_key(handle, "bt_pairing");
			nvs_commit(handle);
			nvs_close(handle);
		}
		return;
	}
	if (open_partition(hardware, BT_PAIRING_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK)
	{
		ESP_LOGE(TAG, "Failed to open NVS partition");
		return;
	}
	for (int i = 0; i < MAX_BT_BONDS; ++i)
	{
		char mac_key[40], name_key[40];
		snprintf(mac_key, sizeof(mac_key), "BT_MAC_%d", i);
		snprintf(name_key, sizeof(name_key), "BT_NAME_%d", i);
		if (i < list->count)
		{
			nvs_set_blob(handle, mac_key, list->devices[i].mac, 6);
			nvs_set_str(handle, name_key, list->devices[i].name);
			ESP_LOGI(TAG, "Store: %s, %s", mac_key, name_key);
		}
		else
		{
			uint8_t zero_mac[6] = {0};
			nvs_set_blob(handle, mac_key, zero_mac, 6);
			nvs_set_str(handle, name_key, "");
		}
	}
	close_partition(handle, hardware);
}
#endif