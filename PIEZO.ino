#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// =====================================
// PIEZO PULSE
// Arduino UNO + LCD I2C 16x2
// =====================================

LiquidCrystal_I2C lcd(0x27, 16, 2);

// =====================================
// PIN AND SETTINGS
// =====================================

const byte PIEZO_PIN = A0;
const byte GREEN_LED_PIN = 7;  // Active LOW: READY
const byte RED_LED_PIN   = 8;  // Active LOW: CAPTURING / HOLDING

const float ADC_REFERENCE = 5.0;
const float TRIGGER_VOLTAGE = 1.00;

const unsigned long CAPTURE_TIME = 200;
const unsigned long HOLD_TIME = 10000;

const unsigned long ANIMATION_INTERVAL = 120;
const unsigned long CAPTURE_ANIM_INTERVAL = 40;

// =====================================
// SYSTEM STATE
// =====================================

enum SystemState {
  READY,
  CAPTURING,
  HOLDING
};

SystemState state = READY;

unsigned long captureStart = 0;
unsigned long holdStart = 0;
unsigned long lastAnimation = 0;

int peakADC = 0;
float peakVoltage = 0.0;
byte animationFrame = 0;

// =====================================
// LED STATUS (ACTIVE LOW)
// =====================================

void setLedStatus(bool ready) {
  digitalWrite(GREEN_LED_PIN, ready ? LOW : HIGH);
  digitalWrite(RED_LED_PIN, ready ? HIGH : LOW);
}

// =====================================
// CENTER TEXT ON LCD (16 COLUMNS)
// =====================================

void printCentered(byte row, const char *text) {
  char line[17];
  byte length = strlen(text);
  if (length > 16) length = 16;

  for (byte i = 0; i < 16; i++) {
    line[i] = ' ';
  }
  line[16] = '\0';

  byte leftPadding = (16 - length) / 2;
  for (byte i = 0; i < length; i++) {
    line[leftPadding + i] = text[i];
  }

  lcd.setCursor(0, row);
  lcd.print(line);
}

void showTitle() {
  printCentered(0, "PIEZO PULSE");
}

// =====================================
// READY ANIMATION
// =====================================

void showReadyAnimation() {
  char line[] = "SCAN [       ]";

  byte step = animationFrame % 12;
  byte pos = (step < 7) ? step : 12 - step;

  line[6 + pos] = '>';
  if (pos > 0) line[6 + pos - 1] = '=';
  if (pos > 1) line[6 + pos - 2] = '=';

  printCentered(1, line);
  animationFrame++;
}

// =====================================
// CAPTURE ANIMATION
// =====================================

void showCaptureAnimation(unsigned long now) {
  char line[] = "READ [       ]";

  unsigned long elapsed = now - captureStart;
  byte progress = (elapsed * 7UL) / CAPTURE_TIME;
  if (progress > 6) progress = 6;

  for (byte i = 0; i < progress; i++) {
    line[6 + i] = '=';
  }
  line[6 + progress] = '>';

  printCentered(1, line);
}

// =====================================
// DISPLAY VOLTAGE (NO COUNTDOWN)
// =====================================

void showVoltage() {
  char voltageText[10];
  char line[17];

  dtostrf(peakVoltage, 4, 2, voltageText);
  snprintf(line, sizeof(line), "VOLT: %sV", voltageText);
  printCentered(1, line);
}

// =====================================
// START AND FINISH CAPTURE
// =====================================

void startCapture(int adcValue, unsigned long now) {
  state = CAPTURING;
  setLedStatus(false);
  captureStart = now;
  lastAnimation = now;
  peakADC = adcValue;
  showCaptureAnimation(now);
}

void finishCapture(unsigned long now) {
  peakVoltage = peakADC * ADC_REFERENCE / 1023.0;
  state = HOLDING;
  holdStart = now;

  showVoltage();

  Serial.print("Peak ADC: ");
  Serial.print(peakADC);
  Serial.print(" | Voltage A0: ");
  Serial.print(peakVoltage, 2);
  Serial.println(" V");
}

// =====================================
// SETUP
// =====================================

void setup() {
  Serial.begin(115200);
  pinMode(PIEZO_PIN, INPUT);

  // Set both LEDs OFF before enabling output mode.
  digitalWrite(GREEN_LED_PIN, HIGH);
  digitalWrite(RED_LED_PIN, HIGH);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(RED_LED_PIN, OUTPUT);
  setLedStatus(true);

  lcd.begin();
  lcd.backlight();
  lcd.clear();

  showTitle();
  showReadyAnimation();

  Serial.println("==============================");
  Serial.println("         PIEZO PULSE");
  Serial.println("==============================");
  Serial.println("System Ready");
}

// =====================================
// MAIN LOOP
// =====================================

void loop() {
  unsigned long now = millis();
  int adcValue = analogRead(PIEZO_PIN);

  switch (state) {

    case READY: {
      float voltage = adcValue * ADC_REFERENCE / 1023.0;

      if (voltage > TRIGGER_VOLTAGE) {
        startCapture(adcValue, now);
        break;
      }

      if (now - lastAnimation >= ANIMATION_INTERVAL) {
        lastAnimation = now;
        showReadyAnimation();
      }
      break;
    }

    case CAPTURING:
      if (adcValue > peakADC) {
        peakADC = adcValue;
      }

      if (now - lastAnimation >= CAPTURE_ANIM_INTERVAL) {
        lastAnimation = now;
        showCaptureAnimation(now);
      }

      if (now - captureStart >= CAPTURE_TIME) {
        finishCapture(now);
      }
      break;

    case HOLDING:
      if (now - holdStart >= HOLD_TIME) {
        state = READY;
        setLedStatus(true);
        animationFrame = 0;
        lastAnimation = now;
        showReadyAnimation();
      }
      break;
  }
}
