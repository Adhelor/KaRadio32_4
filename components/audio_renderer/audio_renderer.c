/*
 * audio_renderer.c
 *
 *  Created on: 12.03.2017
 *      Author: michaelboeckling
 *
 *  Rev. 17.4.2017/Jorgen Kragh Jakobsen
 *      Added 32 bit entry for i2s output and setup i2c call for Merus Audio power audio amp.
 */

#include <stdbool.h>
// #include <math.h>
#include "freertos/FreeRTOS.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "soc/rtc.h"
#include "esp_chip_info.h"
#include <freertos/task.h>
#include <sdkconfig.h>
#include "esp_types.h"
#include "driver/gpio.h"
#include "gpio.h"
#include "eeprom.h"
#include "app_main.h"
#include "addon.h"
#include "interface.h"
#ifndef CONFIG_NO_MERUS
#include "MerusAudio.h"
#endif
#include "audio_player.h"
#include "audio_renderer.h"
#ifndef CONFIG_IDF_TARGET_ESP32S3
#include <driver/dac.h>
#endif

#define TAG "Renderer"
// #define LOG_LOCAL_LEVEL ESP_LOG_DEBUG

#define ARRAY_LEN(x) (sizeof(x) / sizeof((x)[0]))
#define VOL_LUT_MAX (ARRAY_LEN(vol_map) - 1)

bool i2s_driver_installed = false;
static renderer_config_t *renderer_instance = NULL;
static component_status_t renderer_status = UNINITIALIZED;
static portMUX_TYPE i2s_write_time_mux = portMUX_INITIALIZER_UNLOCKED;
static uint32_t i2s_write_time_us = 0;
static portMUX_TYPE audio_level_mux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t audio_level_left;
static uint8_t audio_level_right;

static void IRAM_ATTR publish_audio_levels(uint8_t left, uint8_t right)
{
	portENTER_CRITICAL(&audio_level_mux);
	audio_level_left = left;
	audio_level_right = right;
	portEXIT_CRITICAL(&audio_level_mux);
}

static void reset_audio_levels(void)
{
	portENTER_CRITICAL(&audio_level_mux);
	audio_level_left = 0;
	audio_level_right = 0;
	portEXIT_CRITICAL(&audio_level_mux);
}

void renderer_get_audio_levels(uint8_t *left, uint8_t *right)
{
	portENTER_CRITICAL(&audio_level_mux);
	*left = audio_level_left;
	*right = audio_level_right;
	portEXIT_CRITICAL(&audio_level_mux);
}

static const uint32_t VUCP_PREAMBLE_B = 0xCCE80000; // 11001100 11101000
static const uint32_t VUCP_PREAMBLE_M = 0xCCE20000; // 11001100 11100010
static const uint32_t VUCP_PREAMBLE_W = 0xCCE40000; // 11001100 11100100
// extern int8_t clientOvol;
DRAM_ATTR static const uint32_t vol_map[] = {
	0,
	450, 493, 536, 580,			   // offset -4 to -1; suppres loud sources
	600, 742, 919, 1137, 1408,	   // base 1-5
	1743, 2158, 2671, 3306, 4092,  // base 6-10
	5065, 6270, 7761, 9607, 11892, // base 11-15
	14720, 18220, 22553, 27917,	   // base 16-19
	34556, 42773, 52945, 65536,	   // base 20-23 - step 23 0dB unchanged volume
	75530, 87049, 100325, 115625,  // boost 1-4
	133259, 153582, 177005, 204000 // boost 5-8
};
// BMC (Biphase Mark Coded) values (bit order reversed, i.e. LSB first)
DRAM_ATTR static const uint16_t SPDIF_BMCLOOKUP[256] = {
	0xcccc, 0x4ccc, 0x2ccc, 0xaccc, 0x34cc, 0xb4cc, 0xd4cc, 0x54cc,
	0x32cc, 0xb2cc, 0xd2cc, 0x52cc, 0xcacc, 0x4acc, 0x2acc, 0xaacc,
	0x334c, 0xb34c, 0xd34c, 0x534c, 0xcb4c, 0x4b4c, 0x2b4c, 0xab4c,
	0xcd4c, 0x4d4c, 0x2d4c, 0xad4c, 0x354c, 0xb54c, 0xd54c, 0x554c,
	0x332c, 0xb32c, 0xd32c, 0x532c, 0xcb2c, 0x4b2c, 0x2b2c, 0xab2c,
	0xcd2c, 0x4d2c, 0x2d2c, 0xad2c, 0x352c, 0xb52c, 0xd52c, 0x552c,
	0xccac, 0x4cac, 0x2cac, 0xacac, 0x34ac, 0xb4ac, 0xd4ac, 0x54ac,
	0x32ac, 0xb2ac, 0xd2ac, 0x52ac, 0xcaac, 0x4aac, 0x2aac, 0xaaac,
	0x3334, 0xb334, 0xd334, 0x5334, 0xcb34, 0x4b34, 0x2b34, 0xab34,
	0xcd34, 0x4d34, 0x2d34, 0xad34, 0x3534, 0xb534, 0xd534, 0x5534,
	0xccb4, 0x4cb4, 0x2cb4, 0xacb4, 0x34b4, 0xb4b4, 0xd4b4, 0x54b4,
	0x32b4, 0xb2b4, 0xd2b4, 0x52b4, 0xcab4, 0x4ab4, 0x2ab4, 0xaab4,
	0xccd4, 0x4cd4, 0x2cd4, 0xacd4, 0x34d4, 0xb4d4, 0xd4d4, 0x54d4,
	0x32d4, 0xb2d4, 0xd2d4, 0x52d4, 0xcad4, 0x4ad4, 0x2ad4, 0xaad4,
	0x3354, 0xb354, 0xd354, 0x5354, 0xcb54, 0x4b54, 0x2b54, 0xab54,
	0xcd54, 0x4d54, 0x2d54, 0xad54, 0x3554, 0xb554, 0xd554, 0x5554,
	0x3332, 0xb332, 0xd332, 0x5332, 0xcb32, 0x4b32, 0x2b32, 0xab32,
	0xcd32, 0x4d32, 0x2d32, 0xad32, 0x3532, 0xb532, 0xd532, 0x5532,
	0xccb2, 0x4cb2, 0x2cb2, 0xacb2, 0x34b2, 0xb4b2, 0xd4b2, 0x54b2,
	0x32b2, 0xb2b2, 0xd2b2, 0x52b2, 0xcab2, 0x4ab2, 0x2ab2, 0xaab2,
	0xccd2, 0x4cd2, 0x2cd2, 0xacd2, 0x34d2, 0xb4d2, 0xd4d2, 0x54d2,
	0x32d2, 0xb2d2, 0xd2d2, 0x52d2, 0xcad2, 0x4ad2, 0x2ad2, 0xaad2,
	0x3352, 0xb352, 0xd352, 0x5352, 0xcb52, 0x4b52, 0x2b52, 0xab52,
	0xcd52, 0x4d52, 0x2d52, 0xad52, 0x3552, 0xb552, 0xd552, 0x5552,
	0xccca, 0x4cca, 0x2cca, 0xacca, 0x34ca, 0xb4ca, 0xd4ca, 0x54ca,
	0x32ca, 0xb2ca, 0xd2ca, 0x52ca, 0xcaca, 0x4aca, 0x2aca, 0xaaca,
	0x334a, 0xb34a, 0xd34a, 0x534a, 0xcb4a, 0x4b4a, 0x2b4a, 0xab4a,
	0xcd4a, 0x4d4a, 0x2d4a, 0xad4a, 0x354a, 0xb54a, 0xd54a, 0x554a,
	0x332a, 0xb32a, 0xd32a, 0x532a, 0xcb2a, 0x4b2a, 0x2b2a, 0xab2a,
	0xcd2a, 0x4d2a, 0x2d2a, 0xad2a, 0x352a, 0xb52a, 0xd52a, 0x552a,
	0xccaa, 0x4caa, 0x2caa, 0xacaa, 0x34aa, 0xb4aa, 0xd4aa, 0x54aa,
	0x32aa, 0xb2aa, 0xd2aa, 0x52aa, 0xcaaa, 0x4aaa, 0x2aaa, 0xaaaa};

void IRAM_ATTR renderer_volume(uint32_t vol)
{
	if (vol == 0)
	{
		renderer_instance->volume = 0; // at 0 always mute
		return;
	}

	/*
	simple LUT instead of complex calculation with offset -4..+8 gives 36 possible steps
	with nominal range of 0 to 23 steps, bigger offsets are possible (up to +/- 8), but
	range is clipped so first/last steps will have no effect. Offset -1..-4 ads more steps
	at low volume but max volume is reduced i.e. vol=23 and offset=-4 gives real max volume \
	same as vol=19 with offset 0.
	offset +4 gives approx +3dB extra gain at max volume.
	*/
	if (vol > 23)
		vol = 23;

	int index = vol + 4 + clientOvol; // vol=1 → index 5 with offset=0

	if (index < 0)
		index = 0;
	if (index > VOL_LUT_MAX)
		index = VOL_LUT_MAX;

	renderer_instance->volume = vol_map[index];
}
//-----------
static void renderer_record_i2s_write_time(int64_t start_us)
{
	uint32_t elapsed_us = (uint32_t)(esp_timer_get_time() - start_us);
	portENTER_CRITICAL(&i2s_write_time_mux);
	i2s_write_time_us += elapsed_us;
	portEXIT_CRITICAL(&i2s_write_time_mux);
}

uint32_t renderer_take_i2s_write_time_us()
{
	portENTER_CRITICAL(&i2s_write_time_mux);
	uint32_t elapsed_us = i2s_write_time_us;
	i2s_write_time_us = 0;
	portEXIT_CRITICAL(&i2s_write_time_mux);
	return elapsed_us;
}

static void IRAM_ATTR write_i2s(const void *buffer, size_t bytes_cnt)
{
	int64_t start_us = esp_timer_get_time();
	const uint8_t *buf = (const uint8_t *)buffer;
	size_t bytes_left = bytes_cnt;
	size_t bytes_written = 0;

	while ((bytes_left > 0) && (renderer_status != STOPPED))
	{
		esp_err_t err = i2s_write(renderer_instance->i2s_num, buf, bytes_left, &bytes_written, 100 / portTICK_PERIOD_MS);
		if (err != ESP_OK)
		{
			ESP_LOGE(TAG, "i2s_write error: %d", err);
		}
		if (bytes_written != bytes_left)
		{
			ESP_LOGW(TAG, "written: %d, len: %d", bytes_written, bytes_left);
		}
		bytes_left -= bytes_written;
		buf += bytes_written;
	}
	renderer_record_i2s_write_time(start_us);
}

/**
 * I2S is MSB first (big-endian) two's complement (signed) integer format.
 * The I2S module receives and transmits left-channel data first.
 *
 * ESP32 is little-endian.
 */
static void IRAM_ATTR render_i2s_samples(char *buf, uint32_t buf_len, pcm_format_t *buf_desc)
{
	// Static 2 KB buffer in internal DRAM (512 * 4 bytes = 256 stereo 32-bit frames)
	static DRAM_ATTR uint32_t s_out_buf[512];

	// Handle changed sample rate
	if (renderer_instance->sample_rate != buf_desc->sample_rate)
	{
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
		ESP_LOGD(TAG, "changing sample rate from %d to %lu", renderer_instance->sample_rate, buf_desc->sample_rate);
		ESP_ERROR_CHECK(i2s_channel_disable(renderer_instance->i2s_tx_handle));
		uint32_t rate = ((uint64_t)buf_desc->sample_rate * renderer_instance->sample_rate_modifier) >> 16;
		i2s_std_clk_config_t clk_cfg = {
			.sample_rate_hz = rate,
			.clk_src = I2S_CLK_SRC_DEFAULT,
			.mclk_multiple = I2S_MCLK_MULTIPLE_512,
		};
		ESP_ERROR_CHECK(i2s_channel_reconfig_std_clock(renderer_instance->i2s_tx_handle, &clk_cfg));
		renderer_instance->sample_rate = buf_desc->sample_rate;
		ESP_ERROR_CHECK(i2s_channel_enable(renderer_instance->i2s_tx_handle));
#else
		ESP_LOGD(TAG, "changing sample rate from %d to %d", renderer_instance->sample_rate, buf_desc->sample_rate);
		uint32_t rate = ((uint64_t)buf_desc->sample_rate * renderer_instance->sample_rate_modifier) >> 16;
		int res = i2s_set_sample_rates(renderer_instance->i2s_num, rate);
		if (res == ESP_OK)
			renderer_instance->sample_rate = buf_desc->sample_rate;
#endif
	}

	uint8_t buf_bytes_per_sample = (buf_desc->bit_depth / 8);
	uint32_t num_samples = buf_len / buf_bytes_per_sample / buf_desc->num_channels;

	// Toggle flags for input and hardware output configuration
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
	bool is_input_32bit = (buf_desc->bit_depth == I2S_DATA_BIT_WIDTH_32BIT);
	bool is_output_32bit = (renderer_instance->bit_depth == I2S_DATA_BIT_WIDTH_32BIT);
#else
	bool is_input_32bit = (buf_desc->bit_depth == I2S_BITS_PER_SAMPLE_32BIT);
	bool is_output_32bit = (renderer_instance->bit_depth == I2S_BITS_PER_SAMPLE_32BIT);
#endif

	// Compatibility check: Reject HD input if hardware output is limited to 16-bit
	if (is_input_32bit && !is_output_32bit)
	{
		ESP_LOGE(TAG, "Hardware set to 16-bit, but decoder sent HD 32-bit stream!");
		renderer_stop();
		audio_player_stop();
		return;
	}

	uint32_t mult = renderer_instance->volume;

	// PATH A: 32-bit Bit-Perfect track with volume processing in 2 KB chunks
	if (is_input_32bit)
	{
		int32_t *ptr_32 = (int32_t *)buf;
		uint32_t total_elements = num_samples * buf_desc->num_channels;
		uint32_t left_peak = 0;
		uint32_t right_peak = 0;
		uint32_t done = 0;

		while (done < total_elements && renderer_status != STOPPED)
		{
			uint32_t n = (total_elements - done < 512) ? (total_elements - done) : 512;
			for (uint32_t i = 0; i < n; i++)
			{
				int32_t sample = ptr_32[done + i];
				if (mult != 0x10000)
				{
					sample = (int32_t)(((int64_t)sample * mult) >> 16);
				}
				uint32_t magnitude = sample < 0 ? (uint32_t)(-(int64_t)sample) : (uint32_t)sample;
				if (buf_desc->num_channels == 1 || ((done + i) % buf_desc->num_channels) == 0)
				{
					if (magnitude > left_peak)
						left_peak = magnitude;
				}
				else if (magnitude > right_peak)
					right_peak = magnitude;
				s_out_buf[i] = (uint32_t)sample;
			}
			write_i2s((uint8_t *)s_out_buf, n * sizeof(uint32_t));
			done += n;
		}
		if (buf_desc->num_channels == 1)
			right_peak = left_peak;
		publish_audio_levels((uint8_t)(((left_peak >> 23) * 100) >> 8),
							 (uint8_t)(((right_peak >> 23) * 100) >> 8));
		return;
	}

	// PATH B: 16-bit track with optional 32-bit upscaling (Padding)
	char *ptr_l = buf;
	char *ptr_r = buf + buf_bytes_per_sample;
	uint8_t stride = buf_bytes_per_sample * 2;

	if (buf_desc->buffer_format == PCM_LEFT_RIGHT)
	{
		ptr_r = buf + buf_len / 2;
		stride = buf_bytes_per_sample;
	}
	if (buf_desc->num_channels == 1)
	{
		ptr_r = ptr_l;
		stride = buf_bytes_per_sample;
	}

	const uint32_t CHUNK = 256;
	uint32_t left_peak = 0;
	uint32_t right_peak = 0;
	uint32_t done = 0;
	while (done < num_samples && renderer_status != STOPPED)
	{
		uint32_t n = num_samples - done < CHUNK ? num_samples - done : CHUNK;
		for (uint32_t i = 0; i < n; i++)
		{
			int16_t left = *(int16_t *)ptr_l;
			int16_t right = *(int16_t *)ptr_r;

			if (mult != 0x10000)
			{
				left = (int16_t)(((int32_t)left * mult) >> 16);
				right = (int16_t)(((int32_t)right * mult) >> 16);
			}
			uint32_t left_magnitude = left < 0 ? (uint32_t)(-(int32_t)left) : (uint32_t)left;
			uint32_t right_magnitude = right < 0 ? (uint32_t)(-(int32_t)right) : (uint32_t)right;
			if (left_magnitude > left_peak)
				left_peak = left_magnitude;
			if (right_magnitude > right_peak)
				right_peak = right_magnitude;

			if (renderer_instance->output_mode == DAC_BUILT_IN)
			{
				s_out_buf[i] = ((uint16_t)(left + 0x8000) << 16) | (uint16_t)(right + 0x8000);
			}
			else
			{
				if (is_output_32bit)
				{
					s_out_buf[2 * i] = ((int32_t)left) << 16;
					s_out_buf[2 * i + 1] = ((int32_t)right) << 16;
				}
				else
				{
					s_out_buf[i] = ((uint16_t)left) | (((uint16_t)right) << 16);
				}
			}
			ptr_l += stride;
			ptr_r += stride;
		}
		write_i2s((uint8_t *)s_out_buf, is_output_32bit ? (n * 2 * sizeof(uint32_t)) : (n * sizeof(uint32_t)));
		done += n;
	}
	publish_audio_levels((uint8_t)((left_peak * 100) >> 15),
						 (uint8_t)((right_peak * 100) >> 15));
}
// for s/pdif
static bool set_sample_rate(int hz)
{
	//  if (!i2sOn) return false;
	if (hz < 32000)
		return false;
	if (hz == renderer_instance->sample_rate)
		return true;
	ESP_LOGD(TAG, "Changing S/PDIF from %d to %d", renderer_instance->sample_rate, hz);

	renderer_instance->sample_rate = hz;
	if (i2s_set_sample_rates(renderer_instance->i2s_num, 2 * hz) != ESP_OK)
	{
		ESP_LOGE(TAG, "ERROR changing S/PDIF sample rate");
		return false;
	}
#ifndef CONFIG_IDF_TARGET_ESP32S3 // ESP32-S3 no APLL needed
	if ((2 * hz) == 88200)
	{
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
		rtc_clk_apll_coeff_set(0, 28, 8, 5);
		rtc_clk_apll_enable(1);
#else
		rtc_clk_apll_enable(1, 28, 8, 5, 0);
#endif
	}
#endif
	return true;
}

// S/PDIF volume
static inline void change_volume16(int16_t *buffer, size_t num_samples)
{
	volatile uint32_t mult = renderer_instance->volume;

	if (mult != 0x10000) // && (renderer_instance->output_mode != DAC_BUILT_IN) && (renderer_instance->output_mode != PDM))// need volume?
	{
		int16_t *psample = buffer;
		for (int32_t i = 0; i < num_samples; i++)
		{
			psample[i] = (((uint32_t)buffer[i] * mult) >> 16) & 0xFFFF;
		}
	}
}

static void encode_spdif(uint32_t *spdif_buffer, int16_t *buffer, size_t num_samples, pcm_format_t *buf_desc)
{
	// pointer to left / right sample positio
	int16_t *ptr_l = buffer;
	int16_t *ptr_r = buffer + 1;
	uint8_t stride = 2;

	// right half of the buffer contains all the right channel samples
	if (buf_desc->buffer_format == PCM_LEFT_RIGHT)
	{
		ptr_r = buffer + num_samples;
		stride = 1;
	}

	if (buf_desc->num_channels == 1)
	{
		ptr_r = ptr_l;
	}

	uint32_t *spdif_ptr = spdif_buffer;
	uint16_t hi, lo, aux;
	uint32_t left_peak = 0;
	uint32_t right_peak = 0;

	for (int i = 0; i < num_samples; i++)
	{
		if (renderer_status == STOPPED)
			break;

		int16_t sample_left_signed = *ptr_l;
		uint32_t left_magnitude = sample_left_signed < 0 ? (uint32_t)(-(int32_t)sample_left_signed) : (uint32_t)sample_left_signed;
		if (left_magnitude > left_peak)
			left_peak = left_magnitude;
		uint16_t sample_left = (uint16_t)sample_left_signed;

		// BMC encode and flip left channel bits
		hi = SPDIF_BMCLOOKUP[(uint8_t)(sample_left >> 8)];
		lo = SPDIF_BMCLOOKUP[(uint8_t)sample_left];
		// Low word is inverted depending on first bit of high word
		lo ^= (~((int16_t)hi) >> 16);
		spdif_ptr[0] = ((uint32_t)lo << 16) | hi;
		// Fixed 4 bits auxillary-audio-databits, the first used as parity
		// Depending on first bit of low word, invert the bits
		aux = 0xb333 ^ (((uint32_t)((int16_t)lo)) >> 17);
		// Send 'B' preamble only for the first frame of data-block
		if (renderer_instance->frame_num == 0)
		{
			spdif_ptr[1] = VUCP_PREAMBLE_B | aux;
		}
		else
		{
			spdif_ptr[1] = VUCP_PREAMBLE_M | aux;
		}

		int16_t sample_right_signed = *ptr_r;
		uint32_t right_magnitude = sample_right_signed < 0 ? (uint32_t)(-(int32_t)sample_right_signed) : (uint32_t)sample_right_signed;
		if (right_magnitude > right_peak)
			right_peak = right_magnitude;
		uint16_t sample_right = (uint16_t)sample_right_signed;
		// BMC encode right channel, similar as above
		hi = SPDIF_BMCLOOKUP[(uint8_t)(sample_right >> 8)];
		lo = SPDIF_BMCLOOKUP[(uint8_t)sample_right];
		lo ^= (~((int16_t)hi) >> 16);
		spdif_ptr[2] = ((uint32_t)lo << 16) | hi;
		aux = 0xb333 ^ (((uint32_t)((int16_t)lo)) >> 17);
		spdif_ptr[3] = VUCP_PREAMBLE_W | aux;

		spdif_ptr += 4;
		ptr_r += stride;
		ptr_l += stride;

		if (++(renderer_instance->frame_num) > 191)
			renderer_instance->frame_num = 0;
	}
	publish_audio_levels((uint8_t)((left_peak * 100) >> 15),
						 (uint8_t)((right_peak * 100) >> 15));
}

/* Ported from ESP8266Audio for Ka-Radio32
 * Original source at:
 *      https://github.com/earlephilhower/ESP8266Audio/blob/master/src/AudioOutputSPDIF.cpp
 */
static void render_spdif_samples(const void *buf, uint32_t buf_len, pcm_format_t *buf_desc)
{

	int16_t *pcm_buffer = (int16_t *)buf;

	// support only 16 bit buffers for now
	if (buf_desc->bit_depth != I2S_BITS_PER_SAMPLE_16BIT)
	{
		ESP_LOGE(TAG, "unsupported decoder bit depth: %d", buf_desc->bit_depth);
		renderer_stop();
		audio_player_stop();
		return;
	}

	uint8_t buf_bytes_per_sample = (buf_desc->bit_depth / 8);
	uint32_t num_samples = buf_len / buf_bytes_per_sample / buf_desc->num_channels;

	// aac max: #define OUTPUT_BUFFER_SIZE  (2048 * sizeof(SHORT) * 2)
	//	mp3max:  short int short_sample_buff[2][32];
	size_t bytes_cnt = num_samples * sizeof(uint32_t) * 4;

	uint32_t *spdif_buffer = heap_caps_malloc(bytes_cnt, MALLOC_CAP_DEFAULT);
	if (spdif_buffer == NULL)
	{
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
		ESP_LOGE(TAG, "spdif buf failed len: %" PRIu32, buf_len);
#else
		ESP_LOGE(TAG, "spdif buf failed len: %d", buf_len);
#endif
		renderer_stop();
		audio_player_stop();
		return;
	}

	// handle changed sample rate
	if (set_sample_rate(buf_desc->sample_rate) != true)
	{
		ESP_LOGE(TAG, "i2s_set_clk error");
	}

	// adjust digital volume
	change_volume16(pcm_buffer, num_samples * buf_desc->num_channels);

	// generate SPDIF stream
	encode_spdif(spdif_buffer, pcm_buffer, num_samples, buf_desc);
	write_i2s(spdif_buffer, bytes_cnt);
	free(spdif_buffer);
}

// Decoded frame
void IRAM_ATTR render_samples(char *buf, uint32_t buf_len, pcm_format_t *buf_desc)
{
	if (renderer_status != RUNNING)
	{
		return;
	}
	// in case of empty buffer from decoder,
	// fill it with zeroes preventing trash sent to DAC/I2S/SPDIF.
	if (buf == NULL || buf_len == 0)
	{
		static int16_t zero_buf[1024] = {0}; // 2048 baytes of silence (safe size)

		if (renderer_instance->output_mode == SPDIF)
		{
			render_spdif_samples((char *)zero_buf,
								 sizeof(zero_buf),
								 buf_desc);
		}
		else
		{
			render_i2s_samples((char *)zero_buf,
							   sizeof(zero_buf),
							   buf_desc);
		}
		return;
	}
	else if (renderer_instance->output_mode == SPDIF)
		render_spdif_samples(buf, buf_len, buf_desc);
	else
	{
		render_i2s_samples(buf, buf_len, buf_desc);
	}
}

void renderer_zero_dma_buffer()
{
	reset_audio_levels();
	if (renderer_instance != NULL && i2s_driver_installed)
	{
		i2s_zero_dma_buffer(renderer_instance->i2s_num);
	}
}

renderer_config_t *renderer_get()
{
	return renderer_instance;
}

/* init renderer sink */
void renderer_init(renderer_config_t *config)
{
	// update global
	renderer_instance = config;
	renderer_instance->frame_num = 0;
	renderer_status = INITIALIZED;
}

void renderer_start()
{
	if (renderer_status == RUNNING)
		return;
	if (renderer_instance == NULL)
	{
		ESP_LOGE(TAG, "Cannot start renderer without configuration");
		return;
	}

	renderer_instance->frame_num = 0;
	reset_audio_levels();
	ESP_LOGD(TAG, "Start");
	renderer_status = RUNNING;
}

void renderer_stop()
{
	if (renderer_status == STOPPED || renderer_instance == NULL)
		return;
	renderer_status = STOPPED;
	reset_audio_levels();
	ESP_LOGD(TAG, "Stop");

	renderer_instance->frame_num = 0;
}

void renderer_destroy()
{
	renderer_status = UNINITIALIZED;
}

bool init_i2s(/*renderer_config_t *config*/)
{
	renderer_config_t *config;
	config = renderer_get();
	config->bit_depth = I2S_BITS_PER_SAMPLE_16BIT;
	config->i2s_num = I2S_NUM_0;
	config->sample_rate = 44100;
	config->sample_rate_modifier = 65536;
	config->output_mode = get_audio_output_mode();

	i2s_mode_t mode = I2S_MODE_MASTER | I2S_MODE_TX;
	i2s_comm_format_t comm_fmt = I2S_COMM_FORMAT_STAND_I2S;
	i2s_bits_per_sample_t bit_depth = config->bit_depth;
	int sample_rate = config->sample_rate;
	int use_apll = 0;
	esp_chip_info_t out_info;
	esp_chip_info(&out_info);

	// output_mode *****************************
	if (config->output_mode == I2S_MERUS || config->output_mode == I2S_32BIT)
	{
		config->bit_depth = I2S_BITS_PER_SAMPLE_32BIT;
		bit_depth = config->bit_depth;
	}
	else if (config->output_mode == PDM)
	{
		mode = mode | I2S_MODE_PDM;
		comm_fmt = I2S_COMM_FORMAT_STAND_PCM_SHORT;
	}
	else if (config->output_mode == SPDIF)
	{
		//		comm_fmt = I2S_COMM_FORMAT_STAND_MSB;
		bit_depth = I2S_BITS_PER_SAMPLE_32BIT;
		sample_rate = config->sample_rate * 2;
	}
#ifdef CONFIG_IDF_TARGET_ESP32 // ESP32S3 does not support DAC_BUILT_IN
	else if ((config->output_mode == DAC_BUILT_IN))
	{
		config->bit_depth = I2S_BITS_PER_SAMPLE_16BIT;
		mode = mode | I2S_MODE_DAC_BUILT_IN;
		comm_fmt = I2S_COMM_FORMAT_STAND_MSB;
	}
#endif
// ******************************************

// apll if possible, not for PDM
#ifdef CONFIG_IDF_TARGET_ESP32
	if ((config->output_mode == I2S) || (config->output_mode == I2S_MERUS) || (config->output_mode == SPDIF) || (config->output_mode == I2S_32BIT))
	{
			use_apll = 1;
	}
#endif

	int bc = bigSram() ? 16 : 8;   // orginal 8 reduced #memchange; 16x128 frames = 43 ms at 48 kHz (1 KB internal RAM per buffer in 32-bit mode)
	int bl = bigSram() ? 128 : 32; // orginal 128 reduced #memchange

	if (!_isRadio) // bigger buffers for BT
	{
		bc = bigSram() ? 12 : 8;
		bl = bigSram() ? 256 : 256; // orginal 128 reduced #memchange
	}
	i2s_config_t i2s_config = {
		.mode = mode, // Only TX
		.sample_rate = sample_rate,
		.bits_per_sample = bit_depth,
		.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT, // 2-channels
		.communication_format = comm_fmt,
		.dma_buf_count = bc,   // number of buffers, 128 max.  16
		.dma_buf_len = bl,	   // size of each buffer
		.intr_alloc_flags = 0, // .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
		.tx_desc_auto_clear = true,
		.use_apll = use_apll,
		//			.fixed_mclk = mclk,	// avoiding I2S bug
	};

	gpio_num_t lrck;
	gpio_num_t bclk;
	gpio_num_t i2sdata;
	gpio_get_i2s(&lrck, &bclk, &i2sdata);

	i2s_pin_config_t pin_config =
		{
			.bck_io_num = bclk,
			.ws_io_num = lrck,
			.data_out_num = i2sdata,
			.data_in_num = I2S_PIN_NO_CHANGE};
	ESP_LOGD(TAG, "mode:%d, sample_rate:%d, bit_depth:%d, comm:%d,  data:%d", mode, sample_rate, bit_depth, comm_fmt, i2sdata);
	if (!i2s_driver_installed)
	{
		if (i2s_driver_install(config->i2s_num, &i2s_config, 0, NULL) != ESP_OK)
		{
			ESP_LOGE(TAG, "i2s driver Error");
			return false;
		}
		else
			i2s_driver_installed = true;
	}
	ESP_LOGD(TAG, "DMA Malloc info, datalen=blocksize=%d, dma_buf_count=%d", bl * sizeof(uint16_t), bc);
	if (config->output_mode == DAC_BUILT_IN)
	{
		if (i2s_set_pin(config->i2s_num, NULL) != ESP_OK)
		{
			ESP_LOGE(TAG, "i2s_set_pin failed for built-in DAC");
			return false;
		}
	}
	else
	{
		if (/*(lrck!=255) && (bclk!=255) && */ (i2sdata != 255))
		{
			if (i2s_set_pin(config->i2s_num, &pin_config) != ESP_OK)
			{
				ESP_LOGE(TAG, "i2s_set_pin failed");
				return false;
			}
			extern bool dac_level;
			extern gpio_num_t dac;
			ESP_LOGD(TAG, "DAC level: %d, DAC pin: %d", dac_level ? 1 : 0, dac);
			if (dac_level && dac != GPIO_NONE)
			{
				gpio_set_level(dac, dac_level ? 1 : 0);
			}
		}
	}

	if (config->output_mode == I2S_MERUS)
	{
#ifndef CONFIG_NO_MERUS
		if (init_ma120(0x50))		   // setup ma120x0p and initial volume
			config->output_mode = I2S; // error, back to I2S

#endif
	}
	else if (config->output_mode == SPDIF)
	{
		config->sample_rate = 0;
		set_sample_rate(44100);
	}
	ESP_LOGI(TAG, "i2s %d initialized to: %d with bit depth: %d", config->i2s_num, config->output_mode, config->bit_depth);

	return true;
}
