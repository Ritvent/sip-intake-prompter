// =====================================================================
// DropBot — Phase 1-5 Test Sketch
// Tests: LCD, Potentiometer (A1), Button (D2), LDR (A0)
// =====================================================================
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

#define PIN_POT      A1
#define PIN_BUTTON   2
#define PIN_LDR      A0
#define LDR_THRESHOLD 400   // LDR raw value below this = "mug present"

unsigned long pressCount = 0;
bool lastBtn = HIGH;

void setup() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("DropBot Test");
  lcd.setCursor(0, 1);
  lcd.print("Phase 1-5");
  delay(2000);
  lcd.clear();
}

void loop() {
  // Read sensors
  int potSecs  = map(analogRead(PIN_POT), 0, 1023, 15, 120);
  int ldrRaw   = analogRead(PIN_LDR);
  bool mugOn   = (ldrRaw < LDR_THRESHOLD);

  // Button with simple debounce
  bool btnNow = digitalRead(PIN_BUTTON);
  if (btnNow == LOW && lastBtn == HIGH) {
    pressCount++;
    delay(50);
  }
  lastBtn = btnNow;

  // Line 1: Pot seconds + LDR raw value
  lcd.setCursor(0, 0);
  lcd.print("Pot:");
  lcd.print(potSecs);
  lcd.print(" LDR:");
  lcd.print(ldrRaw);
  lcd.print("    ");

  // Line 2: Button count + mug status
  lcd.setCursor(0, 1);
  lcd.print("Btn:");
  lcd.print(pressCount);
  lcd.print(" Mug:");
  lcd.print(mugOn ? "Yes" : "No ");
  lcd.print(" ");

  delay(100);
}