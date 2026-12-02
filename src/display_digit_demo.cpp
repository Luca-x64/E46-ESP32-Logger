#include <Arduino.h>
#include "display_gpio.h"

// Dedicated bench firmware: no USB Host, FTDI, vehicle buses or button handling.
static_assert(DisplayConfig::digitEnabled,"Enable the digit in config/display.json before building its bench demo");
DisplayGpio::Digit digit;
void showDigit(char symbol) {
 digit.show(symbol);
 Serial.printf("DIGIT_DEMO symbol=%c config=%s mask=%02X",symbol,DisplayConfig::id,unsigned(DisplayUi::digitSegments(symbol)));
 for(unsigned i=0;i<7;++i)Serial.printf(" %c=%d:%s",char('a'+i),DisplayConfig::segmentPins[i],DisplayUi::digitSegmentLevel(symbol,i,DisplayConfig::commonAnode)?"HIGH":"LOW");
 Serial.println();
}
void setup() {
 Serial.begin(115200);
 digit.begin();
 Serial.println("DIGIT_DEMO boot synthetic_only=yes vehicle_io=absent button=ignored period_ms=1500 sequence=0123456789-");
}
void loop() {
 static constexpr char sequence[]="0123456789-";
 static uint32_t last=0;
 static unsigned next=0;
 static bool first=true;
 const uint32_t now=millis();
 if(first || uint32_t(now-last)>=1500){
  first=false;last=now;showDigit(sequence[next]);next=(next+1)%(sizeof(sequence)-1);
 }
 delay(1);
}
