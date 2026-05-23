// =====================================================================
// DropBot v3.6 — Arduino UNO R3 Firmware (Greeting Edition)
// PROGMEM optimized for UNO's 2KB SRAM
// LAFVIN Super Starter Kit · Palawan State University BSCS 2026
// =====================================================================

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <avr/pgmspace.h>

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
const byte SEG_DIGITS[10] PROGMEM = {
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
#define POT_LOCK_MS         5000
#define CELEBRATE_EVERY     10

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
unsigned long secondsRemaining     = 0;
unsigned long countdownSeconds     = 30;
unsigned long lastSecondTick       = 0;
unsigned long alarmStartTime       = 0;
unsigned long lastMuxUpdate        = 0;
unsigned long ldrStableStart       = 0;
unsigned long lastPotSeconds       = 0;
unsigned long potLockUntil         = 0;
unsigned long pausedSecondsRemaining = 0;
bool          lastLdrMug           = false;
bool          mugPresent           = false;
bool          mugWasLifted         = false;
int           muxDigit             = 0;
int           drinkCount           = 0;
byte          personalityIdx       = 0;
bool          secretActive         = false;
bool          isFirstCountdown     = true;   // ← used for greeting

// ── Button tracking ───────────────────────────────────────────────────
bool          lastRawButton        = HIGH;
bool          buttonPressed        = false;
bool          buttonLongPress      = false;
unsigned long buttonDownTime       = 0;
bool          buttonHeld           = false;

// ── Display buffer ────────────────────────────────────────────────────
byte segBuffer[4] = { SEG_BLANK, SEG_BLANK, SEG_BLANK, SEG_BLANK };

// LCD print buffer
char lcdBuf[17];

// =====================================================================
// PERSONALITY POOLS — stored in flash (PROGMEM)
// =====================================================================

// GREETING (first countdown's >75% remaining only — power-up welcome)
const char FG0[] PROGMEM = "     ^_^        ";
const char FG1[] PROGMEM = "     :)         ";
const char FG2[] PROGMEM = "     UwU        ";
const char FG3[] PROGMEM = "     B)         ";
const char FG4[] PROGMEM = "     ^-^        ";
const char FG5[] PROGMEM = "     :D         ";
const char FG6[] PROGMEM = "     <3         ";
const char FG7[] PROGMEM = "     ^o^        ";
const char* const FACES_GREETING[] PROGMEM = { FG0, FG1, FG2, FG3, FG4, FG5, FG6, FG7 };

const char MG0[] PROGMEM = " Good day human!";
const char MG1[] PROGMEM = " Wassip, human!  ";
const char MG2[] PROGMEM = " Greetings sipper";
const char MG3[] PROGMEM = " Hello sipper !  ";
const char* const MSG_GREETING[] PROGMEM = { MG0, MG1, MG2, MG3 };
const byte N_GREETING = 4;

// HEALTHY (countdown > 50%)
const char FH0[] PROGMEM = "     ^_^        ";
const char FH1[] PROGMEM = "     :)         ";
const char FH2[] PROGMEM = "     UwU        ";
const char FH3[] PROGMEM = "     B)         ";
const char FH4[] PROGMEM = "     ^-^        ";
const char FH5[] PROGMEM = "     :D         ";
const char FH6[] PROGMEM = "     <3         ";
const char FH7[] PROGMEM = "     ^o^        ";
const char* const FACES_HEALTHY[] PROGMEM = { FH0, FH1, FH2, FH3, FH4, FH5, FH6, FH7 };

const char MH0[] PROGMEM = " Hydrated king  ";
const char MH1[] PROGMEM = " Water = power  ";
const char MH2[] PROGMEM = " refreshing !   ";
const char MH3[] PROGMEM = " stay hydrated  ";
const char MH4[] PROGMEM = " Proud of u     ";
const char MH5[] PROGMEM = " Moisturized!!  ";
const char MH6[] PROGMEM = " hydrate bestie ";
const char MH7[] PROGMEM = " healthy human  ";
const char* const MSG_HEALTHY[] PROGMEM = { MH0, MH1, MH2, MH3, MH4, MH5, MH6, MH7 };
const byte N_HEALTHY = 8;

// REMINDER (countdown 25-50%)
const char FR0[] PROGMEM = "     ._.        ";
const char FR1[] PROGMEM = "     -_-        ";
const char FR2[] PROGMEM = "     ._.;       ";
const char FR3[] PROGMEM = "     o_o        ";
const char FR4[] PROGMEM = "     ^_^;       ";
const char FR5[] PROGMEM = "     :)         ";
const char FR6[] PROGMEM = "     B)         ";
const char FR7[] PROGMEM = "     ;)         ";
const char* const FACES_REMINDER[] PROGMEM = { FR0, FR1, FR2, FR3, FR4, FR5, FR6, FR7 };

const char MR0[] PROGMEM = " Need tiny sip  ";
const char MR1[] PROGMEM = " water check    ";
const char MR2[] PROGMEM = " u forgot H2O   ";
const char MR3[] PROGMEM = " mouth dry      ";
const char MR4[] PROGMEM = " almost sip time";
const char MR5[] PROGMEM = " sip incoming   ";
const char MR6[] PROGMEM = " stay moist     ";
const char MR7[] PROGMEM = " sip prep mode  ";
const char* const MSG_REMINDER[] PROGMEM = { MR0, MR1, MR2, MR3, MR4, MR5, MR6, MR7 };
const byte N_REMINDER = 8;

// URGENT (countdown 10-25%)
const char FU0[] PROGMEM = "     x_x        ";
const char FU1[] PROGMEM = "     D:         ";
const char FU2[] PROGMEM = "     T_T        ";
const char FU3[] PROGMEM = "     ;_;        ";
const char FU4[] PROGMEM = "     -_-        ";
const char FU5[] PROGMEM = "     o_o        ";
const char FU6[] PROGMEM = "     ._.;       ";
const char FU7[] PROGMEM = "     >:)        ";
const char* const FACES_URGENT[] PROGMEM = { FU0, FU1, FU2, FU3, FU4, FU5, FU6, FU7 };

const char MU0[] PROGMEM = " lips chapping  ";
const char MU1[] PROGMEM = " desert mode    ";
const char MU2[] PROGMEM = " need WATER     ";
const char MU3[] PROGMEM = " prep for water ";
const char MU4[] PROGMEM = " still no water ";
const char MU5[] PROGMEM = " water soon?    ";
const char MU6[] PROGMEM = " throat check   ";
const char MU7[] PROGMEM = " Drink battle   ";
const char* const MSG_URGENT[] PROGMEM = { MU0, MU1, MU2, MU3, MU4, MU5, MU6, MU7 };
const byte N_URGENT = 8;

// CRITICAL (<10s)
const char FC0[] PROGMEM = "     O_O        ";
const char FC1[] PROGMEM = "     ^O^        ";
const char FC2[] PROGMEM = "     o_o        ";
const char FC3[] PROGMEM = "     >:[        ";
const char* const FACES_CRITICAL[] PROGMEM = { FC0, FC1, FC2, FC3 };

const char MC0[] PROGMEM = " WATAAAAA       ";
const char MC1[] PROGMEM = " thirst scare   ";
const char MC2[] PROGMEM = " mug rdy to lift       ";
const char MC3[] PROGMEM = " sip issue      ";
const char* const MSG_CRITICAL[] PROGMEM = { MC0, MC1, MC2, MC3 };
const byte N_CRITICAL = 4;

// ALARM
const char FA0[] PROGMEM = "     ;_;        ";
const char FA1[] PROGMEM = "     X_X        ";
const char FA2[] PROGMEM = "     T_T        ";
const char FA3[] PROGMEM = "     O_O        ";
const char FA4[] PROGMEM = "     D:         ";
const char* const FACES_ALARM_A[] PROGMEM = { FA0, FA1, FA2, FA3, FA4 };

const char FB0[] PROGMEM = "     >_<        ";
const char FB1[] PROGMEM = "     T_T;       ";
const char FB2[] PROGMEM = "     ;n;        ";
const char FB3[] PROGMEM = "     o_o!       ";
const char FB4[] PROGMEM = "     >:[        ";
const char* const FACES_ALARM_B[] PROGMEM = { FB0, FB1, FB2, FB3, FB4 };

const char MA0[] PROGMEM = " long time no sip!   ";
const char MA1[] PROGMEM = " pls love urself";
const char MA2[] PROGMEM = " drink now pls  ";
const char MA3[] PROGMEM = " WATER. NOW.    ";
const char MA4[] PROGMEM = " WATER U DOIN?! ";
const char MA5[] PROGMEM = " i miss water   ";
const char MA6[] PROGMEM = " water misses u ";
const char MA7[] PROGMEM = " ur lips r dry  ";
const char* const MSG_ALARM[] PROGMEM = { MA0, MA1, MA2, MA3, MA4, MA5, MA6, MA7 };
const byte N_ALARM = 5;
const byte N_ALARM_MSG = 8;

// DRINKING
const char MD0[] PROGMEM = " Sipping...     ";
const char MD1[] PROGMEM = " Drinking...    ";
const char MD2[] PROGMEM = " drinkie time   ";
const char MD3[] PROGMEM = " sip sip time!  ";
const char MD4[] PROGMEM = " refreshing...  ";
const char* const MSG_DRINKING[] PROGMEM = { MD0, MD1, MD2, MD3, MD4 };
const byte N_DRINKING = 5;

// LOGGED
const char FL0[] PROGMEM = "     ^o^/       ";
const char FL1[] PROGMEM = "     B)         ";
const char FL2[] PROGMEM = "     ^-^        ";
const char FL3[] PROGMEM = "     :D         ";
const char FL4[] PROGMEM = "     ^_^        ";
const char FL5[] PROGMEM = "     UwU        ";
const char* const FACES_LOGGED[] PROGMEM = { FL0, FL1, FL2, FL3, FL4, FL5 };

const char ML0[] PROGMEM = " wet human      ";
const char ML1[] PROGMEM = " Proud of u     ";
const char ML2[] PROGMEM = " good sip !    ";
const char ML3[] PROGMEM = " peak moisture  ";
const char ML4[] PROGMEM = " 70% cooler     ";
const char* const MSG_LOGGED[] PROGMEM = { ML0, ML1, ML2, ML3, ML4 };
const byte N_LOGGED = 6;
const byte N_LOGGED_MSG = 5;

// CELEBRATE
const char FCE0[] PROGMEM = "    \\(^o^)/     ";
const char FCE1[] PROGMEM = "     B)         ";
const char FCE2[] PROGMEM = "     :D         ";
const char FCE3[] PROGMEM = "     ^O^        ";
const char* const FACES_CELEBRATE[] PROGMEM = { FCE0, FCE1, FCE2, FCE3 };

const char MCE0[] PROGMEM = " great sips! ";
const char MCE1[] PROGMEM = " WATERED!!!     ";
const char MCE2[] PROGMEM = " sip achieved   ";
const char MCE3[] PROGMEM = " sip sip hooray!";
const char* const MSG_CELEBRATE[] PROGMEM = { MCE0, MCE1, MCE2, MCE3 };
const byte N_CELEBRATE = 4;

// PAUSED
const char FP0[] PROGMEM = "     -_- zz     ";
const char FP1[] PROGMEM = "     u_u        ";
const char FP2[] PROGMEM = "     -_-        ";
const char FP3[] PROGMEM = "     :(         ";
const char* const FACES_PAUSED[] PROGMEM = { FP0, FP1, FP2, FP3 };

const char MP0[] PROGMEM = " S.I.P paused    ";
const char MP1[] PROGMEM = " rest mode      ";
const char MP2[] PROGMEM = " paused      ";
const char MP3[] PROGMEM = " unpause me?    ";
const char* const MSG_PAUSED[] PROGMEM = { MP0, MP1, MP2, MP3 };
const byte N_PAUSED = 4;

// IDLE / NO_MUG
const char FI0[] PROGMEM = "     -_-        ";
const char FI1[] PROGMEM = "     o_o        ";
const char FI2[] PROGMEM = "     >_>        ";
const char FI3[] PROGMEM = "     -_-        ";
const char* const FACES_IDLE_NOMUG[] PROGMEM = { FI0, FI1, FI2, FI3 };

const char MI0[] PROGMEM = " No mug here... ";
const char MI1[] PROGMEM = " No mug no sip  ";
const char MI2[] PROGMEM = " Mug missing :c ";
const char MI3[] PROGMEM = " Where's ur mug?";
const char* const MSG_IDLE_NOMUG[] PROGMEM = { MI0, MI1, MI2, MI3 };
const byte N_IDLE_NOMUG = 4;

// SECRET
const char SF0[] PROGMEM = "  ACHIEVEMENT!  ";
const char SF1[] PROGMEM = "  legend says:  ";
const char SF2[] PROGMEM = "  DropBot says: ";
const char SF3[] PROGMEM = "    UNLOCKED    ";
const char* const SECRET_FACES[] PROGMEM = { SF0, SF1, SF2, SF3 };

const char SCM0[] PROGMEM = " wet human      ";
const char SCM1[] PROGMEM = " drink water    ";
const char SCM2[] PROGMEM = " sip NOW        ";
const char SCM3[] PROGMEM = " Hydration DLC  ";
const char* const SECRET_MSGS[] PROGMEM = { SCM0, SCM1, SCM2, SCM3 };
const byte N_SECRET = 4;
const byte SECRET_CHANCE = 8;

// =====================================================================
// PROGMEM string helper
// =====================================================================
void loadStr(const char* const table[], byte idx) {
  char* ptr = (char*)pgm_read_word(&(table[idx]));
  strcpy_P(lcdBuf, ptr);
}

byte readSegDigit(byte n) {
  return pgm_read_byte(&(SEG_DIGITS[n]));
}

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

  randomSeed(analogRead(A6) ^ analogRead(A7));

  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(F("  DropBot v3.6  "));
  lcd.setCursor(0, 1); lcd.print(F("   ( ^_^ )/     "));
  playStartupMelody();
  delay(1500);

  int sum = 0;
  for (int i = 0; i < 8; i++) {
    sum += analogRead(PIN_LDR);
    delay(50);
  }
  bool initialMug = ((sum / 8) < LDR_MUG_THRESHOLD);
  mugPresent     = initialMug;
  lastLdrMug     = !initialMug;
  lastPotSeconds = readInterval();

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

  if (buttonLongPress) {
    if (currentState == PAUSED) {
      resumeFromPause(now);
    } else if (currentState == COUNTDOWN || currentState == ALARM) {
      enterPause();
    }
    buttonLongPress = false;
  }

  switch (currentState) {
    case IDLE:
      updateIdleDisplay(now);
      if (mugPresent && !lastLdrMug) enterCountdown(now);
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
        if (secondsRemaining == 0) enterAlarm(now);
      }
      break;

    case DRINKING:
      updateDrinkingDisplay(now);
      if (mugPresent && !lastLdrMug) { drinkLogged(now); break; }
      if (buttonPressed)             { drinkLogged(now); break; }
      break;

    case ALARM:
      updateAlarmDisplay(now);
      if (!mugPresent && lastLdrMug) {
        mugWasLifted = true;
        noTone(PIN_BUZZER);
        enterDrinking(now);
        break;
      }
      if (buttonPressed) {
        noTone(PIN_BUZZER);
        snoozeFromAlarm(now);
        break;
      }
      break;

    case NO_MUG:
      updateNoMugDisplay(now);
      if (mugPresent && !lastLdrMug) { enterCountdown(now); break; }
      break;

    case PAUSED:
      updatePausedDisplay(now);
      break;

    case CELEBRATING:
      updateCelebrationDisplay(now);
      if (now - alarmStartTime > 4000) enterCountdown(now);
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
// POT LIVE ADJUSTMENT
// =====================================================================
void checkPotAdjustment(unsigned long now) {
  if (now < potLockUntil) return;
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
  if (mugPresent) {
    lcd.setCursor(0, 0); lcd.print(F("    ( o_o )     "));
    lcd.setCursor(0, 1); lcd.print(F(" Mug detected!  "));
  } else {
    byte idx = random(0, N_IDLE_NOMUG);
    loadStr(FACES_IDLE_NOMUG, idx); lcd.setCursor(0, 0); lcd.print(lcdBuf);
    loadStr(MSG_IDLE_NOMUG, idx);   lcd.setCursor(0, 1); lcd.print(lcdBuf);
  }
}

void enterCountdown(unsigned long now) {
  currentState     = COUNTDOWN;
  secondsRemaining = countdownSeconds;
  lastSecondTick   = now;
  lastPotSeconds   = readInterval();
  potLockUntil     = 0;
  mugWasLifted     = false;
  personalityIdx   = random(0, 100);
  secretActive     = (random(0, SECRET_CHANCE) == 0);
  setRGB(0, 180, 0);
  updateCountdownDisplay(now);
  tone(PIN_BUZZER, NOTE_E4, 80);
}

void enterDrinking(unsigned long now) {
  currentState = DRINKING;
  setRGB(0, 220, 255);
  byte mIdx = random(0, N_DRINKING);
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(F("    ( o3o )~    "));
  loadStr(MSG_DRINKING, mIdx); lcd.setCursor(0, 1); lcd.print(lcdBuf);
  showSegDashes();
  tone(PIN_BUZZER, NOTE_G4, 100);
}

void drinkLogged(unsigned long now) {
  drinkCount++;
  isFirstCountdown = false;   // first cycle done after first drink
  byte fIdx = random(0, N_LOGGED);
  byte mIdx = random(0, N_LOGGED_MSG);

  lcd.clear();
  loadStr(FACES_LOGGED, fIdx); lcd.setCursor(0, 0); lcd.print(lcdBuf);
  lcd.setCursor(0, 1);
  lcd.print(F(" +1! Total: "));
  if (drinkCount < 10)  lcd.print(' ');
  if (drinkCount < 100) lcd.print(' ');
  lcd.print(drinkCount);
  if (drinkCount < 100) lcd.print(' ');

  setRGB(0, 255, 80);
  playDrinkLoggedTone();
  delay(1500);

  if (drinkCount > 0 && (drinkCount % CELEBRATE_EVERY) == 0) {
    enterCelebration(now);
  } else {
    enterCountdown(now);
  }
}

void enterCelebration(unsigned long now) {
  currentState   = CELEBRATING;
  alarmStartTime = now;
  byte idx = random(0, N_CELEBRATE);

  lcd.clear();
  loadStr(FACES_CELEBRATE, idx); lcd.setCursor(0, 0); lcd.print(lcdBuf);
  loadStr(MSG_CELEBRATE, idx);   lcd.setCursor(0, 1); lcd.print(lcdBuf);

  if (drinkCount < 10000) {
    int v = drinkCount;
    segBuffer[0] = readSegDigit((v / 1000) % 10);
    segBuffer[1] = readSegDigit((v / 100)  % 10);
    segBuffer[2] = readSegDigit((v / 10)   % 10);
    segBuffer[3] = readSegDigit( v         % 10);
    if (drinkCount < 1000) segBuffer[0] = SEG_BLANK;
    if (drinkCount < 100)  segBuffer[1] = SEG_BLANK;
    if (drinkCount < 10)   segBuffer[2] = SEG_BLANK;
  }
  playCelebrationFanfare();
}

void enterAlarm(unsigned long now) {
  currentState   = ALARM;
  alarmStartTime = now;
  isFirstCountdown = false;   // first cycle done if alarm fired
  personalityIdx = random(0, 100);
  setRGB(255, 120, 0);
  byte fIdx = personalityIdx % N_ALARM;
  byte mIdx = (personalityIdx + 3) % N_ALARM_MSG;
  lcd.clear();
  loadStr(FACES_ALARM_A, fIdx); lcd.setCursor(0, 0); lcd.print(lcdBuf);
  loadStr(MSG_ALARM, mIdx);     lcd.setCursor(0, 1); lcd.print(lcdBuf);
  showSegMinSec(0);
  playAlarmTone();
}

void enterNoMug() {
  currentState = NO_MUG;
  setRGB(255, 0, 0);
  tone(PIN_BUZZER, 880, 200);
  byte idx = random(0, N_IDLE_NOMUG);
  lcd.clear();
  loadStr(FACES_IDLE_NOMUG, idx); lcd.setCursor(0, 0); lcd.print(lcdBuf);
  loadStr(MSG_IDLE_NOMUG, idx);   lcd.setCursor(0, 1); lcd.print(lcdBuf);
  showSegDashes();
}

void enterPause() {
  stateBeforePause = currentState;
  pausedSecondsRemaining = secondsRemaining;
  currentState     = PAUSED;
  byte idx = random(0, N_PAUSED);
  setRGB(80, 80, 0);
  lcd.clear();
  loadStr(FACES_PAUSED, idx); lcd.setCursor(0, 0); lcd.print(lcdBuf);
  loadStr(MSG_PAUSED, idx);   lcd.setCursor(0, 1); lcd.print(lcdBuf);
  showSegPause();
  tone(PIN_BUZZER, NOTE_C4, 100);
}

void resumeFromPause(unsigned long now) {
  if (stateBeforePause == COUNTDOWN || stateBeforePause == ALARM) {
    currentState     = COUNTDOWN;
    secondsRemaining = pausedSecondsRemaining;
    lastSecondTick   = now;
    lastPotSeconds   = readInterval();
    potLockUntil     = now + POT_LOCK_MS;
    mugWasLifted     = false;
    personalityIdx   = random(0, 100);
    secretActive     = false;
    setRGB(0, 180, 0);

    if (secondsRemaining == 0) {
      enterAlarm(now);
    } else {
      updateCountdownDisplay(now);
      updateCountdownLED();
      tone(PIN_BUZZER, NOTE_G4, 80);
    }
  } else {
    enterIdle();
  }
}

void snoozeCountdown(unsigned long now) {
  secondsRemaining += SNOOZE_SEC;
  lastSecondTick    = now;
  lastPotSeconds    = readInterval();
  potLockUntil      = now + POT_LOCK_MS;

  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(F("    ( ~_- )     "));
  lcd.setCursor(0, 1); lcd.print(F(" Snoozed +1 min "));
  setRGB(180, 180, 0);
  tone(PIN_BUZZER, NOTE_A4, 80);
  delay(800);
  updateCountdownDisplay(now);
  setRGB(0, 180, 0);
}

void snoozeFromAlarm(unsigned long now) {
  secondsRemaining = SNOOZE_SEC;
  lastSecondTick   = now;
  lastPotSeconds   = readInterval();
  potLockUntil     = now + POT_LOCK_MS;

  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(F("    ( -_-; )    "));
  lcd.setCursor(0, 1); lcd.print(F(" Snoozed +1 min "));
  setRGB(180, 180, 0);
  tone(PIN_BUZZER, NOTE_A4, 80);
  delay(800);

  currentState = COUNTDOWN;
  personalityIdx = random(0, 100);
  secretActive   = false;
  updateCountdownDisplay(now);
  setRGB(0, 180, 0);
}

// =====================================================================
// DISPLAY UPDATERS
// =====================================================================

void updateCountdownDisplay(unsigned long now) {
  float ratio = (float)secondsRemaining / (float)countdownSeconds;
  byte idx = personalityIdx;

  lcd.clear();
  // GREETING: first countdown's first 25% of time (i.e. ratio > 0.75)
  if (isFirstCountdown && ratio > 0.75) {
    loadStr(FACES_GREETING, idx % N_GREETING); lcd.setCursor(0, 0); lcd.print(lcdBuf);
    loadStr(MSG_GREETING,   idx % N_GREETING); lcd.setCursor(0, 1); lcd.print(lcdBuf);
  } else if (secretActive) {
    byte sIdx = idx % N_SECRET;
    loadStr(SECRET_FACES, sIdx); lcd.setCursor(0, 0); lcd.print(lcdBuf);
    loadStr(SECRET_MSGS, sIdx);  lcd.setCursor(0, 1); lcd.print(lcdBuf);
  } else if (ratio > 0.5) {
    loadStr(FACES_HEALTHY, idx % N_HEALTHY); lcd.setCursor(0, 0); lcd.print(lcdBuf);
    loadStr(MSG_HEALTHY,   idx % N_HEALTHY); lcd.setCursor(0, 1); lcd.print(lcdBuf);
  } else if (ratio > 0.25) {
    loadStr(FACES_REMINDER, idx % N_REMINDER); lcd.setCursor(0, 0); lcd.print(lcdBuf);
    loadStr(MSG_REMINDER,   idx % N_REMINDER); lcd.setCursor(0, 1); lcd.print(lcdBuf);
  } else if (secondsRemaining > 10) {
    loadStr(FACES_URGENT, idx % N_URGENT); lcd.setCursor(0, 0); lcd.print(lcdBuf);
    loadStr(MSG_URGENT,   idx % N_URGENT); lcd.setCursor(0, 1); lcd.print(lcdBuf);
  } else {
    loadStr(FACES_CRITICAL, idx % N_CRITICAL); lcd.setCursor(0, 0); lcd.print(lcdBuf);
    loadStr(MSG_CRITICAL,   idx % N_CRITICAL); lcd.setCursor(0, 1); lcd.print(lcdBuf);
  }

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
    if (phase) lcd.print(F("    ( o3o )~    "));
    else       lcd.print(F("    ( o3o )     "));
  }
}

void updateAlarmDisplay(unsigned long now) {
  static unsigned long lastBlink = 0;
  static bool phase = false;
  byte fIdx = personalityIdx % N_ALARM;
  if (now - lastBlink > 600) {
    lastBlink = now;
    phase = !phase;
    setRGB(phase ? 255 : 120, phase ? 50 : 0, 0);
    lcd.setCursor(0, 0);
    if (phase) { loadStr(FACES_ALARM_A, fIdx); lcd.print(lcdBuf); }
    else       { loadStr(FACES_ALARM_B, fIdx); lcd.print(lcdBuf); }
  }
  static unsigned long lastBeep = 0;
  if (now - lastBeep > 1500) {
    lastBeep = now;
    tone(PIN_BUZZER, NOTE_A4, 250);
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
  if (ratio > 0.5) setRGB(0, 180, 0);
  else if (ratio > 0.25) setRGB(180, 100, 0);
  else setRGB(255, 30, 0);
}

// =====================================================================
// LDR / BUTTON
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

void readButtonState(unsigned long now) {
  bool raw = digitalRead(PIN_BUTTON);
  if (raw != lastRawButton) {
    if (raw == LOW) {
      buttonDownTime = now;
      buttonHeld     = false;
    } else {
      if (!buttonHeld && (now - buttonDownTime) >= DEBOUNCE_MS) buttonPressed = true;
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
  segBuffer[0] = readSegDigit(mins / 10);
  segBuffer[1] = readSegDigit(mins % 10);
  segBuffer[2] = readSegDigit(secs / 10);
  segBuffer[3] = readSegDigit(secs % 10);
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
  for (int i = 0; i < 4; i++) digitalWrite(DIGIT_PINS[i], HIGH);
  digitalWrite(PIN_595_LATCH, LOW);
  shiftOut(PIN_595_DATA, PIN_595_CLK, MSBFIRST, segBuffer[muxDigit]);
  digitalWrite(PIN_595_LATCH, HIGH);
  digitalWrite(DIGIT_PINS[muxDigit], LOW);
  delayMicroseconds(1800);
  digitalWrite(DIGIT_PINS[muxDigit], HIGH);
  muxDigit = (muxDigit + 1) % 4;
}

// =====================================================================
// INPUT HELPERS / RGB / BUZZER
// =====================================================================
unsigned long readInterval() {
  unsigned long raw = map(analogRead(PIN_POT), 0, 1023, POT_MIN_SEC, POT_MAX_SEC);
  return ((raw + (POT_STEP_SEC / 2)) / POT_STEP_SEC) * POT_STEP_SEC;
}

void setRGB(int r, int g, int b) {
  analogWrite(PIN_RGB_R, r);
  analogWrite(PIN_RGB_G, g);
  analogWrite(PIN_RGB_B, b);
}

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