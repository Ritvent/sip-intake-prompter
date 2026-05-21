// =====================================================================
// DropBot — Phase 1-4 Test Sketch
// =====================================================================

//#include <Arduino.h> remove comment if saving as .cpp
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

#define PIN_POT     A1
#define PIN_BUTTON  2

unsigned long pressCount = 0;
bool lastBtn = HIGH;

void setup() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("DropBot Test");
  lcd.setCursor(0, 1);
  lcd.print("Phase 1-4");
  delay(2000);
  lcd.clear();
}

void loop() {
  int potRaw  = analogRead(PIN_POT);
  int potSecs = map(potRaw, 0, 1023, 15, 120);

  bool btnNow = digitalRead(PIN_BUTTON);
  if (btnNow == LOW && lastBtn == HIGH) {
    pressCount++;
    delay(50);
  }
  lastBtn = btnNow;

  lcd.setCursor(0, 0);
  lcd.print("Pot: ");
  lcd.print(potSecs);
  lcd.print("s   ");

  lcd.setCursor(0, 1);
  lcd.print("Btn count: ");
  lcd.print(pressCount);
  lcd.print("   ");

  delay(50);
}