# Flappy Bird 4.1 for ESP32 🐤🎮

A DIY version of **Flappy Bird** built with an **ESP32-WROOM-32**, a **3.5-inch TFT touchscreen**, an **HC-SR04 ultrasonic sensor**, a **B10K potentiometer**, and a **physical push button**.

The project features four control modes, retro pixel-art graphics, an automatically saved high score, and two LED indicators. This README documents the wiring and configuration used in the working prototype. Other boards or displays may require changes.

## Features

- Four control modes selected from the touchscreen menu:
  - **TOUCH:** tap the display to flap. Gravity is enabled.
  - **SENSOR:** move your hand closer to or farther from the HC-SR04 to adjust the bird's height. No gravity.
  - **BUTTON:** press the physical button to flap. Gravity is enabled.
  - **B10K:** turn the potentiometer to adjust the bird's height. No gravity.
- Retro **24 × 24 pixel bird sprite** and a single pipe pair at a time.
- Optimized partial redraws to reduce flicker and improve performance.
- **15 FPS target**. Actual performance depends on the TFT driver and display hardware.
- Score tracking and persistent high score using ESP32 `Preferences`.
- **GAME OVER**, **PLAY AGAIN**, and **MENU** screens.
- Two LEDs: the button LED lights up while pressed, and the B10K LED changes brightness with the knob.

## Parts list

| Quantity | Component | Notes |
|---:|---|---|
| 1 | ESP32-WROOM-32 development board | 30-pin board |
| 1 | 3.5-inch MCUFRIEND TFT touchscreen | 8-bit parallel interface; 320 × 480 portrait layout |
| 1 | HC-SR04 ultrasonic distance sensor | Standard 5 V version |
| 1 | B10K potentiometer | 10 kΩ, 3 terminals |
| 1 | Momentary push button | Normally open |
| 2 | LEDs | Button and potentiometer indicators |
| 2 | Approximately 200–220 Ω resistors | One in series with each LED |
| 1 | 1 kΩ resistor | HC-SR04 ECHO voltage divider |
| 1 | 2 kΩ resistor | HC-SR04 ECHO voltage divider |
| 1 or more | Breadboards | For wiring and power distribution |
| Several | Jumper wires | As needed |
| 1 | USB data cable | For programming and powering the board |

## Wiring

**Disconnect USB power before changing any connections.** All modules must share a common **GND** with the ESP32. You can distribute ground using a breadboard ground rail, provided the rail is electrically connected to an ESP32 GND pin. Keep the **3.3 V** and **5 V** rails separate.

### TFT touchscreen → ESP32

| TFT pin | ESP32 pin |
|---|---|
| LCD_RST | D32 / GPIO32 |
| LCD_CS | D33 / GPIO33 |
| LCD_RS | D15 / GPIO15 |
| LCD_WR | D4 / GPIO4 |
| LCD_RD | D2 / GPIO2 |
| LCD_D0 | D12 / GPIO12 |
| LCD_D1 | D13 / GPIO13 |
| LCD_D2 | D26 / GPIO26 |
| LCD_D3 | D25 / GPIO25 |
| LCD_D4 | D17 / GPIO17 |
| LCD_D5 | D16 / GPIO16 |
| LCD_D6 | D27 / GPIO27 |
| LCD_D7 | D14 / GPIO14 |
| 3.3V | 3V3 |
| GND | GND |

**Important:** the TFT in this particular build is powered from **3.3 V**. The signal called `LCD_D5` connects to **ESP32 D16**, not to ESP32 D5.

This is the project's specific MCUFRIEND parallel wiring. Your display library configuration must support this mapping; other TFT board revisions may use different pinouts or power requirements.

### HC-SR04 → ESP32

| HC-SR04 pin | Connection |
|---|---|
| VCC | ESP32 VIN / 5V when USB-powered |
| GND | ESP32 GND |
| TRIG | D19 / GPIO19 |
| ECHO | Through a resistor voltage divider to D18 / GPIO18 |

**ECHO voltage divider:**

```text
HC-SR04 ECHO ----[ 1 kΩ ]----+---- ESP32 D18 (GPIO18)
                             |
                           [ 2 kΩ ]
                             |
                            GND
```

The standard HC-SR04 outputs a signal of approximately **5 V** on `ECHO`, while ESP32 GPIO inputs use **3.3 V logic**. The two resistors reduce the ECHO pulse to approximately 3.3 V. **Never connect standard HC-SR04 ECHO directly to D18.**

### B10K potentiometer

| Potentiometer terminal | ESP32 |
|---|---|
| First outer terminal | 3V3 |
| Center terminal (wiper) | D34 / GPIO34 |
| Other outer terminal | GND |

Swap the two outer terminals if you want to reverse the direction of control. **Power the potentiometer from 3.3 V, not 5 V.** GPIO34 is an analog input.

### Physical button

| Button connection | ESP32 |
|---|---|
| One switching contact | D21 / GPIO21 |
| Other switching contact | GND |

The sketch configures D21 as `INPUT_PULLUP`; a press is detected as `LOW`. On a four-legged tactile switch, make sure you use two contacts that are connected *when the button is pressed*.

### LED indicators

| LED | ESP32 output | Connection path |
|---|---|---|
| B10K LED | D22 / GPIO22 | D22 → 200–220 Ω resistor → LED anode (+, long leg); LED cathode (−, short leg) → GND |
| Button LED | D23 / GPIO23 | D23 → 200–220 Ω resistor → LED anode (+, long leg); LED cathode (−, short leg) → GND |

Each LED needs its own current-limiting resistor. **Do not connect either LED directly to the potentiometer wiper (D34) or button input (D21).** The LEDs are driven separately from D22 and D23. The B10K LED uses PWM for brightness control.

## Software requirements

- **Arduino IDE**
- **ESP32 Arduino board package 2.0.17** (used in this build)
- **MCUFRIEND_kbv** library
- **Adafruit GFX Library**
- **TouchScreen** library
- **Preferences**, included with the ESP32 board package

The sketch targets **Arduino-ESP32 core 2.x** and uses `ledcSetup()`, `ledcAttachPin()`, and `ledcWrite()` for the B10K LED. These PWM APIs changed in Arduino-ESP32 3.x.

### Display and touch calibration

The working prototype uses:

```cpp
tft.begin(0x9487);
tft.setRotation(0);           // Portrait
analogReadResolution(10);     // Required for this touch setup

const int XP = 27;
const int XM = 15;
const int YP = 4;
const int YM = 14;

const int TS_LEFT = 848;
const int TS_RIGHT = 127;
const int TS_TOP = 916;
const int TS_BOTTOM = 42;
```

After each `ts.getPoint()` call, shared TFT pins `XM` and `YP` are restored to `OUTPUT` mode. **The calibration values are specific to this touchscreen** and may need to be measured again on another unit.

## Installation

1. Install **Arduino IDE** and the **ESP32 board package version 2.0.17**.
2. Select the appropriate **ESP32 Dev Module** board.
3. Install the required display/touch libraries using Arduino IDE's Library Manager.
4. Check all wiring, shared grounds, LED polarities, and especially the HC-SR04 ECHO voltage divider.
5. Open the project's Flappy Bird `.ino` sketch.
6. Select the correct serial port and set **Tools → Upload Speed → 115200**.
7. Upload the sketch. Once the upload finishes, restart the ESP32 if necessary.
8. Select **TOUCH**, **SENSOR**, **BUTTON**, or **B10K** from the touchscreen menu.
9. Optionally open the **Serial Monitor at 115200 baud** to inspect diagnostic messages and FPS readings.

## How to play

1. Choose one of the four control modes.
2. Keep the bird between the top and bottom edges.
3. Fly through the gap between the green pipes.
4. Earn a point when successfully passing a pipe.
5. Avoid collisions. On **GAME OVER**, choose **PLAY AGAIN** or **MENU**.

## Troubleshooting

| Issue | What to check |
|---|---|
| Upload reports `Failed to communicate with the flash chip` | Retry at **115200** upload baud and inspect external wiring, especially GPIO12 used by TFT `LCD_D0`. |
| Upload fails with the TFT connected | Disconnect USB first; temporarily unplug interfering TFT signal wires if needed, complete the upload, then reconnect them **with power off**. |
| Touch buttons do not respond correctly | Confirm `analogReadResolution(10)`, touch calibration values, touch wiring, and restoring `XM`/`YP` to `OUTPUT`. |
| HC-SR04 does not report distances | Check its 5 V supply, shared GND, TRIG D19, ECHO D18, and the 1 kΩ / 2 kΩ divider. |
| Potentiometer control or LED brightness is wrong | Check B10K center pin → D34, outer terminals → 3V3/GND, and the separate LED on D22. |
| Physical button or LED does not respond | Check the normally open button between D21 and GND, and the separate LED on D23. |
| Low FPS or screen flicker | Use the optimized **4.1** sketch; inspect actual FPS in Serial Monitor. Display driver speed may still limit performance. |

**Note about upload problems:** GPIO12 and GPIO2 are ESP32 boot-related pins used by this TFT wiring. If programming fails, investigate the attached hardware first; do not assume the sketch is too large. Never reconnect wiring while powered.

## Possible future improvements

- Sound effects with a buzzer
- Alternate bird sprites and backgrounds
- Adjustable difficulty and pipe speed
- More animations or an on-screen FPS counter

## Disclaimer

This is a personal learning and hobby project. Wiring and touch calibration are specific to the hardware used in the prototype. Verify the pinout and voltage requirements of your own modules before connecting them.
