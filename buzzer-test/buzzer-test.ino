// =====================================================================
// DropBot — Phase 1-6 Test Sketch
// Tests: LCD, Pot (A1), Button (D2), LDR (A0), Buzzer (D8)
// =====================================================================
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

#define PIN_POT       A1
#define PIN_BUTTON    2
#define PIN_LDR       A0
#define PIN_BUZZER    8
#define LDR_THRESHOLD 400

unsigned long pressCount = 0;
bool lastBtn = HIGH;

void setup() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("DropBot Test");
  lcd.setCursor(0, 1);
  lcd.print("Phase 1-6");

  // 4-note startup melody (ascending C major arpeggio)
  tone(PIN_BUZZER, 262, 150); delay(180);  // C4
  tone(PIN_BUZZER, 330, 150); delay(180);  // E4
  tone(PIN_BUZZER, 392, 150); delay(180);  // G4
  tone(PIN_BUZZER, 523, 200); delay(250);  // C5
  noTone(PIN_BUZZER);

  delay(1000);
  lcd.clear();
}

void loop() {
  int potSecs = map(analogRead(PIN_POT), 0, 1023, 15, 120);
  int ldrRaw  = analogRead(PIN_LDR);
  bool mugOn  = (ldrRaw < LDR_THRESHOLD);

  bool btnNow = digitalRead(PIN_BUTTON);
  if (btnNow == LOW && lastBtn == HIGH) {
    pressCount++;
    tone(PIN_BUZZER, 880, 80);  // short beep on button press (A5 note)
    delay(50);
  }
  lastBtn = btnNow;

  lcd.setCursor(0, 0);
  lcd.print("Pot:");
  lcd.print(potSecs);
  lcd.print(" LDR:");
  lcd.print(ldrRaw);
  lcd.print("    ");

  lcd.setCursor(0, 1);
  lcd.print("Btn:");
  lcd.print(pressCount);
  lcd.print(" Mug:");
  lcd.print(mugOn ? "Yes" : "No ");
  lcd.print(" ");

  delay(100);
}