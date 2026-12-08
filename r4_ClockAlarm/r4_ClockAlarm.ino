
/*Arduino R4 with Modulino Kob.*/
#include <Arduino_Modulino.h>
#include "Arduino_LED_Matrix.h"
#include "battle.h"

ArduinoLEDMatrix matrix;
ModulinoKnob knob;
bool lastPressed = false;
int16_t lastValue = 0;

const int BUZZ = 8;
const int SHADES[3] = {100, 50, 15};      
const int STEP = 5, SLOTS = 1440 / STEP; 



byte sunny[8][12] = {
  {0,0,0,0,1,1,0,0,0,0,0,0},
  {0,0,1,0,1,1,0,1,0,0,0,0},
  {0,0,0,1,0,0,1,0,0,0,0,0},
  {0,0,1,1,1,1,1,1,0,0,0,0},
  {0,0,1,1,1,1,1,1,0,0,0,0},
  {0,0,0,1,0,0,1,0,0,0,0,0},
  {0,0,1,0,1,1,0,1,0,0,0,0},
  {0,0,0,0,1,1,0,0,0,0,0,0}
};

byte cloudy[8][12] = {
  {0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,0,0,1,1,1,0,0,0,0,0},
  {0,0,0,1,1,1,1,1,0,0,0},
  {0,0,1,1,1,1,1,1,1,0,0,0},
  {0,1,1,1,1,1,1,1,1,1,0,0},
  {0,0,1,1,1,1,1,1,1,0,0,0},
  {0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,0,0,0,0,0,0,0,0,0,0}
};

byte rainy[8][12] = {
  {0,0,0,0,1,1,1,0,0,0,0,0},
  {0,0,0,1,1,1,1,1,0,0,0,0},
  {0,0,1,1,1,1,1,1,1,0,0,0},
  {0,1,1,1,1,1,1,1,1,1,0,0},
  {0,0,1,1,1,1,1,1,1,0,0,0},
  {0,0,0,0,1,0,1,0,0,0,0,0},
  {0,0,0,1,0,1,0,1,0,0,0},
  {0,0,1,0,1,0,1,0,0,0,0}
};

byte stormy[8][12] = {
  {0,0,0,1,1,1,1,0,0,0,0,0},
  {0,0,1,1,1,1,1,1,0,0,0,0},
  {0,1,1,1,1,1,1,1,1,0,0,0},
  {0,0,1,1,1,1,1,1,0,0,0,0},
  {0,0,0,0,0,1,0,0,0,0,0,0},
  {0,0,0,0,1,1,0,0,0,0,0,0},
  {0,0,0,0,0,1,1,0,0,0,0,0},
  {0,0,0,0,0,1,0,0,0,0,0,0}
};

byte snowy[8][12] = {
  {0,0,0,0,0,1,0,0,0,0,0,0},
  {0,0,0,1,0,1,0,1,0,0,0,0},
  {0,0,0,0,1,1,1,0,0,0,0,0},
  {0,1,0,1,1,1,1,1,0,1,0,0},
  {0,0,0,0,1,1,1,0,0,0,0,0},
  {0,0,0,1,0,1,0,1,0,0,0,0},
  {0,0,0,0,0,1,0,0,0,0,0,0},
  {0,0,0,0,0,0,0,0,0,0,0,0}
};

enum Mode { NORMAL, SETTING, RINGING };
Mode mode = NORMAL;
int shade = 0, slot = 480 / STEP, curH = -1, curM = -1, lastFired = -1, note = 0;
bool armed = false, wasDown = false, skipRelease = false;
unsigned long downAt = 0, ringAt = 0, noteEnd = 0;

void sendCyd(const char *json) { Serial1.print(json); Serial1.print('\n'); }

void showAlarm(const char *prefix) {            
  char b[64];
  if (!prefix) { sendCyd("{\"cmd\":\"alarm\",\"t\":\"\"}"); return; }
  int m = slot * STEP, h = (m / 60) % 12;
  snprintf(b, sizeof(b), "{\"cmd\":\"alarm\",\"t\":\"%s%d:%02d%c\"}", prefix, h ? h : 12, m % 60, m < 720 ? 'A' : 'P');
  sendCyd(b);
}

void stopAlarm() { noTone(BUZZ); mode = NORMAL; armed = false; showAlarm(nullptr); }

void setup() {
  matrix.begin();
  Serial.begin(115200);
  Serial1.begin(115200);              // link to the CYD
  Modulino.begin();
  knob.begin();
  knob.set(0);
  Serial.println("Modulino Knob ready");
  buildSong();
}

void loop() {
 // weather icons, switched every 2s without blocking
  static byte (*icons[])[12] = {sunny, cloudy, rainy, stormy, snowy};
  static unsigned long iconAt = 0;
  static int icon = -1;
  if (icon < 0 || millis() - iconAt >= 2000) {
    icon = (icon + 1) % 5;
    iconAt = millis();
    matrix.renderBitmap(icons[icon], 8, 12);
  }

  // knob values to Serial Monitor
  int16_t value = knob.get();
  if (value != lastValue) {
    lastValue = value;
    Serial.print("Knob value: ");
    Serial.println(value);
  }
  bool pressed = knob.isPressed();
  if (pressed != lastPressed) {
    lastPressed = pressed;
    Serial.println(pressed ? "Knob button: PRESSED" : "Knob button: RELEASED");
  }

  // time from the CYD ("T,hour,minute")
  static char line[40];
  static int n = 0;
  while (Serial1.available()) {
    char c = Serial1.read();
    if (c == '\n') { line[n] = 0; if (line[0] == 'T') sscanf(line + 2, "%d,%d", &curH, &curM); n = 0; }
    else if (n < 39) line[n++] = c;
  }

  // turning sets the alarm
  if (mode == SETTING) {
    int v = knob.get();
    if (v < 0) knob.set(v = SLOTS - 1);
    if (v >= SLOTS) knob.set(v = 0);
    if (v != slot) { slot = v; showAlarm("SET "); }
  }

  bool down = knob.isPressed();
  if (down && !wasDown) {
    downAt = millis();
    if (mode == RINGING) { stopAlarm(); skipRelease = true; }
  }
  if (!down && wasDown) {
    bool hold = millis() - downAt > 1000;
    if (skipRelease) skipRelease = false;
    else if (mode == NORMAL && hold) { mode = SETTING; knob.set(slot); showAlarm("SET "); }
    else if (mode == NORMAL) {
      char b[40];
      shade = (shade + 1) % 3;
      snprintf(b, sizeof(b), "{\"cmd\":\"bright\",\"v\":%d}", SHADES[shade]);
      sendCyd(b);
    }
    else if (mode == SETTING && hold) { mode = NORMAL; armed = false; showAlarm(nullptr); }
    else if (mode == SETTING) { mode = NORMAL; armed = true; lastFired = -1; showAlarm("ALM "); }
  }
  wasDown = down;

  // alarm fires
  if (armed && mode == NORMAL && curH >= 0 && curH * 60 + curM == slot * STEP && lastFired != slot) {
    lastFired = slot; mode = RINGING; ringAt = millis(); note = 0; noteEnd = 0;
  }
   if (mode == RINGING) {
    if (millis() > noteEnd) {
      SongNote s = song[note];
      if (s.f) tone(BUZZ, s.f, s.ms * 9 / 10); else noTone(BUZZ);
      noteEnd = millis() + s.ms;
      if (++note >= songLen) { note = 0; noteEnd += 1000; }   // loop with a 1s gap
    }
    if (millis() - ringAt > 60000) stopAlarm();
  }
  delay(10);
}
 