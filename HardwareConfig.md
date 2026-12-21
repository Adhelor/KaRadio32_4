# Hardware configuration partition

This port of KaRadio32 allows GPIO and hardware options to be configured in an NVS CSV file. IR command codes do not need to be defined in the CSV and can be assigned later with `ir.assign`.
Use one of the files in `boards/` as a template; there is no `pattern.csv` in this repository.

---------------
1/ Prerequisite
---------------
Toolchain Setup
--------------------
Use ESP-IDF 4.4.8 and its supported Python environment. ESP-IDF 5.2 may require code adjustments and is not the reference toolchain for this repository. The board CSV generator is in `boards/` and uses the NVS generator from `$IDF_PATH`.

```text
git clone https://github.com/Adhelor/KaRadio32_4.git
cd KaRadio32_4
idf.py build
```
---
  
Use the partition table matching the flash size. The included 4 MB table contains:
```text
$ idf.py partition-table
Toolchain path: /opt/xtensa-esp32-elf/bin/xtensa-esp32-elf-gcc
Toolchain version: crosstool-ng-1.22.0-80-g6c4433a5
Compiler version: 5.2.0
Python requirements from C:/msys32/home/jp/esp/esp-idf/requirements.txt are satisfied.
Partition table binary generated. Contents:
*******************************************************************************
# ESP-IDF Partition Table
# Name, Type, SubType, Offset, Size, Flags
nvs,data,nvs,0x9000,16K,
otadata,data,ota,0xd000,8K,
phy_init,data,phy,0xf000,4K,
ota_0,app,ota_0,0x10000,1964K,
ota_1,app,ota_1,0x200000,1964K,
device,64,0,0x3eb000,4K,
stations,65,0,0x3ec000,64K,
device1,66,0,0x3fc000,4K,
hardware,data,nvs,0x3fd000,12K,
*******************************************************************************
Flash the generated partition table with the normal ESP-IDF command or `idf.py flash`.
************************************************ *****************************
```
For 8 MB flash, use `partitions_8_MB.csv`. Both included tables place the `hardware` partition at `0x3fd000`.

#### WARNING:
The declaration of gpio's is a not so easy task - check carefully against straping pins and
check again if the pin should be in RTC domain (to exit deep sleep)
An error can results in an incorrect start of device (possible bootloops) or inproper sofware behaviour.  
If the software does not start properly, please check your values.
A common mistake is to declare the same number for two functions (or using pins already assigned internaly ie for PSRAM) 
See the log on the serial interface.

------------------------------------
2/ Definition of gpio's and options
------------------------------------
Edit the csv file to enter your gpio and options definitions.  
See gpio.h for the default values if missing in the csv file.  
Modify values on the `L_`, `P_` or `O_` lines as appropriate. `K_SPI` is a hardware selection key; the `K_*` IR command entries are not normally edited manually.
for example:  
P_MISO, data,u8,19  
Change 19 to the desired number.  
Do this for all P_ and O_lines.  
Never change the string "P_XXXX, data,u8,"  
A value base 10 is mandatory for each P_.  
## LABEL
- **Free strings:**  
L_LABEL		A free string for the name of the csv or other.  
L_COMMENT	A free string of your choice.  
These strings can be viewed with the command sys.conf on serial or telnet.   

## GPIO
Definition of the lines in csv  
- **SPI Bus:**  
K_SPI		Select the SPI host. On classic ESP32: 1=HSPI, 2=VSPI. Use the value shown by the target board example for ESP32-S3.
P_MISO		Master Input, Slave Output    
P_MOSI		Master Output, Slave Input   Named Data or SDA or D1 for oled  
P_CLK		Master clock  Named SCL or SCK or D0 for oled  
- **VS1053B:**  
P_XCS			XCS  
P_RST			RST  
P_XDCS			XDCS  
P_DREQ			P_DREQ  
- **ENCODERS 0 & 1:**  
P_ENC0_A			pin A clk  
P_ENC0_B			pin B Data  
P_ENC0_BTN			pin SW  
P_ENC1_A			pin A clk  
P_ENC1_B			pin B Data  
P_ENC1_BTN			pin SW  
- **BUTTONS PANEL 0 & 1** of three buttons (switch to gnd):  
P_BTN0_A		click:start/stop, double click:toggle, held: station  
P_BTN0_B		click: +  
P_BTN0_C		click: -  
P_BTN1_A		click:start/stop, double click:toggle,  held: volume  
P_BTN1_B		+  
P_BTN1_C		-  
- **JOYSTICK 0 & 1**  
P_JOY_0			Volume control  	
P_JOY_1		
- **Bus I2C (Oled & Lcd):**  
P_I2C_SCL		SCL or SCK  
P_I2C_SDA		SDA  
P_I2C_RST		RST if any  
- **LCD on SPI bus:**  
P_LCD_CS		CS  
P_LCD_A0		A0 or D/C or DC  
P_LCD_RST		RST or RES  
- **Infrared remote:**  
P_IR_SIGNAL		ir Y Signal  
- **I2S bus:**  
P_I2S_LRCK		LRCK  
P_I2S_BCLK		BCLK  
P_I2S_DATA		DATA  
- **ADC keyboard:**
P_ADC_KBD		ADC-capable GPIO, or 255 if not used.
- **ADC Battery:**
P_ADC_BAT		ADC-capable GPIO, or 255 if not used.
- **LCD Backlight:**   
P_BACKLIGHT		GPIO of the hardware device.
- **TOUCH SCREEN:**  
P_TOUCH_CS		GPIO of the t_cs pin of the touch or 255 if no screen  
  Other pins are t_clk, t_din, t_do respectively the spi clk, mosi, miso. T_irq is not used.  
- **LED GPIO**  
P_LED_GPIO		GPIO of the status led  
- **DAC power control:**
P_DAC           Optional DAC power-enable GPIO; 255 disables it.
P_LEVEL_DAC     Active GPIO level for DAC power control.
- **DEEP SLEEP**
P_SLEEP         RTC-capable pin used as an external wake source
P_LEVEL_SLEEP   Active momentary-switch level, used to wake

## OPTIONS
- **LCD CONTROL**  
O_LCD_TYPE		Display controller type; see [displays.md](displays.md).
O_LCD_ROTA		Landscape direction: for color Ucglib displays, 0 selects 90° and 1 selects 270°; mono U8g2 uses the equivalent R0/R2 direction.
O_LCD_OUT 		The tempo to light off the screen in seconds. 0 if no tempo. 
O_LCD_STOP		The tempo to light off the screen on stop mode. 0 if no tempo  
O_LCD_BLV		Backlight percent, stored as `i32`; normal runtime range is 2 to 100.
O_DDMM_FLAG		The format of the date to display 0:MMDD, 1:DDMM.  
O_ESPLAY		Enable Esplay-specific controls (0/1).
- **Buttons option**  
O_BTN0			The active level of buttons: 0=LOW, 1:HIGH  ( 0=Default)  
O_BTN1			The active level of buttons: 0=LOW, 1:HIGH  ( 0=Default)  
- **Audio output**  
O_AUDIO The initial audio mode: 0=I2S, 1=MERUS, 2=DAC, 3=PDM, 4=VS1053, 5=SPDIF, 6=I2S_32BIT.

-------------------
## Special cases:
-------------------
### GPIO

Board examples in `boards/` are complete NVS CSV templates. Keep the first
`key,type,encoding,value` header and the required namespace rows
(`label_space`, `gpio_space`, `option_space`, and `custom_ir_space`). Empty
lines are not accepted by the NVS CSV generator, and older upstream board
examples may need those structural lines restored before use.

- On classic ESP32, GPIOs 34 to 39 are input-only pins.
These pins do not have internal pull-up or pull-down resistors.
They can’t be used as outputs, so use these pins only as inputs or ADC usage.  
- PSRAM reserves some GPIOs for the chip-internal memory bus. Such pins must not be reused for peripherals, including on devices with embedded/octal PSRAM.
- This is especially important on ESP32-S3 devboards with 8 MB octal PSRAM: GPIO35, GPIO36 and GPIO37 are used by the PSRAM interface and are not available for normal wiring.
- ESP32-S3 has additional GPIO restrictions and boot/flash dependencies, so verify the exact module pinout before assigning hardware. Reference: https://github.com/atomic14/esp32-s3-pinouts
- Digital to Analog Converter (DAC) on classic ESP32
There are 2 x 8 bits DAC channels on the ESP32 to convert digital signals into analog voltage signal outputs.  
These are the DAC channels:  
-    DAC1 (GPIO25)  
-    DAC2 (GPIO26)  

### SPI bus
K_SPI,data,u8,2  
- On classic ESP32, 1 is HSPI_HOST and 2 is VSPI_HOST (default).
- On ESP32-S3, follow the target board example rather than assuming the classic host names.
The SPI bus is initialized regardless of which SPI peripherals are enabled and is shared by the VS1053, display, and touch controller when present.
   Prefered gpio for the spi bus (IOMUX):  
   HSPI: SCLK=14, MISO=12, MOSI=13  
   VSPI: SCLK=18, MISO=19, MOSI=23  
If MISO is not used , it can be ignored by a 255 value.     

### Encoders

Two encoders maximum are supported. The physical encoder connected to each `P_ENC*` group gets a fixed role:

- Encoder 0 (`VCTRL`) controls volume; held rotation activates station selection. When two encoders and a backlight GPIO are configured, this held-and-rotate function is brightness instead.
- Encoder 1 controls stations; held rotation activates its secondary function (volume).

Once a held-and-rotate secondary function is entered, it remains latched on its screen until timeout, even after the button is released.

With one encoder, normal rotation uses the role assigned by its wiring:

- wiring an encoder as Encoder 0 gives volume as the primary function and station selection on held rotation;
- wiring it as Encoder 1 gives station selection as the primary function and volume on held rotation.

A long click opens the action menu for brightness, sleep and mode toggle where available. With two encoders, the physical Encoder 0 retains deep-sleep action on long press, while Encoder 1 retains the mode-toggle/restart path where Bluetooth mode is enabled. Swapping the `P_ENC0_*` and `P_ENC1_*` wiring swaps these assignments as well.

If P_ENC0_A = 255 the encoder (P_ENC0_A, P_ENC0_B, P_ENC0_BTN) is disabled (not used, the gpio's may be reused elsewhere).    
If P_ENC1_A = 255 the encoder (P_ENC1_A, P_ENC1_B, P_ENC1_BTN) is disabled (not used, the gpio's may be reused elsewhere).  
If If P_ENC0_A is not 255 and P_ENC0_BTN = 255, the push button is disabled.  
If If P_ENC1_A is not 255 and P_ENC1_BTN = 255, the push button is disabled.  

### Buttons
Two set of three buttons can be configured in place or with encoder(s). The only limit is the available gpio's.  
Each set has functions equivalent to Encoder0 and Encoder1:  
click on button A: Start/Stop playing  
click on button B and C: volume down and up for set 0 (P_BTN0), Station down and up for set 1 (P_BTN1)  
held on button A: click on button B and C: volume down and up for set 1 (P_BTN1), Station down and up for set 0 (P_BTN0)  
A button may be active with a level of 0 volt (0) (default) or +3.3volt (1) 

If a set is not used, P_BTNx_A must be set to 255. In this case P_BTNx_B P_BTNx_C are disabled too.  

### Joystick
A joystick is a set of two buttons but both cannot be pushed at the same time.  
The GPIO must be an ADC one, i.e gpio32 to 39  or 255 if not used.   
Joystick 0  controls the volume,  
Joystick 1 controls the station choice.  
Botton 0 is 3.3 V  
Button 1 is 3.3/2 V  
An example of joystick:  
![Screenshoot of joystick](http://karadio.karawin.fr/images/joystick.jpg)

### I2C
If I2C is not used (ie no lcd or spi lcd) the gpio of the i2C can be reused elsewhere.  
To formally disable I2C : P_I2C_SCL and/or P_I2C_SDA	must be set to 255

### I2S
I tried this DAC:  
[ES9038 I2S Decoder Board DSD512](https://pl.aliexpress.com/item/1005010801236191.html)  

### VS1053b
If not used P_XCS must be set to 255. Gpio of P_RST P_XDCS P_DREQ may be reused elsewhere.
> I'm not using it in my test setup, but it should work as before

### IR
If IR remote control is not used P_IR_SIGNAL must be set to 255

### ADC keyboard
If the ADC keyboard is missing, set `P_ADC_KBD` to 255.
On classic ESP32 the supported pins are GPIO32 to 39; for ESP32-S3 verify the selected pin is ADC-capable.
Compatible with https://github.com/karawin/Ka-Radio/blob/master/Hardware/controles.pdf
The stop button is replaced with "Toggle Time/Infos" and "start replaced with "Start/Stop"  
The ESP32 ADC can be sensitive to noise leading to large discrepancies in ADC readings. To minimize noise, users may connect a 0.1uF capacitor to the ADC input pad in use

### ADC Battery
If the ADC battery hardware is missing, set `P_ADC_BAT` to 255.
The default software model is for a single-cell Li-ion battery: multiplier
2.00, empty 3050 mV and full 4200 mV. These values can be changed permanently:

```text
bat.mul("2.00")
bat.min("3050")
bat.max("4200")
```

Commands without an argument display the current value. The default circuit
uses two equal resistors, for example 100 kOhm each, in this form:

```text
GND --- R1 --- ADC input --- R2 --- VBat
R1 = R2
```

This default equal-resistor divider is for the 1S model. Do not reuse it
unchanged for a 2S/3S pack or another battery chemistry.

The battery channel uses ADC1, 12-bit resolution and 12 dB attenuation. The
nominal full input range is approximately 0-3.1/3.3 V, but the most useful,
linear region is preferably kept around 0.15-2.45 V rather than close to the
rails. A practical target is about 2.0-2.4 V at maximum pack voltage.

For a simple divider:

```text
Vadc = Vbat * R1 / (R1 + R2)
bat.mul = (R1 + R2) / R1 = Vbat / Vadc
R2 = R1 * (bat.mul - 1)
```

Use 1% resistors or better. A 100 nF capacitor from ADC input to ground helps
both noise and ADC sample settling. Avoid long unshielded wiring. Very high
divider resistance can increase leakage and settling errors, so verify the
selected values against a multimeter reading.

Typical examples:

| Pack | Expected full voltage | Divider | Approx. ADC at full | `bat.min` / `bat.max` example |
| --- | ---: | --- | ---: | --- |
| 1S Li-ion | 4.2 V | R1=100k, R2=100k, `bat.mul("2.00")` | 2.10 V | 3050 / 4200 mV |
| 2S Li-ion | 8.4 V | R1=100k, R2=250k, `bat.mul("3.50")` | 2.40 V | 6100 / 8400 mV |
| 3S Li-ion | 12.6 V | R1=47k, R2=200k, `bat.mul("5.25")` | 2.40 V | 9150 / 12600 mV |

The listed `bat.min`/`bat.max` values are examples and should be adjusted to
the chemistry, discharge cutoff and desired display behavior. `bat.min` and
`bat.max` are battery-pack voltages, not ADC-pin voltages.

### OLED
For display controller/type selection use `lcd.typ("x")` or `O_LCD_TYPE`; see [displays.md](displays.md). The numeric values 0 and 1 are different controller layouts, not a generic artefact toggle.

### Lcd backlight P_BACKLIGHT
Thanks to Vadim Polyakovsky:
> A small optional schematics update which allows to switch LCD backlight on and off in case of battery powered KaRadio. The switching off timeout in x sec can be defined with `lcd.out("x")`. The display and its' backlight will wake up automatically in case of new meta, encoder or IR event. This way the battery life on one charge will be extended. Obviously not needed for OLED displays and wall plug power socket operation. A software support is done by Jean-Pierre in the new custom.c file. A GPIO number could be chosen among not used ones and defined respectively. Enjoy!
 
Additionally, a backlight value can be chosen with `O_LCD_BLV` or `lcd.blv("x")`; the runtime command accepts 2 to 100.
This external device turns off the LCD backlight in addition to the screen clear.    
Usefull if a battery is used or you wish ESP to enter deep sleep
If the hardware device is missing, set it to 255

![Screenshoot of backlight](http://karadio.karawin.fr/images/backlight.jpg)  

### TOUCH SCREEN
P_TOUCH_CS  of the t_cs pin of the touch or 255 if no screen.  
Other pins are t_clk, t_din, t_do respectively the spi clk, mosi, miso. T_irq is not used.  
The screen must be calibrated with the command sys.cali[brate]  
The screen is divided in 9 zones:  
### 📱 Touch Zones Layout

The screen is divided into 9 interactive zones. Each zone triggers a specific action upon touch:

| ↖️ Top Left <br> **Station+** | ⬆️ Top Middle <br> **Toggle time** | ↗️ Top Right <br> **Vol+** |
| :---: | :---: | :---: |
| ⬅️ Middle Left <br> **Brightness-** | 🎯 Center <br> **Start/stop** | ➡️ Middle Right <br> **Brightness+** |
| ↙️ Bottom Left <br> **Station-** | ⬇️ Bottom Middle <br> **LCD On/Off** | ↘️ Bottom Right <br> **Vol-** |

---

### 🛠️ Action Descriptions

*   **Station+ / Station-** – Switch to the next or previous radio station.
*   **Vol+ / Vol-** – Increase or decrease the volume level.
*   **Brightness+ / Brightness-** – Adjust the display brightness.
*   **Toggle time** – Switch the screen view between the main screen and the time screen.
*   **Start/stop** – Start the selected audio stream or stop the currently playing stream.
*   **LCD On/Off** – Put the display to sleep or wake it up

### OPTIONS
If any options value is 255, the values defined by sys. command are unchanged.  
If a sys. command changes the value in csv, the internal flashed bin of the csv is updated.  
As long  the original bin is not flashed again, the internal value apply. 

### DEEP SLEEP
Deep sleep can be entered from the encoder action menu, IR, or a console command. `P_SLEEP` configures the external wake pin; it does not poll continuously to enter deep sleep. It must have RTC capability. On classic ESP32 the common RTC candidates are 0, 2, 4, 12-15, 25-27 and 32-39; verify ESP32-S3 support for the selected pin. GPIO12 is a bootstrap pin on classic ESP32 and may prevent boot if held to ground.
The external control is designed for a momentary switch, such as an encoder button. The same physical control and `P_LEVEL_SLEEP` configuration are used for the sleep interaction and later wake. For an active-low encoder button this means `P_LEVEL_SLEEP=0`: a click requests sleep and a later click wakes the ESP. Before entering deep sleep the firmware stabilizes/checks the wake line so it does not enter sleep while the wake condition is already active. Do not configure separate sleep and wake GPIOs for the same momentary control.
Wake: 
1. Ext0 from `P_SLEEP`.
2. Ext1 from an IR pin with RTC capability, followed by assigned wake-code detection.
3. Persistent timer configured by `sys.wake("x")`; it is armed for the full `x` minutes when deep sleep starts. `sys.wake("0")` disables it.
4. Legacy timer configured by `cli.wake("x")` or the WebUI starts counting immediately. If deep sleep begins before it expires, the remaining duration is transferred to the deep-sleep timer so the ESP wakes at the original deadline. If it expires while awake, the normal wake/playback action is executed.

---------------------
3/ IR key definitions
---------------------
There are no predefined keys in software, after first boot all keys will be added automaticaly,
with `ir.assign` command you can start simple wizard which will:
1. display which button should be pressed
2. read the received frame
   > Or let you skip the key or exit wizard
3. store the value (if not skipped)
   > on first run two sets are stored, second and each next run will store only secondary command
   > of course you can clear assigment from command line  
------------------------
4/ Generating the bin
------------------------
Some samples are in the boards directory.   

Build the bin file
------------------
1. Place the modified CSV file in `boards/`.
2. From an ESP-IDF terminal, enter `boards/`.
3. Run `./nvs_partition_generator.sh myboard.csv`, or use `nvs_partition.bat myboard.csv` on Windows.

Result :   
The generator is run from `boards/` and writes `build/myboard.bin` relative to that directory (that is, `boards/build/myboard.bin` from the repository root), with an NVS partition size of `0x3000`.


------------
5/ Flash the bin
------------
With ESP DOWNLOAD TOOL:
![Screenshoot of download tool](https://raw.githubusercontent.com/karawin/Ka-Radio32/master/images/downloadtool32.jpg)


or, from the repository root:

```text
esptool.py write_flash 0x3fd000 boards/build/myboard.bin
```

For current hardware configurations, prefer `esptool.py`; the flash address must match the selected partition table.

The hardware NVS binary is flashed once initially and again after changing the CSV. The firmware binary is separate and does not need to be generated by this board CSV step.
  > Some hardware changes can be handled from console commands (for example selected GPIO assignments and display type).

Firmware updates can then be installed with the normal build/OTA workflow.

Based on Karawin's KaRadio hardware configuration and adapted for KaRadio32_4 by Adhelor.
