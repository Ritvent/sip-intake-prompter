// =====================================================================
// DropBot — Phase 1-8 Test Sketch
// Tests: LCD, Pot, Button, LDR, Buzzer, RGB, 4-digit display
// =====================================================================
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

#define PIN_POT       A1
#define PIN_BUTTON    2
#define PIN_LDR       A0
#define PIN_BUZZER    8
#define PIN_RGB_R     9
#define PIN_RGB_G     10
#define PIN_RGB_B     11
#define PIN_595_CLK   A2
#define PIN_595_LATCH A3
#define PIN_595_DATA  13
#define PIN_DIG1      A4    // shared with LCD SDA
#define PIN_DIG2      A5    // shared with LCD SCL
#define PIN_DIG3      1
#define PIN_DIG4      0
#define LDR_THRESHOLD 400

const int DIGIT_PINS[4] = {PIN_DIG1, PIN_DIG2, PIN_DIG3, PIN_DIG4};

// 7-seg segment encoding for common cathode (bit order: gfedcba)
const byte SEG_DIGITS[10] = {
  0b00111111, 0b00000110, 0b01011011, 0b01001111, 0b01100110,
  0b01101101, 0b01111101, 0b00000111, 0b01111111, 0b01101111
};

unsigned long pressCount = 0;
bool lastBtn = HIGH;
unsigned long lastColorChange = 0;
int colorIndex = 0;
unsigned long lastMuxUpdate = 0;
int muxDigit = 0;
byte segBuffer[4] = {0, 0, 0, 0};

const int colorVals[][3] = {
  {255,0,0}, {0,255,0}, {0,0,255}, {255,255,0},
  {0,255,255}, {255,0,255}, {255,255,255}, {0,0,0}
};

void setRGB(int r, int g, int b) {
  analogWrite(PIN_RGB_R, r);
  analogWrite(PIN_RGB_G, g);
  analogWrite(PIN_RGB_B, b);
}

void show4DigitNumber(int value) {
  if (value > 9999) value = 9999;
  int d[4] = {(value/1000)%10, (value/100)%10, (value/10)%10, value%10};
  bool leading = true;
  for (int i=0; i<4; i++) {
    if (leading && d[i]==0 && i<3) segBuffer[i] = 0;
    else { leading = false; segBuffer[i] = SEG_DIGITS[d[i]]; }
  }
}

void multiplexDisplay() {
  Wire.end();
  for (int i=0; i<4; i++) {
    pinMode(DIGIT_PINS[i], OUTPUT);
    digitalWrite(DIGIT_PINS[i], HIGH);
  }
  digitalWrite(PIN_595_LATCH, LOW);
  shiftOut(PIN_595_DATA, PIN_595_CLK, MSBFIRST, segBuffer[muxDigit]);
  digitalWrite(PIN_595_LATCH, HIGH);
  digitalWrite(DIGIT_PINS[muxDigit], LOW);
  delayMicroseconds(1800);
  digitalWrite(DIGIT_PINS[muxDigit], HIGH);
  Wire.begin();
  muxDigit = (muxDigit + 1) % 4;
}

void setup() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_RGB_R, OUTPUT);
  pinMode(PIN_RGB_G, OUTPUT);
  pinMode(PIN_RGB_B, OUTPUT);
  pinMode(PIN_595_DATA, OUTPUT);
  pinMode(PIN_595_CLK, OUTPUT);
  pinMode(PIN_595_LATCH, OUTPUT);
  for (int i=0; i<4; i++) {
    pinMode(DIGIT_PINS[i], OUTPUT);
    digitalWrite(DIGIT_PINS[i], HIGH);
  }
  setRGB(0, 0, 0);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("DropBot Test");
  lcd.setCursor(0, 1);
  lcd.print("Phase 1-8");

  tone(PIN_BUZZER, 262, 150); delay(180);
  tone(PIN_BUZZER, 330, 150); delay(180);
  tone(PIN_BUZZER, 392, 150); delay(180);
  tone(PIN_BUZZER, 523, 200); delay(250);
  noTone(PIN_BUZZER);

  delay(500);
  lcd.clear();
}

void loop() {
  unsigned long now = millis();
  int potSecs = map(analogRead(PIN_POT), 0, 1023, 15, 120);
  int ldrRaw = analogRead(PIN_LDR);

  bool btnNow = digitalRead(PIN_BUTTON);
  if (btnNow == LOW && lastBtn == HIGH) {
    pressCount++;
    tone(PIN_BUZZER, 880, 80);
    delay(50);
  }
  lastBtn = btnNow;

  if (now - lastColorChange >= 1500) {
    lastColorChange = now;
    setRGB(colorVals[colorIndex][0], colorVals[colorIndex][1], colorVals[colorIndex][2]);
    colorIndex = (colorIndex + 1) % 8;
  }

  show4DigitNumber(1234);

  static unsigned long lastLcd = 0;
  if (now - lastLcd >= 200) {
    lastLcd = now;
    lcd.setCursor(0, 0);
    lcd.print("Pot:");
    lcd.print(potSecs);
    lcd.print(" L:");
    lcd.print(ldrRaw);
    lcd.print("    ");
    lcd.setCursor(0, 1);
    lcd.print("Btn:");
    lcd.print(pressCount);
    lcd.print("       ");
  }

  if (now - lastMuxUpdate >= 2) {
    lastMuxUpdate = now;
    multiplexDisplay();
  }
}