#include <MCUFRIEND_kbv.h>
#include <Adafruit_GFX.h>
#include <TouchScreen.h>
#include <Preferences.h>

// =====================================================
// FLAPPY BIRD 4.1 - OPTIMIZED VERSION
// ESP32-WROOM-32
// MCUFRIEND TFT 320 x 480
// Arduino ESP32 Core 2.0.17
//
// CONTROL MODES:
// - TOUCH
// - ULTRASONIC SENSOR (HC-SR04)
// - PHYSICAL BUTTON
// - B10K POTENTIOMETER
//
// FEATURES:
// - Retro pixel-art bird
// - Optimized pipe rendering
// - Persistent high score
// - LED indicators
// - Approximately 15 FPS
// =====================================================

// =====================================================
// COLOR DEFINITIONS
// =====================================================

#define BLACK     0x0000
#define WHITE     0xFFFF
#define RED       0xF800
#define GREEN     0x07E0
#define DARKGREEN 0x03E0
#define YELLOW    0xFFE0
#define ORANGE    0xFD20
#define BLUE      0x001F
#define CYAN      0x07FF

// =====================================================
// DISPLAY CONFIGURATION
// =====================================================

const int SW = 320;
const int SH = 480;
const int HUD_H = 42;

MCUFRIEND_kbv tft;

// =====================================================
// TOUCHSCREEN CONFIGURATION
// =====================================================

const int XP = 27;
const int XM = 15;
const int YP = 4;
const int YM = 14;

TouchScreen ts(XP, YP, XM, YM, 300);

// Calibrated touchscreen coordinates
const int TS_LEFT = 848;
const int TS_RIGHT = 127;
const int TS_TOP = 916;
const int TS_BOTTOM = 42;

int lastRawX = -2000;
int lastRawY = -2000;

unsigned long lastTouchTime = 0;
unsigned long lastTouchRead = 0;

// =====================================================
// HC-SR04 ULTRASONIC SENSOR
// =====================================================

const int TRIG_PIN = 19;
const int ECHO_PIN = 18;

float filteredDistance = 20;
unsigned long lastSensorRead = 0;

// =====================================================
// POTENTIOMETER AND PUSH BUTTON
// =====================================================

const int POT_PIN = 34;
const int BUTTON_PIN = 21;

const int POT_LED_PIN = 22;
const int BUTTON_LED_PIN = 23;

const int PWM_CHANNEL = 0;

int potValue = 0;
bool buttonPressed = false;
bool lastGameButton = false;

unsigned long lastLEDUpdate = 0;

// =====================================================
// GAME MODES AND STATES
// =====================================================

enum GameMode {
  MODE_TOUCH,
  MODE_SENSOR,
  MODE_BUTTON,
  MODE_POT
};

enum GameState {
  STATE_MENU,
  STATE_PLAYING,
  STATE_GAMEOVER
};

GameMode gameMode = MODE_TOUCH;
GameState gameState = STATE_MENU;

// =====================================================
// BIRD CONFIGURATION
// =====================================================

const int BIRD_X = 72;
const int BIRD_RADIUS = 12;

float birdY = 220;
float birdVelocity = 0;

const float GRAVITY = 520.0f;
const float FLAP_POWER = -255.0f;

// =====================================================
// PIPE CONFIGURATION
// =====================================================

const int PIPE_W = 42;
const int PIPE_GAP = 135;

const float PIPE_SPEED = 145.0f;

float pipeX = 330;
int pipeGapY = 180;

bool pipeScored = false;

// =====================================================
// SCORE SYSTEM
// =====================================================

Preferences preferences;

uint32_t score = 0;
uint32_t highScore = 0;
uint32_t savedHighScore = 0;

long shownScore = -1;
long shownHighScore = -1;

// =====================================================
// FRAME TIMING
// =====================================================

const unsigned long FRAME_TIME = 67;

unsigned long lastFrame = 0;

// =====================================================
// FPS MONITORING
// =====================================================

unsigned long fpsTimer = 0;
int frameCounter = 0;

// =====================================================
// RETRO PIXEL-ART BIRD SPRITE
// =====================================================

const char* birdSprite[12] = {
  "............",
  "....YYYY....",
  "..YYYYYYYY..",
  ".YYYYYYYYYY.",
  ".YYYYYWWYYY.",
  ".YYYYYWKYYY.",
  "YYYYYYYYYYOO",
  "YYYYYYYYYOOO",
  ".YYYYOOOOOO.",
  "..YYYYYYYY..",
  "...YYYYYY...",
  "............"
};

// =====================================================
// SMALL BIRD RENDERING BUFFER
// =====================================================

const int BIRD_TILE_W = 32;
const int BIRD_TILE_H = 96;

GFXcanvas16 birdCanvas(
  BIRD_TILE_W,
  BIRD_TILE_H
);

// =====================================================
// READ TOUCHSCREEN INPUT
// =====================================================

bool readTouch(int &x, int &y) {

  unsigned long now = millis();

  if (now - lastTouchRead < 25) {
    return false;
  }

  lastTouchRead = now;

  TSPoint p = ts.getPoint();

  // Restore shared TFT pins after reading touch
  pinMode(XM, OUTPUT);
  pinMode(YP, OUTPUT);

  // Ignore invalid touchscreen coordinates
  if (p.x < 0 || p.x > 1023 ||
      p.y < 0 || p.y > 1023) {

    lastRawX = -2000;
    lastRawY = -2000;

    return false;
  }

  int dx = abs(p.x - lastRawX);
  int dy = abs(p.y - lastRawY);

  if (dx <= 50 && dy <= 50) {
    return false;
  }

  lastRawX = p.x;
  lastRawY = p.y;

  // Touch debounce
  if (now - lastTouchTime < 170) {
    return false;
  }

  // Convert raw coordinates to screen coordinates
  x = map(
    p.x, TS_LEFT, TS_RIGHT, 0, SW
  );

  y = map(
    p.y, TS_TOP, TS_BOTTOM, 0, SH
  );

  if (x < 0 || x >= SW ||
      y < 0 || y >= SH) {
    return false;
  }

  lastTouchTime = now;

  return true;
}

// =====================================================
// UPDATE BUTTON, POTENTIOMETER AND LED INDICATORS
// =====================================================

void updateControls() {

  // Read physical push button
  buttonPressed =
    digitalRead(BUTTON_PIN) == LOW;

  // Turn button LED on while button is pressed
  digitalWrite(
    BUTTON_LED_PIN,
    buttonPressed ? HIGH : LOW
  );

  // Update potentiometer and LED every 20 ms
  if (millis() - lastLEDUpdate >= 20) {

    lastLEDUpdate = millis();

    potValue = analogRead(POT_PIN);

    potValue = constrain(
      potValue, 0, 1023
    );

    // Convert potentiometer value to PWM brightness
    int brightness = map(
      potValue, 0, 1023, 0, 255
    );

    ledcWrite(
      PWM_CHANNEL, brightness
    );
  }
}

// =====================================================
// READ HC-SR04 DISTANCE
// =====================================================

float readDistance() {

  // Generate a 10-microsecond trigger pulse
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // Measure echo duration
  unsigned long duration =
    pulseIn(ECHO_PIN, HIGH, 8000);

  if (duration == 0) {
    return -1;
  }

  // Convert echo duration to centimeters
  return duration / 58.0f;
}

// =====================================================
// ULTRASONIC SENSOR CONTROL
// =====================================================

void updateSensor() {

  if (millis() - lastSensorRead < 70) {
    return;
  }

  lastSensorRead = millis();

  float distance = readDistance();

  // Accept distances between 5 and 35 cm
  if (distance < 5 || distance > 35) {
    return;
  }

  // Smooth sensor readings
  filteredDistance =
    filteredDistance * 0.65f +
    distance * 0.35f;

  float fraction =
    (filteredDistance - 5.0f) / 30.0f;

  fraction = constrain(
    fraction, 0.0f, 1.0f
  );

  // Convert distance to vertical bird position
  float target =
    HUD_H + 30 +
    fraction * (SH - HUD_H - 60);

  birdY += (target - birdY) * 0.35f;

  // Disable gravity in sensor mode
  birdVelocity = 0;
}

// =====================================================
// LOAD HIGH SCORE FROM FLASH MEMORY
// =====================================================

void loadHighScore() {

  preferences.begin("flappy", true);

  savedHighScore =
    preferences.getUInt("highscore", 0);

  preferences.end();

  highScore = savedHighScore;
}

// =====================================================
// SAVE HIGH SCORE TO FLASH MEMORY
// =====================================================

void saveHighScore() {

  if (score <= savedHighScore) {
    return;
  }

  preferences.begin("flappy", false);

  preferences.putUInt(
    "highscore", score
  );

  preferences.end();

  savedHighScore = score;
  highScore = score;
}

// =====================================================
// DRAW A MENU BUTTON
// =====================================================

void drawMenuButton(
  int y,
  uint16_t color,
  const char* name
) {

  tft.fillRoundRect(
    35, y, 250, 58, 9, color
  );

  tft.setTextColor(BLACK);
  tft.setTextSize(3);

  int textWidth = strlen(name) * 18;

  tft.setCursor(
    (SW - textWidth) / 2,
    y + 18
  );

  tft.print(name);
}

// =====================================================
// DRAW MAIN MENU
// =====================================================

void drawMenu() {

  tft.fillScreen(BLACK);

  tft.setTextColor(YELLOW);
  tft.setTextSize(3);

  tft.setCursor(43, 38);
  tft.print("FLAPPY BIRD");

  tft.setTextColor(WHITE);
  tft.setTextSize(2);

  tft.setCursor(72, 96);
  tft.print("Select control");

  // Four available control modes
  drawMenuButton(130, GREEN, "TOUCH");
  drawMenuButton(205, CYAN, "SENSOR");
  drawMenuButton(280, YELLOW, "BUTTON");
  drawMenuButton(355, ORANGE, "B10K");

  tft.setTextColor(WHITE);
  tft.setTextSize(2);

  tft.setCursor(55, 443);

  tft.print("High score: ");
  tft.print(highScore);
}

// =====================================================
// GENERATE A NEW PIPE
// =====================================================

void newPipe() {

  pipeX = SW + 10;

  pipeGapY = random(
    HUD_H + 62,
    SH - PIPE_GAP - 48
  );

  pipeScored = false;
}

// =====================================================
// GET PIPE COLOR AT A SPECIFIC SCREEN POSITION
//
// This function determines the color of a pixel
// belonging to a pipe or the background.
// It allows the renderer to compare old and new
// pipe positions and update only changed pixels.
// =====================================================

uint16_t pipeColorAt(
  int x,
  int y,
  int px,
  int gapY
) {

  if (y < HUD_H) {
    return BLUE;
  }

  int bottom = gapY + PIPE_GAP;

  bool inCap =
    x >= px - 4 &&
    x < px + PIPE_W + 4;

  bool inBody =
    x >= px &&
    x < px + PIPE_W;

  // Draw upper and lower pipe caps
  if (inCap) {

    if (
      (y >= gapY - 12 && y < gapY) ||
      (y >= bottom && y < bottom + 12)
    ) {
      return GREEN;
    }
  }

  // Draw pipe bodies
  if (inBody) {

    if (y < gapY || y >= bottom) {

      // Dark shading on the right edge
      if (x >= px + PIPE_W - 5) {
        return DARKGREEN;
      }

      return GREEN;
    }
  }

  return BLACK;
}

// =====================================================
// OPTIMIZED PIPE RENDERING
//
// Compare previous and current pipe positions.
// Consecutive horizontal pixels with the same
// new color are drawn as a single rectangle.
//
// This avoids redrawing large bitmap regions.
// =====================================================

void updatePipeGraphics(
  int oldX,
  int newX
) {

  if (oldX == newX) {
    return;
  }

  int left = max(
    0,
    min(oldX, newX) - 4
  );

  int right = min(
    SW,
    max(oldX, newX) + PIPE_W + 4
  );

  int bottom = pipeGapY + PIPE_GAP;

  int edges[6] = {
    HUD_H,
    pipeGapY - 12,
    pipeGapY,
    bottom,
    bottom + 12,
    SH
  };

  for (int section = 0; section < 5; section++) {

    int y0 = edges[section];
    int y1 = edges[section + 1];

    if (y1 <= y0) {
      continue;
    }

    int sampleY = (y0 + y1) / 2;

    int runStart = -1;
    uint16_t runColor = BLACK;

    for (int x = left; x <= right; x++) {

      bool changed = false;
      uint16_t newColor = BLACK;

      if (x < right) {

        uint16_t oldColor =
          pipeColorAt(x, sampleY, oldX, pipeGapY);

        newColor =
          pipeColorAt(x, sampleY, newX, pipeGapY);

        changed = oldColor != newColor;
      }

      // Finish the previous rectangle if needed
      if (runStart >= 0) {

        if (!changed || newColor != runColor) {

          tft.fillRect(
            runStart,
            y0,
            x - runStart,
            y1 - y0,
            runColor
          );

          runStart = -1;
        }
      }

      // Start a new changed-pixel rectangle
      if (changed && runStart < 0) {

        runStart = x;
        runColor = newColor;
      }
    }
  }
}

// =====================================================
// GET BACKGROUND COLOR UNDER THE BIRD
// =====================================================

uint16_t backgroundPixel(int x, int y) {

  return pipeColorAt(
    x,
    y,
    (int)pipeX,
    pipeGapY
  );
}

// =====================================================
// GET BIRD SPRITE PIXEL COLOR
// =====================================================

uint16_t birdPixel(int x, int y) {

  int spriteX =
    x - (BIRD_X - 12);

  int spriteY =
    y - ((int)birdY - 12);

  if (
    spriteX >= 0 &&
    spriteX < 24 &&
    spriteY >= 0 &&
    spriteY < 24
  ) {

    char c =
      birdSprite[spriteY / 2][spriteX / 2];

    if (c == 'Y') return YELLOW;
    if (c == 'O') return ORANGE;
    if (c == 'W') return WHITE;
    if (c == 'K') return BLACK;
  }

  return backgroundPixel(x, y);
}

// =====================================================
// RENDER BIRD USING A SMALL GRAPHICS BUFFER
//
// The previous and current bird positions are
// rendered together in a small memory buffer.
//
// This removes the old bird while drawing its
// new position, reducing screen flicker.
// =====================================================

void renderBird(float oldY) {

  int top = min(
    (int)oldY, (int)birdY
  ) - 16;

  int bottom = max(
    (int)oldY, (int)birdY
  ) + 16;

  top = max(top, HUD_H);
  bottom = min(bottom, SH);

  int height = bottom - top;

  if (height <= 0) {
    return;
  }

  if (height > BIRD_TILE_H) {
    height = BIRD_TILE_H;
  }

  int left = BIRD_X - 16;

  // Render bird and background into RAM
  for (int y = 0; y < height; y++) {

    for (int x = 0; x < BIRD_TILE_W; x++) {

      birdCanvas.drawPixel(
        x,
        y,
        birdPixel(left + x, top + y)
      );
    }
  }

  // Transfer the completed buffer to the TFT
  tft.drawRGBBitmap(
    left,
    top,
    birdCanvas.getBuffer(),
    BIRD_TILE_W,
    height
  );
}

// =====================================================
// DRAW SCORE HUD
// =====================================================

void drawHUD() {

  // Only redraw when the score changes
  if (
    shownScore == (long)score &&
    shownHighScore == (long)highScore
  ) {
    return;
  }

  tft.fillRect(
    0, 0, SW, HUD_H, BLUE
  );

  tft.setTextSize(2);
  tft.setTextColor(WHITE);

  tft.setCursor(5, 8);
  tft.print("Score:");
  tft.print(score);

  tft.setCursor(170, 8);
  tft.print("Best:");
  tft.print(highScore);

  shownScore = score;
  shownHighScore = highScore;
}

// =====================================================
// COLLISION DETECTION
// =====================================================

bool collision() {

  // Check top and bottom screen boundaries
  if (
    birdY - BIRD_RADIUS <= HUD_H ||
    birdY + BIRD_RADIUS >= SH
  ) {
    return true;
  }

  // Check horizontal overlap with the pipe
  bool overlap =
    BIRD_X + BIRD_RADIUS > pipeX - 4 &&
    BIRD_X - BIRD_RADIUS <
      pipeX + PIPE_W + 4;

  if (overlap) {

    // Check whether the bird is outside the gap
    if (
      birdY - BIRD_RADIUS < pipeGapY ||
      birdY + BIRD_RADIUS >
        pipeGapY + PIPE_GAP
    ) {
      return true;
    }
  }

  return false;
}

// =====================================================
// START A NEW GAME
// =====================================================

void startGame() {

  // Reset score and bird physics
  score = 0;

  birdY = 220;
  birdVelocity = 0;

  // Reset sensor filtering
  filteredDistance = 20;
  lastSensorRead = 0;

  // Generate the first pipe
  newPipe();

  shownScore = -1;
  shownHighScore = -1;

  lastGameButton = buttonPressed;

  gameState = STATE_PLAYING;

  // Clear display and initialize the HUD
  tft.fillScreen(BLACK);

  tft.fillRect(
    0, 0, SW, HUD_H, BLUE
  );

  renderBird(birdY);
  drawHUD();

  // Reset frame and input timers
  lastFrame = millis();

  lastTouchTime = millis();
  lastTouchRead = millis();

  // Reset FPS counter
  fpsTimer = millis();
  frameCounter = 0;
}

// =====================================================
// DISPLAY GAME OVER SCREEN
// =====================================================

void showGameOver() {

  // Save high score if a new record was achieved
  saveHighScore();

  gameState = STATE_GAMEOVER;

  tft.fillScreen(BLACK);

  tft.setTextColor(RED);
  tft.setTextSize(3);

  tft.setCursor(55, 75);
  tft.print("GAME OVER");

  tft.setTextSize(2);
  tft.setTextColor(WHITE);

  tft.setCursor(85, 150);
  tft.print("Score: ");
  tft.print(score);

  tft.setTextColor(YELLOW);

  tft.setCursor(55, 195);
  tft.print("High score: ");
  tft.print(highScore);

  // PLAY AGAIN button
  tft.fillRoundRect(
    35, 285, 250, 75, 12, GREEN
  );

  tft.setTextColor(BLACK);
  tft.setTextSize(3);

  tft.setCursor(62, 310);
  tft.print("PLAY AGAIN");

  // MAIN MENU button
  tft.fillRoundRect(
    35, 380, 250, 65, 12, CYAN
  );

  tft.setCursor(110, 400);
  tft.print("MENU");

  lastTouchTime = millis();
}

// =====================================================
// ARDUINO SETUP
// =====================================================

void setup() {

  Serial.begin(115200);

  // Set 10-bit ADC resolution for touchscreen
  analogReadResolution(10);

  // Configure HC-SR04 pins
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  digitalWrite(TRIG_PIN, LOW);

  // Configure physical button
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  // Configure button LED
  pinMode(BUTTON_LED_PIN, OUTPUT);
  digitalWrite(BUTTON_LED_PIN, LOW);

  // Configure potentiometer LED PWM
  // Compatible with Arduino ESP32 Core 2.x
  ledcSetup(PWM_CHANNEL, 5000, 8);
  ledcAttachPin(POT_LED_PIN, PWM_CHANNEL);
  ledcWrite(PWM_CHANNEL, 0);

  // Configure potentiometer input
  pinMode(POT_PIN, INPUT);

  // Load the saved high score
  loadHighScore();

  randomSeed(micros());

  // Initialize TFT display
  tft.begin(0x9487);
  tft.setRotation(0);

  updateControls();
  drawMenu();
}

// =====================================================
// MAIN GAME LOOP
// =====================================================

void loop() {

  // Continuously update physical controls and LEDs
  updateControls();

  int touchX = 0;
  int touchY = 0;

  // ===================================================
  // MAIN MENU INPUT
  // ===================================================

  if (gameState == STATE_MENU) {

    if (readTouch(touchX, touchY)) {

      if (touchX >= 35 && touchX <= 285) {

        // TOUCH MODE
        if (touchY >= 130 && touchY <= 188) {

          gameMode = MODE_TOUCH;
          startGame();
        }

        // ULTRASONIC SENSOR MODE
        else if (touchY >= 205 && touchY <= 263) {

          gameMode = MODE_SENSOR;
          startGame();
        }

        // PHYSICAL BUTTON MODE
        else if (touchY >= 280 && touchY <= 338) {

          gameMode = MODE_BUTTON;
          startGame();
        }

        // POTENTIOMETER MODE
        else if (touchY >= 355 && touchY <= 413) {

          gameMode = MODE_POT;
          startGame();
        }
      }
    }

    return;
  }

  // ===================================================
  // GAME OVER MENU INPUT
  // ===================================================

  if (gameState == STATE_GAMEOVER) {

    if (readTouch(touchX, touchY)) {

      if (touchX >= 35 && touchX <= 285) {

        // PLAY AGAIN
        if (touchY >= 285 && touchY <= 360) {

          startGame();
        }

        // RETURN TO MAIN MENU
        else if (touchY >= 380 && touchY <= 445) {

          gameState = STATE_MENU;

          drawMenu();
          lastTouchTime = millis();
        }
      }
    }

    return;
  }

  // ===================================================
  // TOUCHSCREEN CONTROL
  // ===================================================

  if (gameMode == MODE_TOUCH) {

    if (readTouch(touchX, touchY)) {
      birdVelocity = FLAP_POWER;
    }
  }

  // ===================================================
  // PHYSICAL BUTTON CONTROL
  // ===================================================

  if (gameMode == MODE_BUTTON) {

    if (buttonPressed && !lastGameButton) {
      birdVelocity = FLAP_POWER;
    }
  }

  lastGameButton = buttonPressed;

  // ===================================================
  // FRAME RATE LIMITING
  // ===================================================

  unsigned long now = millis();

  if (now - lastFrame < FRAME_TIME) {
    return;
  }

  // Calculate elapsed time between frames
  float dt = (now - lastFrame) / 1000.0f;

  dt = constrain(dt, 0.0f, 0.12f);

  lastFrame = now;

  // Store previous positions for rendering
  float oldBirdY = birdY;
  float oldPipeX = pipeX;

  // ===================================================
  // BIRD MOVEMENT AND PHYSICS
  // ===================================================

  if (gameMode == MODE_TOUCH ||
      gameMode == MODE_BUTTON) {

    // Apply gravity in touch and button modes
    birdVelocity += GRAVITY * dt;

    birdY += birdVelocity * dt;
  }

  else if (gameMode == MODE_SENSOR) {

    // Control bird height using ultrasonic distance
    // Gravity is disabled
    updateSensor();
  }

  else if (gameMode == MODE_POT) {

    // Map potentiometer position to bird height
    float fraction = potValue / 1023.0f;

    float target =
      HUD_H + 30 +
      fraction * (SH - HUD_H - 60);

    // Smooth the bird's vertical movement
    birdY += (target - birdY) * 0.35f;

    // Gravity is disabled
    birdVelocity = 0;
  }

  // Limit unusually large movement between frames
  // to keep the sprite buffer update manageable
  birdY = constrain(
    birdY,
    oldBirdY - 48.0f,
    oldBirdY + 48.0f
  );

  // ===================================================
  // MOVE PIPE
  // ===================================================

  pipeX -= PIPE_SPEED * dt;

  // ===================================================
  // UPDATE SCORE
  // ===================================================

  if (!pipeScored &&
      pipeX + PIPE_W < BIRD_X) {

    pipeScored = true;
    score++;

    if (score > highScore) {
      highScore = score;
    }
  }

  // ===================================================
  // GENERATE NEXT PIPE
  // ===================================================

  if (pipeX < -PIPE_W - 10) {
    newPipe();
  }

  // ===================================================
  // COLLISION CHECK
  // ===================================================

  if (collision()) {

    showGameOver();
    return;
  }

  // ===================================================
  // OPTIMIZED DISPLAY UPDATE
  //
  // Redraw only changed pipe sections,
  // followed by the small bird sprite buffer.
  // ===================================================

  // Compare positions only while the pipe is moving
  // normally. After pipe recycling, the old pipe
  // is already outside the visible screen area.

  if (oldPipeX < SW + PIPE_W &&
      pipeX <= oldPipeX) {

    updatePipeGraphics(
      (int)oldPipeX,
      (int)pipeX
    );
  }

  // Update bird position and background
  renderBird(oldBirdY);

  // Update score only when needed
  drawHUD();

  // ===================================================
  // MEASURE ACTUAL FRAME RATE
  // ===================================================

  frameCounter++;

  if (millis() - fpsTimer >= 5000) {

    float fps =
      frameCounter * 1000.0f /
      (millis() - fpsTimer);

    Serial.print("Actual FPS: ");
    Serial.println(fps, 1);

    fpsTimer = millis();
    frameCounter = 0;
  }
}