#include <Arduino.h>
#include <TM1637Display.h>

#define PIN_CLK 5
#define PIN_DIO 18

TM1637Display display(PIN_CLK, PIN_DIO);

void setup() {
  display.setBrightness(0x05, true);
  display.clear();
}

void loop() {
  display.showNumberDec(1234, false);
  delay(2000);

  display.showNumberDec(5678, false);
  delay(2000);

  display.clear();
  delay(1000);
}
