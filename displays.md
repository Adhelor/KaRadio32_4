# Display configuration

KaRadio32 has two levels of display configuration:

1. **Build selection in `menuconfig`** (`Component config -> KaRadio32 -> Display`):
   - `DISPLAY_TYPE_NONE`
   - `DISPLAY_TYPE_MONO` (U8g2)
   - `DISPLAY_TYPE_COLOR` (Ucglib)
   - `DISPLAY_TYPE_ALL` (default, includes both libraries)

   Select only the required library to reduce flash usage.

2. **Runtime controller selection**:

   ```text
   lcd.typ          # show the current numeric type
   lcd.typ("194")   # select ILI9341, applied after restart
   ```

   The same value can be supplied as `O_LCD_TYPE` in the hardware CSV/NVS partition. `255` disables the display.

## GPIO

### Monochrome I2C

- `P_I2C_SCL`
- `P_I2C_SDA`
- `P_I2C_RST` if required by the module

### Monochrome or color SPI

- `K_SPI`
- `P_MOSI`
- `P_CLK`
- `P_LCD_CS`
- `P_LCD_A0` (D/C)
- `P_LCD_RST`
- `P_MISO` is optional for displays which do not read data

The SPI bus is shared with other enabled SPI peripherals, so verify pin overlap carefully.

## Supported numeric types

### U8g2 monochrome I2C

| Value | Controller | Geometry |
| ---: | --- | ---: |
| 0 | SH1106 | 128x64 |
| 1 | SSD1306 vcomh0 | 128x64 |
| 2 | SSD1309 noname2 | 128x64 |
| 3 | SSD1325 NHD | 128x64 |
| 4 | SSD1306 noname | 128x64 |
| 5 | SSD1309 noname0 | 128x64 |
| 6 | SSD1306 Univision | 128x32 |
| 7 | ST7567 | 64x32 |

### U8g2 monochrome/reflective/e-paper SPI

| Value | Controller | Geometry |
| ---: | --- | ---: |
| 64 | SSD1306 Univision | 128x32 |
| 65 | SSD1309 noname2 | 128x64 |
| 66 | ST7565 Zolen | 128x64 |
| 67 | SSD1322 NHD | 256x64 |
| 68 | IL3820 v2 e-paper | 296x128 |
| 69 | SSD1607 e-paper | 200x200 |
| 70 | Sharp LS013B7DH03 | 128x128 |
| 71 | SSD1306 noname | 128x64 |
| 72 | SSD1309 noname0 | 128x64 |
| 73 | ST7920 | 128x64 |
| 74 | ST7567 Pi | 132x64 |
| 75 | ST7567 | 64x32 |
| 76 | ST7565 NHD C12864 | 128x64 |
| 77 | ST7565 64128N | 128x64 |

### Ucglib color SPI

| Value | Controller | Geometry |
| ---: | --- | ---: |
| 192 | ST7735 | 128x160 |
| 193 | SSD1351 | 128x128 |
| 194 | ILI9341 | 240x320 |
| 195 | ILI9163 | 128x128 |
| 196 | PCF8833 | 132x132 |
| 197 | SSD1331 | 96x64 |
| 198 | SEPS225 | 96x64 |
| 199 | ST7789V | 240x320 |
| 200 | ST7735S | 128x128 |
| 201 | ST7735L | 80x160 |
| 202 | ST7735W, shifted 2+1 | 128x160 |
| 203 | ST7789S | 240x240 |
| 204 | ST7789T | 135x240 |
| 205 | ST7789V3 | 170x320 |

All numeric types listed above have active initialization branches. Unknown values fall back to `LCD_NONE`.

## Runtime display commands

```text
lcd.typ("x")     select controller, restart required
lcd.rot("0|1")   select the opposite landscape orientation; Ucglib maps 0 to 90° and 1 to 270°
lcd.rst("x")     change reset GPIO, restart required
lcd.out("x")     inactivity timeout in seconds while playing; 0 disables
lcd.stp("x")     inactivity timeout in stopped mode; values 1-4 become 5
lcd.blv("x")     backlight percentage
ui.slm("0|1")    show/hide the color time-screen level meter
```

## Backlight

Set `P_BACKLIGHT` to a PWM-capable GPIO. If no controllable backlight is wired, use GPIO `255`.

`lcd.blv` accepts values from 2 to 100 percent. PWM uses a cubic response curve, which makes low settings less bright than a linear percentage. On battery hardware, the GPIO can be used to switch the display backlight off completely during sleep/timeout; if an OLED or an uncontrolled TFT backlight has no switching circuit, it may remain powered.

## Display features

- Most color modules are physically used from portrait-oriented panels, while KaRadio uses landscape. For Ucglib color displays, `lcd.rot("0")` maps to 90° and `lcd.rot("1")` maps to 270°, allowing either landscape direction. Mono U8g2 displays use their R0/R2 equivalents.
- For a square devboard panel, such as 240x240, the forced landscape rotation may be unnecessary. In `main/addonucg.c`, replace the `ucg_SetRotate90()`/`ucg_SetRotate270()` selection with `ucg_SetRotate0()` and adjust `O_LCD_ROTA` handling if needed. Keep touch coordinate mapping consistent with the resulting dimensions.
- The upper status area is present on all screens.
- Main/time screens on color displays additionally show codec, sample rate and measured bitrate.
- Ucglib smooth scrolling and the time-screen level meter are enabled for ILI9341 and ST7789V/S/T/V3.
- Touch input uses `P_TOUCH_CS` and can be calibrated with `sys.calibrate`.

See [HardwareConfig.md](HardwareConfig.md) for board CSV examples and GPIO preparation.
