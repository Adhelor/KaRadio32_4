/*
 * mp3_decoder.c
 *
 *  Created on: 13.03.2017
 *      Author: michaelboeckling
 */

#include <stdlib.h>
#include <string.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "../mad/mad.h"
#include "../mad/stream.h"
#include "../mad/frame.h"
#include "../mad/synth.h"

// #include "driver/i2s.h"
#include "audio_renderer.h"
#include "audio_player.h"
#include "spiram_fifo.h"
#include "mp3_decoder.h"
#include "common_buffer.h"
#include "interface.h"

#define TAG "Mp3_Decoder"
// #define LOG_LOCAL_LEVEL ESP_LOG_DEBUG

// The theoretical maximum frame size is 2881 bytes,
// MPEG 2.5 Layer II, 8000 Hz @ 160 kbps, with a padding slot plus 8 byte MAD_BUFFER_GUARD.
#define MAX_FRAME_SIZE (2889)

// The theoretical minimum frame size of 24 plus 8 byte MAD_BUFFER_GUARD.
#define MIN_FRAME_SIZE (32)

static long buf_underrun_cnt;
static int64_t mp3_stats_start_us;
static uint32_t mp3_fifo_read_window;
static uint32_t mp3_underrun_window;
static uint32_t mp3_input_full_window;
static uint32_t mp3_decode_error_window;
static uint32_t mp3_frame_window;
static enum mad_error mp3_last_error;
static bool mp3_stats_was_enabled;

static void reset_mp3_stats_window(int64_t start_us)
{
	mp3_stats_start_us = start_us;
	mp3_fifo_read_window = 0;
	mp3_underrun_window = 0;
	mp3_input_full_window = 0;
	mp3_decode_error_window = 0;
	mp3_frame_window = 0;
	mp3_last_error = MAD_ERROR_NONE;
}

static inline bool mp3_debug_enabled(void)
{
#if CONFIG_LOG_MAXIMUM_LEVEL >= ESP_LOG_DEBUG
	return getLogLevel() >= ESP_LOG_DEBUG;
#else
	return false;
#endif
}

static bool mp3_stats_enabled(void)
{
	bool enabled = mp3_debug_enabled();
	if (enabled && !mp3_stats_was_enabled)
		reset_mp3_stats_window(esp_timer_get_time());
	mp3_stats_was_enabled = enabled;
	return enabled;
}

static void log_mp3_stats(buffer_t *buf)
{
	int64_t now_us = esp_timer_get_time();
	int64_t elapsed_us = now_us - mp3_stats_start_us;
	if (elapsed_us < 5000000)
		return;

	uint32_t fifo_read_rate = (uint32_t)(((uint64_t)mp3_fifo_read_window * 1000000ULL) / elapsed_us);
	ESP_LOGD(TAG, "MP3 stats: window=%u ms fifo_read=%u B/s (%u bytes), fifo=%u, input=%u/%u, fifo_empty=%u input_full=%u total_underruns=%ld, decode_errors=%u last=0x%04x frames=%u",
			 (uint32_t)(elapsed_us / 1000), fifo_read_rate, mp3_fifo_read_window, spiRamFifoFill(),
			 (unsigned)buf_data_unread(buf), (unsigned)buf->len,
			 mp3_underrun_window, mp3_input_full_window, buf_underrun_cnt,
			 mp3_decode_error_window, (unsigned)mp3_last_error, mp3_frame_window);

	reset_mp3_stats_window(now_us);
}

/* default MAD buffer format */
pcm_format_t mad_buffer_fmt = {
    .sample_rate = 44100,
    .bit_depth = I2S_BITS_PER_SAMPLE_16BIT,
    .num_channels = 2,
    .buffer_format = PCM_LEFT_RIGHT};

static enum mad_flow input(struct mad_stream *stream, buffer_t *buf, player_t *player)
{
    int bytes_to_read;

    // next_frame is the position MAD is interested in resuming from
    uint32_t bytes_consumed = stream->next_frame - stream->buffer;
    buf_seek_rel(buf, bytes_consumed);

    while (1)
    {

        // stop requested, terminate immediately
        if (player->decoder_command == CMD_STOP)
        {
            return MAD_FLOW_STOP;
        }

        // Calculate amount of bytes we need to fill buffer.
		size_t input_capacity = buf_free_capacity(buf);
		unsigned fifo_available = spiRamFifoFill();
        bytes_to_read = min(input_capacity, fifo_available);
        //		bytes_to_read = min(buf_free_capacity_after_purge(buf), spiRamFifoFill());

        // Can't take anything?
        if (bytes_to_read == 0)
        {

            // EOF reached, stop decoder when all frames have been consumed
            if (player->media_stream->eof)
            {
                return MAD_FLOW_STOP;
            }

            // Wait until there is enough data in the buffer. This only happens when the data feed
            // rate is too low, and shouldn't normally be needed!
            ESP_LOGV(TAG, "Buffer underflow, need %d bytes.", buf_free_capacity(buf));
            //           ESP_LOGD(TAG, "Buffer underflow, need %d bytes.", buf_free_capacity_after_purge(buf));

			if (input_capacity != 0)
				buf_underrun_cnt++;
			if (mp3_stats_enabled())
			{
				if (input_capacity == 0)
					mp3_input_full_window++;
				else
					mp3_underrun_window++;
			}

            // We both silence the output as well as wait a while by pushing silent samples into the i2s system.
            // This waits for about 200mS
            renderer_zero_dma_buffer();
            vTaskDelay(pdMS_TO_TICKS(20));
			if (mp3_stats_enabled())
				log_mp3_stats(buf);
        }
        else
        {
            // Read some bytes from the FIFO to re-fill the buffer.
			size_t bytes_read = fill_read_buffer(buf);
			if (mp3_stats_enabled())
			{
				mp3_fifo_read_window += (uint32_t)bytes_read;
				log_mp3_stats(buf);
			}

            // break the loop if we have at least enough to decode a few of the smallest possible frame
            if (buf_data_unread(buf) >= (MIN_FRAME_SIZE * 4))
                break;
        }
    }

    // Okay, let MAD decode the buffer.
    mad_stream_buffer(stream, (unsigned char *)buf->read_pos, buf_data_unread(buf));
    return MAD_FLOW_CONTINUE;
}

// Routine to print out an error
static enum mad_flow error(void *data, struct mad_stream *stream, struct mad_frame *frame)
{
	if (mp3_stats_enabled())
	{
		mp3_decode_error_window++;
		mp3_last_error = stream->error;
	}
    ESP_LOGD(TAG, "dec err 0x%04x (%s)", stream->error, mad_stream_errorstr(stream));
    return MAD_FLOW_CONTINUE;
}

// This is the main mp3 decoding task. It will grab data from the input buffer FIFO in the SPI ram and
// output it to the I2S port.
void mp3_decoder_task(void *pvParameters)
{
    player_t *player = pvParameters;

    int ret;
    struct mad_stream *stream;
    struct mad_frame *frame;
    struct mad_synth *synth;
    renderer_config_t *renderer_instance;
    renderer_instance = renderer_get();

    // Allocate structs needed for mp3 decoding
    stream = malloc(sizeof(struct mad_stream));
    frame = malloc(sizeof(struct mad_frame));
    synth = malloc(sizeof(struct mad_synth));
    buffer_t *buf = buf_create(MAX_FRAME_SIZE);
    if (stream == NULL || frame == NULL || synth == NULL || buf == NULL)
    {
        ESP_LOGE(TAG, "alloc failed: stream=%p frame=%p synth=%p buf=%p", stream, frame, synth, buf);
        ESP_LOGW(TAG, "Free heap: %d", esp_get_free_heap_size());
        ESP_LOGW(TAG, "Largest free block: %d", heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT));
        vTaskDelay(pdMS_TO_TICKS(1000)); // wait for logi to print
        esp_restart();
    }

    buf_underrun_cnt = 0;
	mp3_stats_was_enabled = false;
	reset_mp3_stats_window(esp_timer_get_time());

    ESP_LOGD(TAG, "Decoder start.");

    if (!init_i2s())
    {
        esp_restart();
    }
    //  buffer might contain noise
    i2s_zero_dma_buffer(renderer_instance->i2s_num);
    //    i2s_start(renderer_instance->i2s_num);

    // Initialize mp3 parts
    mad_stream_init(stream);
    mad_frame_init(frame);
    mad_synth_init(synth);

    bool aborted = false;
    // input() calls mad_stream_buffer internally
    while (!aborted && input(stream, buf, player) != MAD_FLOW_STOP)
    {
        // decode frames until MAD complains
        while (player->decoder_command != CMD_STOP)
        {
            // returns 0 or -1
            ret = mad_frame_decode(frame, stream);
            if (ret == -1)
            {
                if (!MAD_RECOVERABLE(stream->error))
                {
                    // We're most likely out of buffer and need to call input() again
                    break;
                }
                error(NULL, stream, frame);
				log_mp3_stats(buf);
                continue;
            }
            audio_player_set_stream_info(AUDIO_STREAM_CODEC_MP3,
                                         frame->header.samplerate,
                                         frame->header.bitrate);
            mad_synth_frame(synth, frame);
			if (mp3_stats_enabled())
			{
				mp3_frame_window++;
				log_mp3_stats(buf);
			}
        }
        aborted = (player->decoder_command == CMD_STOP);
    }
    if (aborted)
    {
        player->command = CMD_STOP;
    }

    // avoid noise
    i2s_stop(renderer_instance->i2s_num);
    i2s_zero_dma_buffer(renderer_instance->i2s_num);
    renderer_zero_dma_buffer();

    free(synth);
    free(frame);
    free(stream);
    ESP_LOGD(TAG, "total underrun count: %ld", buf_underrun_cnt);
    buf_destroy(buf);

    // clear semaphore for reader task
    spiRamFifoReset();
    renderer_zero_dma_buffer();
    i2s_stop(renderer_instance->i2s_num);
    i2s_driver_uninstall(renderer_instance->i2s_num);
    extern bool i2s_driver_installed;
    i2s_driver_installed = false;
    player->decoder_status = STOPPED;
    player->decoder_command = CMD_NONE;
    ESP_LOGD(TAG, "Decoder stopped.\n");
    vTaskDelete(NULL);
}

/* Called by the NXP modifications of libmad. Sets the needed output sample rate. */
static int prevRate;
void set_dac_sample_rate(int rate)
{
    if (rate == prevRate)
        return;
    prevRate = rate;

    mad_buffer_fmt.sample_rate = rate;
}

/* render callback for the libmad synth */
void render_sample_block(short *sample_buff_ch0, short *sample_buff_ch1, int num_samples, unsigned int num_channels)
{
    mad_buffer_fmt.num_channels = num_channels;
    uint32_t len = num_samples * sizeof(short) * num_channels;
    render_samples((char *)sample_buff_ch0, len, &mad_buffer_fmt);
    return;
}
