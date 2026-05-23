// =====================================================================
// DropBot v3.0 — Arduino UNO R3 Firmware (Personality Edition)
// LAFVIN Super Starter Kit · Palawan State University BSCS 2026
// =====================================================================
//
// CHANGES IN v3
// -------------
//   • LCD no longer displays the countdown (the 4-digit handles that)
//   • LCD shows a personality face + status message instead
//   • Auto-detects mug already placed at power-on (auto-starts countdown)
//   • Alarm button press = snooze +1 min AND turns off the alarm
//   • Daily drink counter (resets on power-off)
//   • Goal-based celebration when target reached
//   • Pot can adjust alarm pitch during the alarm (cool extra)
//
// PIN ASSIGNMENTS — see v2 for hardware notes
// =====================================================================

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

// ── Pin definitions ──────────────────────────────────────────────────
#define PIN_LDR        A0
#define PIN_POT        A1
#define PIN_595_CLK    A2
#define PIN_595_LATCH  A3
#define PIN_DIG1       5
#define PIN_DIG2       6
#define PIN_DIG3       3
#define PIN_DIG4       4
#define PIN_BUTTON     2
#define PIN_BUZZER     8
#define PIN_RGB_R      9
#define PIN_RGB_G      10
#define PIN_RGB_B      11
#define PIN_595_DATA   13

// ── 7-segment encoding (common cathode) ──────────────────────────────
const byte SEG_DIGITS[10] = {
  0b00111111, 0b00000110, 0b01011011, 0b01001111, 0b01100110,
  0b01101101, 0b01111101, 0b00000111, 0b01111111, 0b01101111
};
const byte SEG_BLANK = 0b00000000;
const byte SEG_DASH  = 0b01000000;
const byte SEG_P     = 0b01110011;

const int DIGIT_PINS[4] = { PIN_DIG1, PIN_DIG2, PIN_DIG3, PIN_DIG4 };

// ── Thresholds & timing ───────────────────────────────────────────────
#define LDR_MUG_THRESHOLD   250
#define LDR_STABLE_MS       300
#define POT_MIN_SEC         30
#define POT_MAX_SEC         1815
#define POT_STEP_SEC        15
#define DEBOUNCE_MS         50
#define LONG_PRESS_MS       1500
#define SNOOZE_SEC          60
#define DAILY_GOAL          8       // sips per day to celebrate

// ── Musical notes ─────────────────────────────────────────────────────
#define NOTE_C4  262
#define NOTE_E4  330
#define NOTE_G4  392
#define NOTE_A4  440
#define NOTE_C5  523
#define NOTE_E5  659
#define NOTE_G5  784

// ── State machine ─────────────────────────────────────────────────────
enum State {
  IDLE,
  COUNTDOWN,
  ALARM,
  DRINKING,
  PAUSED,
  NO_MUG,
  CELEBRATING
};

State currentState     = IDLE;
State stateBeforePause = IDLE;

// ── Runtime variables ─────────────────────────────────────────────────
unsigned long secondsRemaining  = 0;
unsigned long countdownSeconds  = 30;
unsigned long lastSecondTick    = 0;
unsigned long alarmStartTime    = 0;
unsigned long lastMuxUpdate     = 0;
unsigned long ldrStableStart    = 0;
unsigned long lastPotSeconds    = 0;
bool          lastLdrMug        = false;
bool          mugPresent        = false;
bool          mugWasLifted      = false;
int           muxDigit          = 0;
int           drinkCount        = 0;   // sips counted today

// ── Button tracking ───────────────────────────────────────────────────
bool          lastRawButton     = HIGH;
bool          buttonPressed     = false;
bool          buttonLongPress   = false;
unsigned long buttonDownTime    = 0;
bool          buttonHeld        = false;

// ── Display buffer ────────────────────────────────────────────────────
byte segBuffer[4] = { SEG_BLANK, SEG_BLANK, SEG_BLANK, SEG_BLANK };

// =====================================================================
// SETUP
// =====================================================================
void setup() {
  lcd.init();
  lcd.backlight();

  pinMode(PIN_595_DATA,  OUTPUT);
  pinMode(PIN_595_CLK,   OUTPUT);
  pinMode(PIN_595_LATCH, OUTPUT);

  for (int i = 0; i < 4; i++) {
    pinMode(DIGIT_PINS[i], OUTPUT);
    digitalWrite(DIGIT_PINS[i], HIGH);
  }

  pinMode(PIN_RGB_R,  OUTPUT);
  pinMode(PIN_RGB_G,  OUTPUT);
  pinMode(PIN_RGB_B,  OUTPUT);
  setRGB(0, 0, 0);

  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  // ── Boot screen ─────────────────────────────────────────────────
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("   DropBot v3   ");
  lcd.setCursor(0, 1); lcd.print("   ( ^_^ )/     ");
  playStartupMelody();
  delay(1500);

  // ── Initial mug detection ────────────────────────────────────────
  // Take multiple readings to be sure
  int sum = 0;
  for (int i = 0; i < 8; i++) {
    sum += analogRead(PIN_LDR);
    delay(50);
  }
  bool initialMug = ((sum / 8) < LDR_MUG_THRESHOLD);
  mugPresent     = initialMug;
  lastLdrMug     = !initialMug;  // intentionally opposite so transition triggers
  lastPotSeconds = readInterval();

  // ── KEY FIX: auto-start if mug is already there ─────────────────
  if (initialMug) {
    enterCountdown(millis());
  } else {
    enterIdle();
  }
}

// =====================================================================
// MAIN LOOP
// =====================================================================
void loop() {
  unsigned long now = millis();

  countdownSeconds = readInterval();
  readButtonState(now);
  readLDRStable(now);

  // ── Long press: pause / resume ────────────────────────────────────
  if (buttonLongPress) {
    if (currentState == PAUSED) {
      resumeFromPause(now);
    } else if (currentState == COUNTDOWN || currentState == ALARM) {
      enterPause();
    }
    buttonLongPress = false;
  }

  // ── State machine ─────────────────────────────────────────────────
  switch (currentState) {

    case IDLE:
      updateIdleDisplay(now);
      if (mugPresent && !lastLdrMug) {
        enterCountdown(now);
      }
      break;

    case COUNTDOWN:
      checkPotAdjustment(now);

      if (!mugPresent && lastLdrMug) {
        mugWasLifted = true;
        enterDrinking(now);
        break;
      }

      if (buttonPressed) {
        snoozeCountdown(now);
        break;
      }

      if (now - lastSecondTick >= 1000) {
        lastSecondTick = now;
        if (secondsRemaining > 0) {
          secondsRemaining--;
          updateCountdownDisplay(now);
          updateCountdownLED();
        }
        if (secondsRemaining == 0) {
          enterAlarm(now);
        }
      }
      break;

    case DRINKING:
      updateDrinkingDisplay(now);
      if (mugPresent && !lastLdrMug) {
        drinkLogged(now);
        break;
      }
      if (buttonPressed) {
        drinkLogged(now);
        break;
      }
      break;

    case ALARM:
      updateAlarmDisplay(now);
      // Lift the mug → register drinking
      if (!mugPresent && lastLdrMug) {
        mugWasLifted = true;
        noTone(PIN_BUZZER);
        enterDrinking(now);
        break;
      }
      // BUTTON during alarm = snooze +1 min AND turn off alarm
      if (buttonPressed) {
        noTone(PIN_BUZZER);
        snoozeFromAlarm(now);
        break;
      }
      break;

    case NO_MUG:
      updateNoMugDisplay(now);
      if (mugPresent && !lastLdrMug) {
        enterCountdown(now);
        break;
      }
      break;

    case PAUSED:
      updatePausedDisplay(now);
      break;

    case CELEBRATING:
      updateCelebrationDisplay(now);
      if (now - alarmStartTime > 4000) {
        enterCountdown(now);
      }
      break;
  }

  lastLdrMug    = mugPresent;
  buttonPressed = false;

  if (now - lastMuxUpdate >= 2) {
    lastMuxUpdate = now;
    multiplexDisplay();
  }
}

// =====================================================================
// POT LIVE ADJUSTMENT DURING COUNTDOWN
// =====================================================================
void checkPotAdjustment(unsigned long now) {
  unsigned long newPotSeconds = readInterval();
  long diff = (long)newPotSeconds - (long)lastPotSeconds;
  if (abs(diff) >= 60) {
    lastPotSeconds   = newPotSeconds;
    secondsRemaining = newPotSeconds;
    lastSecondTick   = now;
    updateCountdownDisplay(now);
    updateCountdownLED();
    tone(PIN_BUZZER, NOTE_E4, 40);
  }
}

// =====================================================================
// STATE TRANSITIONS
// =====================================================================

void enterIdle() {
  currentState   = IDLE;
  mugWasLifted   = false;
  lastPotSeconds = readInterval();
  setRGB(0, 0, 70);
  showSegMinSec(readInterval());

  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("    ( o_o )     ");
  lcd.setCursor(0, 1);
  if (mugPresent) {
    lcd.print(" Mug detected!  ");
  } else {
    lcd.print(" Place your mug ");
  }
}

void enterCountdown(unsigned long now) {
  currentState     = COUNTDOWN;
  secondsRemaining = countdownSeconds;
  lastSecondTick   = now;
  lastPotSeconds   = countdownSeconds;
  mugWasLifted     = false;
  setRGB(0, 180, 0);
  updateCountdownDisplay(now);
  tone(PIN_BUZZER, NOTE_E4, 80);
}

void enterDrinking(unsigned long now) {
  currentState = DRINKING;
  setRGB(0, 220, 255);
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("   ( o3o )~ ~   ");
  lcd.setCursor(0, 1); lcd.print(" Sipping...     ");
  showSegDashes();
  tone(PIN_BUZZER, NOTE_G4, 100);
}

void drinkLogged(unsigned long now) {
  drinkCount++;

  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("   ( ^o^ )/~    ");
  lcd.setCursor(0, 1);
  // Show "+1 sip!  Drinks: N/8"
  lcd.print(" +1 sip! ");
  lcd.print(drinkCount);
  lcd.print("/");
  lcd.print(DAILY_GOAL);
  // pad to clear leftover chars
  for (int i = 0; i < 4; i++) lcd.print(" ");

  setRGB(0, 255, 80);
  playDrinkLoggedTone();
  delay(1500);

  // Did we hit the daily goal?
  if (drinkCount == DAILY_GOAL) {
    enterCelebration(now);
  } else {
    enterCountdown(now);
  }
}

void enterCelebration(unsigned long now) {
  currentState   = CELEBRATING;
  alarmStartTime = now;
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("  \\( ^o^ )/    ");
  lcd.setCursor(0, 1); lcd.print(" GOAL REACHED!  ");
  // Show "8888" on the 4-digit
  for (int i = 0; i < 4; i++) segBuffer[i] = SEG_DIGITS[8];
  playCelebrationFanfare();
}

void enterAlarm(unsigned long now) {
  currentState   = ALARM;
  alarmStartTime = now;
  setRGB(255, 120, 0);
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("   ( x_x )      ");
  lcd.setCursor(0, 1); lcd.print(" DRINK NOW!     ");
  showSegMinSec(0);
  playAlarmTone();
}

void enterNoMug() {
  currentState = NO_MUG;
  setRGB(255, 0, 0);
  tone(PIN_BUZZER, 880, 200);
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("   ( >_< )      ");
  lcd.setCursor(0, 1); lcd.print(" No mug found!  ");
  showSegDashes();
}

void enterPause() {
  stateBeforePause = currentState;
  currentState     = PAUSED;
  setRGB(80, 80, 0);
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("   ( -_- ).oO   ");
  lcd.setCursor(0, 1); lcd.print(" Paused. Hold!  ");
  showSegPause();
  tone(PIN_BUZZER, NOTE_C4, 100);
}

void resumeFromPause(unsigned long now) {
  if (stateBeforePause == COUNTDOWN) {
    enterCountdown(now);
  } else {
    enterIdle();
  }
}

void snoozeCountdown(unsigned long now) {
  secondsRemaining += SNOOZE_SEC;
  lastSecondTick    = now;
  lastPotSeconds    = secondsRemaining;
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("   ( ~_- )      ");
  lcd.setCursor(0, 1); lcd.print(" Snoozed +1 min ");
  setRGB(180, 180, 0);
  tone(PIN_BUZZER, NOTE_A4, 80);
  delay(800);
  updateCountdownDisplay(now);
  setRGB(0, 180, 0);
}

// Snooze from alarm state: turn off alarm and add 1 minute
void snoozeFromAlarm(unsigned long now) {
  secondsRemaining = SNOOZE_SEC;
  lastSecondTick   = now;
  lastPotSeconds   = SNOOZE_SEC;
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("   ( -_-; )     ");
  lcd.setCursor(0, 1); lcd.print(" Snoozed +1 min ");
  setRGB(180, 180, 0);
  tone(PIN_BUZZER, NOTE_A4, 80);
  delay(800);
  // Transition back into COUNTDOWN with the 60-second snooze time
  currentState = COUNTDOWN;
  updateCountdownDisplay(now);
  setRGB(0, 180, 0);
}

// =====================================================================
// DISPLAY UPDATERS
// =====================================================================

void updateCountdownDisplay(unsigned long now) {
  float ratio = (float)secondsRemaining / (float)countdownSeconds;

  lcd.clear();
  lcd.setCursor(0, 0);
  // Face based on remaining ratio
  if (ratio > 0.5) {
    lcd.print("   ( ^_^ )      ");
  } else if (ratio > 0.25) {
    lcd.print("   ( o_o )      ");
  } else if (secondsRemaining > 10) {
    lcd.print("   ( o.o; )     ");
  } else {
    lcd.print("   ( >_< )!     ");
  }

  // Status line: encouragement + sip count
  lcd.setCursor(0, 1);
  if (ratio > 0.5) {
    lcd.print(" Hydrating! ");
  } else if (ratio > 0.25) {
    lcd.print(" Soon...    ");
  } else if (secondsRemaining > 10) {
    lcd.print(" Almost!    ");
  } else {
    lcd.print(" Hurry!     ");
  }
  // Append sip count e.g. "3/8"
  lcd.print(drinkCount);
  lcd.print("/");
  lcd.print(DAILY_GOAL);

  showSegMinSec(secondsRemaining);
}

void updateIdleDisplay(unsigned long now) {
  static unsigned long lastRefresh = 0;
  if (now - lastRefresh > 1000) {
    lastRefresh = now;
    showSegMinSec(readInterval());
  }
}

void updateDrinkingDisplay(unsigned long now) {
  static unsigned long lastAnim = 0;
  static bool phase = false;
  if (now - lastAnim > 400) {
    lastAnim = now;
    phase = !phase;
    lcd.setCursor(0, 0);
    if (phase) lcd.print("   ( o3o )~ ~   ");
    else       lcd.print("   ( o3o )  ~   ");
  }
}

void updateAlarmDisplay(unsigned long now) {
  static unsigned long lastBlink = 0;
  static bool phase = false;
  if (now - lastBlink > 600) {
    lastBlink = now;
    phase = !phase;
    setRGB(phase ? 255 : 120, phase ? 50 : 0, 0);
    // Alternate emoticon between (x_x) and (>_<)
    lcd.setCursor(0, 0);
    if (phase) lcd.print("   ( x_x )      ");
    else       lcd.print("   ( >_<; )     ");
  }
  static unsigned long lastBeep = 0;
  if (now - lastBeep > 1500) {
    lastBeep = now;
    // Use pot to vary alarm pitch (creative use of pot during alarm)
    int pitch = map(analogRead(PIN_POT), 0, 1023, 600, 1400);
    tone(PIN_BUZZER, pitch, 250);
  }
}

void updateNoMugDisplay(unsigned long now) {
  static unsigned long lastBlink = 0;
  static bool on = false;
  if (now - lastBlink > 500) {
    lastBlink = now;
    on = !on;
    setRGB(on ? 255 : 0, 0, 0);
  }
}

void updatePausedDisplay(unsigned long now) {
  static unsigned long lastPulse = 0;
  static bool dim = false;
  if (now - lastPulse > 800) {
    lastPulse = now;
    dim = !dim;
    setRGB(dim ? 60 : 100, dim ? 60 : 100, 0);
  }
}

void updateCelebrationDisplay(unsigned long now) {
  static unsigned long lastPhase = 0;
  static int phase = 0;
  if (now - lastPhase > 300) {
    lastPhase = now;
    phase = (phase + 1) % 6;
    // Rainbow cycle
    switch (phase) {
      case 0: setRGB(255, 0, 0);     break;
      case 1: setRGB(255, 165, 0);   break;
      case 2: setRGB(255, 255, 0);   break;
      case 3: setRGB(0, 255, 0);     break;
      case 4: setRGB(0, 0, 255);     break;
      case 5: setRGB(180, 0, 180);   break;
    }
  }
}

void updateCountdownLED() {
  float ratio = (float)secondsRemaining / (float)countdownSeconds;
  if (ratio > 0.5) {
    setRGB(0, 180, 0);
  } else if (ratio > 0.25) {
    setRGB(180, 100, 0);
  } else {
    setRGB(255, 30, 0);
  }
}

// =====================================================================
// LDR STABLE DEBOUNCED READING
// =====================================================================
void readLDRStable(unsigned long now) {
  bool rawMug = (analogRead(PIN_LDR) < LDR_MUG_THRESHOLD);
  if (rawMug != mugPresent) {
    if (ldrStableStart == 0) {
      ldrStableStart = now;
    } else if (now - ldrStableStart >= LDR_STABLE_MS) {
      mugPresent     = rawMug;
      ldrStableStart = 0;
    }
  } else {
    ldrStableStart = 0;
  }
}

// =====================================================================
// BUTTON DEBOUNCED SHORT + LONG PRESS
// =====================================================================
void readButtonState(unsigned long now) {
  bool raw = digitalRead(PIN_BUTTON);

  if (raw != lastRawButton) {
    if (raw == LOW) {
      buttonDownTime = now;
      buttonHeld     = false;
    } else {
      if (!buttonHeld && (now - buttonDownTime) >= DEBOUNCE_MS) {
        buttonPressed = true;
      }
    }
    lastRawButton = raw;
  }

  if (raw == LOW && !buttonHeld && (now - buttonDownTime) >= LONG_PRESS_MS) {
    buttonLongPress = true;
    buttonHeld      = true;
  }
}

// =====================================================================
// 7-SEGMENT DISPLAY
// =====================================================================
void showSegMinSec(unsigned long totalSeconds) {
  if (totalSeconds > 5999) totalSeconds = 5999;
  int mins = totalSeconds / 60;
  int secs = totalSeconds % 60;

  segBuffer[0] = SEG_DIGITS[mins / 10];
  segBuffer[1] = SEG_DIGITS[mins % 10];
  segBuffer[2] = SEG_DIGITS[secs / 10];
  segBuffer[3] = SEG_DIGITS[secs % 10];
}

void showSegDashes() {
  for (int i = 0; i < 4; i++) segBuffer[i] = SEG_DASH;
}

void showSegPause() {
  segBuffer[0] = SEG_P;
  segBuffer[1] = SEG_DASH;
  segBuffer[2] = SEG_DASH;
  segBuffer[3] = SEG_DASH;
}

void multiplexDisplay() {
  for (int i = 0; i < 4; i++) {
    digitalWrite(DIGIT_PINS[i], HIGH);
  }
  digitalWrite(PIN_595_LATCH, LOW);
  shiftOut(PIN_595_DATA, PIN_595_CLK, MSBFIRST, segBuffer[muxDigit]);
  digitalWrite(PIN_595_LATCH, HIGH);
  digitalWrite(DIGIT_PINS[muxDigit], LOW);
  delayMicroseconds(1800);
  digitalWrite(DIGIT_PINS[muxDigit], HIGH);
  muxDigit = (muxDigit + 1) % 4;
}

// =====================================================================
// INPUT HELPERS
// =====================================================================
unsigned long readInterval() {
  unsigned long raw = map(analogRead(PIN_POT), 0, 1023,
                          POT_MIN_SEC, POT_MAX_SEC);
  return ((raw + (POT_STEP_SEC / 2)) / POT_STEP_SEC) * POT_STEP_SEC;
}

// =====================================================================
// RGB LED
// =====================================================================
void setRGB(int r, int g, int b) {
  analogWrite(PIN_RGB_R, r);
  analogWrite(PIN_RGB_G, g);
  analogWrite(PIN_RGB_B, b);
}

// =====================================================================
// BUZZER
// =====================================================================
void playStartupMelody() {
  tone(PIN_BUZZER, NOTE_C4, 120); delay(150);
  tone(PIN_BUZZER, NOTE_E4, 120); delay(150);
  tone(PIN_BUZZER, NOTE_G4, 120); delay(150);
  tone(PIN_BUZZER, NOTE_C5, 220); delay(280);
  noTone(PIN_BUZZER);
}

void playAlarmTone() {
  for (int i = 0; i < 3; i++) {
    tone(PIN_BUZZER, NOTE_A4, 150);
    delay(200);
    noTone(PIN_BUZZER);
    delay(80);
  }
}

void playDrinkLoggedTone() {
  tone(PIN_BUZZER, NOTE_E4, 100); delay(120);
  tone(PIN_BUZZER, NOTE_G4, 100); delay(120);
  tone(PIN_BUZZER, NOTE_C5, 180); delay(220);
  noTone(PIN_BUZZER);
}

void playCelebrationFanfare() {
  int melody[] = { NOTE_C5, NOTE_E5, NOTE_G5, NOTE_C5, NOTE_E5, NOTE_G5, NOTE_C5 };
  int duration[] = { 150, 150, 150, 80, 80, 80, 400 };
  for (int i = 0; i < 7; i++) {
    tone(PIN_BUZZER, melody[i], duration[i]);
    delay(duration[i] + 30);
  }
  noTone(PIN_BUZZER);
}
