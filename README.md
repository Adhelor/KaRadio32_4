This repository contains KaRadio32_4_1, a standalone fork based on the original [KaRadio32_4](https://github.com/karawin/KaRadio32_4).

The minimum supported ESP32 chip revision is 3.0. VS1053 support is retained but is not tested in the author's current build.

# License and Project Attribution

The original KaRadio32 code is licensed under the GNU General Public License v3.0 or later (GPL-3.0-or-later). Unless explicitly stated otherwise, the modified code and additions in this repository are distributed under the same license.

This also applies to new project files and to the PCNT encoder implementation added by this fork. The XPT2046 and MerusAudio components are original KaRadio32_4 components by karawin and retain the project license.

Original copyright notices, license texts and attribution information have been retained in the source files wherever present. Third-party libraries and components remain subject to their respective licenses.

The `components/bt` directory is based on the ESP-IDF 4.4.8 Bluetooth component. It is retained broadly intact, including subsystems not used by a given build, and remains under Apache License 2.0 and the licenses of its vendored subcomponents. Project-specific Bluetooth adaptations do not change the license of the retained ESP-IDF code.

The LDAC and aptX external components most likely originate from the `v4.4-a2dp-sink-codecs` ESP-IDF fork at `https://github.com/cfint/esp-idf/tree/v4.4-a2dp-sink-codecs/components/bt/host/bluedroid/external`, which was based on an earlier ESP-IDF 4.4 revision. The bundled `libfreeaptx` is binary-compatible with that source, and the `libldacdec` README is the same. Local decoder changes are limited mainly to logging and forwarding stream parameters. Parts of the multi-codec A2DP sink integration were also based on `https://github.com/WillyBilly06/ESP32-A2DP-SINK-WITH-CODECS-UPDATED/tree/PSRAM-only/esp-idf/components/bt/host/bluedroid/external`; the resulting code required project-specific adaptation to ESP-IDF 4.4.8. Original attribution and license notices are retained wherever available.

Notable third-party licenses include:

- ESP-IDF and ESP Bluetooth code: Apache-2.0;
- libmad and wolfSSL: GPL-2.0-or-later, with wolfSSL also available commercially;
- U8g2 and Ucglib: BSD-2-Clause for library code, with separate terms for bundled fonts and assets;
- InconsolataLGC is used by the Ucglib display and exported as Ucglib-compatible raster arrays;
- `ucg_font_stream`, used for audio codec and stream information, uses digits and `k`, `V`, `B`, and `R` from "Blogger Sans Light", copyright 2014 Sergiy S. Tkachenko / 4th february. Blogger Sans is licensed under CC BY-ND 3.0. Audio-codec identifier glyphs were drawn for this project for a consistent appearance, using a found SVG shape as visual inspiration;
- FDK AAC: Fraunhofer FDK AAC Software License, including its patent disclaimer;
- NimBLE and TinyCrypt: licenses included under `components/bt/host/nimble/`;
- bundled fonts, icons and web assets: their respective source notices and terms.

For details, refer to the applicable copyright notices and license files included in the source tree.

The repository-level GPL-3.0-or-later terms are intended to accompany the project source and generated firmware. A standalone GPL v3 text file at the repository root is still required for a complete source distribution.

# KaRadio32 S3/BT – Changelog

## 1. SSL / ESP32S3 support

The ESP32S3 port would not be practical without SSL support, as most radio streams currently use the HTTPS protocol. For this reason, the WolfSSL component was updated to version 5.6.6-stable-update2-esp32. This is one of the first versions that provides reasonably complete support for ESP32S3 while still remaining compatible with ESP-IDF 4.4.

This version of WolfSSL introduces a different memory management model, and for stable operation a SoC with PSRAM is required (I was unable to get it work without memory issues and disconnections).

For compatibility, a ZIP archive with the older WolfSSL version is provided. To use it, replace the contents of `components/wolfssl/` with the version from the archive (the correct `user_settings.h` is already included).

The project can also be built using ESP-IDF 5.2, although this will need some minor adjustments.

## 2. Partition table and Flash usage

The partition table has been reorganized to maximize the size of the OTA partitions (OTA_0 and OTA_1). 

Some time ago I tryed to port it to ESP-IDF 5.2, but this framework produces much bigger binaries, without noticable advantages, so I decided to stay with 4.4.8.

For reference, `partitions_X_MB.csv` files are provided for both 4 MB and 8 MB Flash configurations. These can be used to verify the exact layout of the hardware partitions.

## 3. Flash layout and bootloader offset

The Flash layout differs between ESP32 and ESP32S3. In particular, the bootloader offset is not the same:

>ESP32 uses a bootloader offset of 0x1000
>ESP32S3 requires the bootloader to be placed at 0x0

This value is defined by the ROM bootloader and is not configurable in ESP-IDF.

For reference: 

<img width="691" height="676" alt="image" src="https://github.com/user-attachments/assets/167a4074-d484-457d-aa86-090726b6e70f" />

With mistake in bootloader offset for ESP32S3 target...

- I use `idf.py flash -p (PORT)` directly from VSCode and this handles all differences in targets
- Flashtool is not working with my ESP32-WROOM-32UE-N8R2, so for hardware partition console `esptool.py` need to be used (flashtool detects SOC, can read but not write to flash)

 - flashing OTA_1 is not necessary (it will be flashed with first OTA update).

## 4. Audio decoding (AAC)

Testing shows that the ESP32S3 can decode AAC streams without issues. On an N16R8 module, there was consistently more than 6 MB of free heap available during operation.

This indicates that modules with 4 MB PSRAM should also handle AAC decoding reliably. However, devices with only 520 KB SRAM (without PSRAM) do not have sufficient memory to support AAC decoding.

> tested only on ESP32: In case of ADTS AAC HLS streams the usage of internal RAM memory may cause that Web server is generating Low mem warnings, but audio playback is stable.
> by the way my test SoC is an ESP32-N8R2 and 2MB of PSRAM is enough.

## 5. I2S output mode

A new output mode, `I2S_32BIT`, has been added. This was required because the ES9038Q2M DAC does not operate correctly with the standard 16-bit I2S width and instead expects a configuration similar to that used in MERUS-based designs.

The web interface has been updated to allow selecting this output mode.

## 6. Volume control

Volume control is now based on a lookup table with 24 steps (0 = mute, 23 = reference level at 0 dB). The table is extended to allow per-station volume offsets in the range of -4 to +8.

In practice:

With offset 0, step 23 corresponds to an unchanged signal level (0 dB).
Negative offsets provide attenuation.
Positive offsets allow amplification. For example, with offset +4, the original loudness is reached at step 19, and higher steps introduce gain (up to approximately +3 dB).

For VS1053-based configurations, gain is not supported. In this case, positive offsets simply reduce the usable range by reaching the maximum volume earlier.
> however due to lack of hardware I didn't test if it's working with no issues.

Additional CLI commands for mute and unmute have also been added.

## 7. Operating modes (WebRadio / Bluetooth / Sleep)

The project supports two primary operating modes: WebRadio and Bluetooth (A2DP sink), depending on the target hardware.

Bluetooth mode requires BT Classic with A2DP support, which is only available on the ESP32. It is not available on the ESP32-S3, as that chip only supports BLE and does not implement BT Classic. 
> BT supports SBC, AAC, aptX-HD, and LDAC codecs. Simple pairing is not active, so a PIN code is mandatory (you can change it from the WebUI/console).

- A long press on the main encoder switches between WebRadio and Bluetooth modes (if supported by the target hardware).  
- The second encoder is used to control sleep (long press to enter sleep, press to wake).
> Keep in mind that waking up via the encoder button and/or IR requires the pin to be within the RTC GPIO range.
- Mode switching is also available via console commands, IR, or the WebUI.  

When Bluetooth mode is active:

- The web interface is not available.  
- Telnet is not available.  

This is due to resource and bandwidth constraints when running A2DP alongside Wi-Fi.

> As a result, switching from WebRadio to Bluetooth can be triggered via a WebUI/telnet command, but switching back requires the encoder, IR, or a direct console connection (UART/USB), as network-based control is not available in Bluetooth mode.
> At boot in BT sink mode wifi is started to get time from ntp server (using time.cloudflare.com which uses anycast so responds from nearest location)

## 8. Encoder handling

Encoders are now handled using PCNT (hardware pulse counters) by default. This reduces CPU load and (in theory) improves reliability.

An alternative legacy implementation based on interrupts (ISR) is still available via menuconfig.

Thresholds for fast rotation apply a multiplier (acceleration effect), while slow rotation is filtered to allow precise single-step adjustments.

## 9. LED and display handling

The status LED brightness can be adjusted in the range of 1–100%, although the response is not linear. ESP32S3 addressable LEDs on devboard are also supported (with color change possible).

If two encoders are present and a GPIO is assigned for display backlight control, the brightness can be adjusted by holding and rotating the volume encoder.

## 10. OTA update

The OTA mechanism has been rewritten, as this fork is not compatible with the original Karawin project due to differences in the partition table (and this is one of the reasons to make it standalone project).

OTA updates are now performed through the web interface, which allows selecting and uploading a binary file.

The server requires a complete upload with `Content-Length` and verifies the image before selecting it for boot. Interrupted or invalid uploads fail without switching the boot partition.
> there is a console command sys.rev(ert) which alows to go back to previous build in case OTA update brings some issues.

For builds that include a display, a simple dynamic PIN verification mechanism has been added (can be disabled from console command) to authorize the update process.

If you use the KaRadio Remote Control app, it will detect a newer version on the server. Clicking the update button only sends the `sys.update` command, so only `#INFO:"sys.update"#` will appear on the console, without any other consequences.

## 11. Sleep mode

The sleep logic has been redesigned to match momentary switch behavior.

Sleep can be triggered by a long press on the second (Volume) encoder.
Wake-up is performed by any press on the same encoder.
The encoder button must be connected to an RTC-capable pin.

Sleep can also be triggered via an IR remote or terminal command.

The sleep timer from the WebUI/console triggers a disconnect from the webstream, which then can (in future) trigger deep sleep, based on no-activity detection. The wake timer will trigger an exit from deep sleep and/or a reconnect; however, its countdown is not delayed until either the disconnect or the deep sleep starts.

If the display does not support backlight control, it will remain powered during sleep.

Backlight control depends on the display hardware. In modules with an exposed LED pin, where the backlight ground is shared with the controller ground, brightness must be controlled on the high side. This requires a driver stage (e.g., an NPN transistor controlling a P-MOSFET). Such a simple circuit also allows the display to be fully turned off when the ESP enters sleep mode.


## 12. IR Control
NEC standard only
The IR control uses only `customKey` – no predefined commands in software. You don't need to define your keys in the hardware partition; if something is missing, will be created on the first start. To assign keys, use the `ir.assign` command from UART/telnet. There is a simple wizard in the console showing which key should be pressed; the commands are assigned directly from the remote control action (you can skip each command or quit the wizard at any time). On the first assignment, the primary and secondary lists are stored, and each subsequent run overwrites only the secondary commands (use `ir.clear("yes")` to clear all). This approach lets us add additional IR-controlled functions without re-flashing the hardware partition, so in case of future IR command extensions, you will only need to assign missing keys if you want to use them.


## 13. GUI

In the settings tab of the WebUI, there is a simple color scheme manager with a preview and a color picker, allowing you to adjust colors at runtime.

<img width="722" height="384" alt="image" src="https://github.com/user-attachments/assets/f0ce7389-6af8-4406-8902-1b097411bae3" />

## 14. DISPLAY

In case of 320x240 (ILI9341 and ST7789V) some adjustments where made to reduce the amount of SPI transactions, the scroll function for ICY strings is now smoothly shifting whole text around with single pixel offset every 30ms, on time screen there is simple level meter for both chanels, all screens have upper status bar with current samplerate and bitrate with codec information (in case of variable bitrate there is VBR tag instead of value).
 > On aptX bitrate is not provided so `--k` is displayed instead (this is also displayed on all other codecs before real bitrate is calculated).

## 15. WebRadio

This build uses the same `webstation.txt` structure as the original Karawin project, so you can easily import your favorites. However, since this version supports AAC HLS and HTTPS streams, you can also add many links that were not supported in the original build.

> A great search engine for finding radio streams is available at [fmstream.org](https://fmstream.org).

## 16. FUTURE

There is a plan for a battery-powered build featuring a simple OLED display and a single encoder, designed as a DIY Bluetooth speaker with built-in WebRadio. Further hardware testing is planned, and the encoder UI will be simplified to suit this setup.

The source is provided as is. Have fun building and using your own DIY version.

Adhelor

