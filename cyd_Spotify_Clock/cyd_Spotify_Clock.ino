

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <SPI.h>
#include <time.h>

#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <TJpg_Decoder.h>
#include <ArduinoJson.h>
#include <SpotifyArduino.h>
#include <SpotifyArduinoCert.h>
#include "bg_day.h"
#include "bg_night.h"
#include "weather_icons.h"

// ------------------- SETTINGS -------------------
const char WIFI_SSID[] = ""; //Wifi     
const char WIFI_PASS[] = ""; //Wifi password.

const char CLIENT_ID[]     = ""; //Spotify client ID
const char CLIENT_SECRET[] = ""; //Spotify secret token
const char REFRESH_TOKEN[] = ""; //Spotify refresh token
#define SPOTIFY_MARKET "US"
#define LATITUDE    ""       //weather latitude
#define LONGITUDE "" //weather longitude
#define LOCATION_NAME "" //City, State
#define TIMEZONE  "" //Time zone

const unsigned long SPOTIFY_POLL_MS = 5000;
const unsigned long WEATHER_POLL_MS = 15UL * 60UL * 1000UL;
const unsigned long R4_TIMEOUT_MS   = 30000;


#define TS_MINX 200
#define TS_MAXX 3700
#define TS_MINY 240
#define TS_MAXY 3800


// CYD pins
#define TFT_BL_PIN 21
#define TOUCH_CS   33
#define TOUCH_IRQ  36
#define TOUCH_MOSI 32
#define TOUCH_MISO 39
#define TOUCH_CLK  25
#define R4_RX_PIN  35
#define R4_TX_PIN  27

#define SPOTIFY_GREEN 0x1DB9
#define GREY          0x8410


#define COL_TIME   0xFFFF   // white digits
#define COL_SHADOW 0x0000   // dark blue drop shadow
#define COL_ACCENT 0x07FF   // blue
#define COL_HI     0xFD20   // orange
#define COL_DIM    0x8410
#define R4_RX_PIN  35
#define R4_TX_PIN  22   


int filterMode = 0;
const int N_FILTERS = 5;

uint16_t tint(uint16_t c) {
  if (filterMode == 0 || c == 0) return c;
  int r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
  int lum = (r * 30 + (g >> 1) * 59 + b * 11) / 100;
  switch (filterMode) {
    case 1: r = 0; g = 0; b = lum * 90 / 100; break;                      
    case 2: r = r * 60 / 100; g = g * 90 / 100; break;
    case 3: r = 0; b = 0; g = lum * 2; break;
    case 4: r = lum * 85 / 100; g = 0; b = 0; break;
  }
  return (uint16_t)((r << 11) | (g << 5) | b);
}

TFT_eSPI tft = TFT_eSPI();
SPIClass touchSPI(VSPI);
XPT2046_Touchscreen ts(TOUCH_CS, TOUCH_IRQ);

WiFiClientSecure spotifyClient;
SpotifyArduino spotify(spotifyClient, CLIENT_ID, CLIENT_SECRET, REFRESH_TOKEN);

enum Page { PAGE_CLOCK, PAGE_SPOTIFY };
Page page = PAGE_SPOTIFY;


bool wasTouched = false;
unsigned long lastTap = 0;


struct Btn { int x, y, w, h; };
const Btn BTN_PREV = {172, 104, 42, 44};
const Btn BTN_PLAY = {222, 104, 42, 44};
const Btn BTN_NEXT = {272, 104, 42, 44};


bool inBtn(int bx, int by, int bw, int bh, int x, int y) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}


struct Weather {
  bool ok = false;
  int temp = 0, hi = 0, lo = 0;
  char cond[24] = "";
} wx;
bool wxDirty = false;

struct R4Clock {
  int h = 0, m = 0;
  char d[24] = "";
} r4Clock;
unsigned long r4LastMsg = 0;

int lastMin = -1;
bool lastSrcR4 = false;
unsigned long nextWeather = 0;

// colon blink state
int colX = -1, colY = 0, colS = 8;
bool colOn = true;

bool r4Fresh() {
  return r4LastMsg != 0 && millis() - r4LastMsg < R4_TIMEOUT_MS;
}


struct NowPlaying {
  char title[100];
  char artist[100];
  char artUrl[160];
  int artWidth;
  bool isPlaying;
  long progressMs;
  long durationMs;
} np;

char shownTitle[100] = "";
char shownArt[160] = "";
int shownPlaying = -1;
bool spotifyFull = true;
int spState = 0;            
unsigned long nextSpotify = 0;
unsigned long lastTick = 0;

char sentTitle[100] = "";
int sentState = -1;

bool isNight(int hour);
void switchPage();
void cycleFilter();
char r4Loc[32] = "";
char alarmTxt[16] = "";

char r4Buf[320];
size_t r4Len = 0;


bool tftOutput(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t *bitmap) {
  if (y >= tft.height()) return 0;
  if (filterMode != 0) {
    for (int i = 0; i < w * h; i++) {
      uint16_t c = (bitmap[i] >> 8) | (bitmap[i] << 8);
      c = tint(c);
      bitmap[i] = (c >> 8) | (c << 8);
    }
  }
  tft.pushImage(x, y, w, h, bitmap);
  return 1;
}


const char *wmoText(int c) {
  if (c == 0) return "Clear";
  if (c <= 2) return "Partly cloudy";
  if (c == 3) return "Overcast";
  if (c == 45 || c == 48) return "Fog";
  if (c >= 51 && c <= 57) return "Drizzle";
  if (c >= 61 && c <= 67) return "Rain";
  if (c >= 71 && c <= 77) return "Snow";
  if (c >= 80 && c <= 82) return "Showers";
  if (c >= 85 && c <= 86) return "Snow showers";
  if (c >= 95) return "Thunderstorm";
  return "--";
}

void drawFitted(const char *s, int x, int y, int font, int maxW, uint16_t color) {
  char buf[110];
  strlcpy(buf, s, sizeof(buf));
  int len = strlen(buf);
  if (tft.textWidth(buf, font) > maxW) {
    int dots = tft.textWidth("...", font);
    while (len > 3 && tft.textWidth(buf, font) + dots > maxW) buf[--len] = 0;
    strcat(buf, "...");
  }
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(color, TFT_BLACK);
  tft.setTextPadding(maxW);
  tft.drawString(buf, x, y, font);
  tft.setTextPadding(0);
}

void fmtMs(long ms, char *out, size_t n) {
  if (ms < 0) ms = 0;
  long s = ms / 1000;
  snprintf(out, n, "%ld:%02ld", s / 60, s % 60);
}

void drawClockIcon() {
  tft.drawCircle(294, 18, 10, tint(TFT_WHITE));
  tft.drawLine(294, 18, 294, 11, tint(TFT_WHITE));
  tft.drawLine(294, 18, 299, 20, tint(TFT_WHITE));
}

void showMessage(const char *a, const char *b) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextPadding(0);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(tint(TFT_WHITE), TFT_BLACK);
  tft.drawString(a, 160, 110, 4);
  tft.setTextColor(tint(GREY), TFT_BLACK);
  tft.drawString(b, 160, 145, 2);
}


void backlightInit() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(TFT_BL_PIN, 5000, 8);
  ledcWrite(TFT_BL_PIN, 255);
#else
  ledcSetup(0, 5000, 8);
  ledcAttachPin(TFT_BL_PIN, 0);
  ledcWrite(0, 255);
#endif
}

void setBacklight(int pct) {
  pct = constrain(pct, 5, 100);
  int duty = pct * 255 / 100;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(TFT_BL_PIN, duty);
#else
  ledcWrite(0, duty);
#endif
}


void handleR4Line(const char *line) {
  DynamicJsonDocument doc(512);
  if (deserializeJson(doc, line)) return;

  const char *cmd = doc["cmd"] | "";
  if (strcmp(cmd, "toggle") == 0) { switchPage(); return; }
  if (strcmp(cmd, "filter") == 0) { cycleFilter(); return; }
  if (strcmp(cmd, "bright") == 0) { setBacklight(doc["v"] | 100); return; }
  if (strcmp(cmd, "alarm") == 0) { strlcpy(alarmTxt, doc["t"] | "", sizeof(alarmTxt)); return; }

  if (!doc.containsKey("h")) return;

  r4Clock.h = doc["h"] | 0;
  r4Clock.m = doc["m"] | 0;
  strlcpy(r4Clock.d, doc["d"] | "", sizeof(r4Clock.d));
  strlcpy(r4Loc, doc["loc"] | "", sizeof(r4Loc));
  r4LastMsg = millis();

  if (doc.containsKey("temp")) {
    int t = (int)round((float)(doc["temp"] | 0.0f));
    int hi = (int)round((float)(doc["hi"] | 0.0f));
    int lo = (int)round((float)(doc["lo"] | 0.0f));
    const char *c = doc["c"] | "";
    if (!wx.ok || t != wx.temp || hi != wx.hi || lo != wx.lo || strcmp(c, wx.cond) != 0) {
      wx.temp = t; wx.hi = hi; wx.lo = lo;
      strlcpy(wx.cond, c, sizeof(wx.cond));
      wx.ok = true;
      wxDirty = true;
    }
  }
}

void readR4() {
  while (Serial2.available()) {
    char c = Serial2.read();
    if (c == '\n') {
      r4Buf[r4Len] = 0;
      if (r4Len > 2) handleR4Line(r4Buf);
      r4Len = 0;
    } else if (c != '\r' && r4Len < sizeof(r4Buf) - 1) {
      r4Buf[r4Len++] = c;
    }
  }
}

void sendToR4(bool playing, const char *title, const char *artist) {
  DynamicJsonDocument doc(384);
  doc["p"] = playing ? 1 : 0;
  if (playing) {
    char t[50], a[40];
    int n = 0;
    for (const char *s = title; *s && n < 48; s++) t[n++] = (*s >= 32 && *s < 127) ? *s : '?';
    t[n] = 0;
    n = 0;
    for (const char *s = artist; *s && n < 38; s++) a[n++] = (*s >= 32 && *s < 127) ? *s : '?';
    a[n] = 0;
    doc["t"] = t;
    doc["a"] = a;
  }
  serializeJson(doc, Serial2);
  Serial2.print('\n');
}


bool fetchWeather() {
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient http;
  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + String(LATITUDE, 4) +
               "&longitude=" + String(LONGITUDE, 4) +
               "&current=temperature_2m,weather_code" +
               "&daily=temperature_2m_max,temperature_2m_min" +
               "&temperature_unit=fahrenheit&timezone=auto&forecast_days=1";
  if (!http.begin(c, url)) return false;
  http.setTimeout(8000);
  int code = http.GET();
  bool ok = false;
  if (code == 200) {
    DynamicJsonDocument doc(2048);
    if (!deserializeJson(doc, http.getString())) {
      wx.temp = (int)round((float)(doc["current"]["temperature_2m"] | 0.0f));
      int wc = doc["current"]["weather_code"] | -1;
      wx.hi = (int)round((float)(doc["daily"]["temperature_2m_max"][0] | 0.0f));
      wx.lo = (int)round((float)(doc["daily"]["temperature_2m_min"][0] | 0.0f));
      strlcpy(wx.cond, wmoText(wc), sizeof(wx.cond));
      wx.ok = true;
      ok = true;
    }
  }
  http.end();
  return ok;
}


static const uint8_t DIG[10][7] = {
  {0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110},  // 0
  {0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110},  // 1
  {0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111},  // 2
  {0b11110, 0b00001, 0b00001, 0b01110, 0b00001, 0b00001, 0b11110},  // 3
  {0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010},  // 4
  {0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110},  // 5
  {0b00110, 0b01000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110},  // 6
  {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000},  // 7
  {0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110},  // 8
  {0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100}   // 9
};

int glyphCells(char c) { return c == ':' ? 2 : 5; }

int glyphStrWidth(const char *s, int sc) {
  int cells = 0;
  for (int i = 0; s[i]; i++) {
    cells += glyphCells(s[i]);
    if (s[i + 1]) cells += 1;
  }
  return cells * sc;
}

void drawGlyph(char ch, int x, int y, int sc, uint16_t col, uint16_t sh) {
  uint8_t rows[7] = {0, 0, 0, 0, 0, 0, 0};
  int wc = 5;
  if (ch >= '0' && ch <= '9') {
    for (int r = 0; r < 7; r++) rows[r] = DIG[ch - '0'][r];
  } else if (ch == '-') {
    rows[3] = 0b11111;
  } else if (ch == ':') {
    rows[1] = rows[2] = rows[4] = rows[5] = 0b11;
    wc = 2;
  } else {
    return;
  }
  int off = sc / 3 + 1;
  for (int pass = 0; pass < 2; pass++) {
    uint16_t c = (pass == 0) ? sh : col;
    int o = (pass == 0) ? off : 0;
    for (int r = 0; r < 7; r++)
      for (int cc = 0; cc < wc; cc++)
        if ((rows[r] >> (wc - 1 - cc)) & 1)
          tft.fillRect(x + cc * sc + o, y + r * sc + o, sc - 1, sc - 1, c);
  }
}


int drawGlyphStr(const char *s, int x, int y, int sc, uint16_t col, uint16_t sh, int *colonX) {
  for (int i = 0; s[i]; i++) {
    if (s[i] == ':' && colonX) *colonX = x;
    drawGlyph(s[i], x, y, sc, col, sh);
    x += (glyphCells(s[i]) + 1) * sc;
  }
  return x;
}


void pixText(const char *s, int x, int y, int size, uint16_t color, uint8_t datum, bool shadow) {
  char buf[32];
  int n = 0;
  for (; s[n] && n < 31; n++) buf[n] = toupper((unsigned char)s[n]);
  buf[n] = 0;
  tft.setTextSize(size);
  tft.setTextDatum(datum);
  tft.setTextPadding(0);
  if (shadow) {
    tft.setTextColor(tint(COL_SHADOW));
    tft.drawString(buf, x + 2, y + 2, 1);
  }
  tft.setTextColor(color);
  tft.drawString(buf, x, y, 1);
  tft.setTextSize(1);
}
uint16_t iconColor(char ch) {
  switch (ch) {
    case 'K': return TFT_BLACK;       // outline
    case 'Y': return tint(0xFFE0);    // moon, rays, lightning
    case 'O': return tint(0xFDC4);    // sun disc (amber)
    case 'C': return tint(0xE73C);    // light cloud
    case 'D': return tint(0xAD76);    // light cloud shade
    case 'G': return tint(0xA514);    // storm cloud
    case 'H': return tint(0x6B4D);    // storm cloud shade
    case 'B': return tint(0x041F);    // rain
    case 'S': return tint(0xFFFF);    // snow
  }
  
}
void drawWeatherIcon(int kind, int x0, int y0, int P) {
  const char *const *art = IC_CLOUD;
  switch (kind) {
    case 0: art = IC_SUN;      break;
    case 1: art = IC_MOON;     break;
    case 2: art = IC_PARTLY;   break;
    case 4: art = IC_RAIN;     break;
    case 5: art = IC_SNOW;     break;
    case 6: art = IC_STORM;    break;
    case 7: art = IC_FOG;      break;
    case 8: art = IC_PARTLYN;  break;
    case 9: art = IC_OVERCAST; break;
  }
  for (int r = 0; r < 16; r++) {
    int c = 0;
    while (c < 16) {
      char ch = art[r][c];
      if (ch == '.') { c++; continue; }
      int s = c;
      while (c < 16 && art[r][c] == ch) c++;
      tft.fillRect(x0 + s * P, y0 + r * P, (c - s) * P, P, iconColor(ch));
    }
  }
}

int iconFor(const char *cond, int hour) {
  char b[24];
  int n = 0;
  for (; cond[n] && n < 23; n++) b[n] = tolower((unsigned char)cond[n]);
  b[n] = 0;
  bool night = isNight(hour);
  if (strstr(b, "thunder") || strstr(b, "storm")) return 6;
  if (strstr(b, "snow")) return 5;
  if (strstr(b, "rain") || strstr(b, "drizzle") || strstr(b, "shower")) return 4;
  if (strstr(b, "fog") || strstr(b, "mist") || strstr(b, "haze")) return 7;
  if (strstr(b, "partly")) return night ? 8 : 2;
  if (strstr(b, "overcast")) return 9;
  if (strstr(b, "cloud")) return 3;
  if (strstr(b, "clear") || strstr(b, "sun")) return night ? 1 : 0;
  return 3;
}
int currentHour() {
  time_t now = time(nullptr);
  if (now > 1600000000) {            // clock has been set by NTP
    struct tm t;
    localtime_r(&now, &t);
    return t.tm_hour;
  }
  if (r4Fresh()) return r4Clock.h;   
  return 12;
}
int bgShown = -1;   // 0 = day, 1 = night

bool isNight(int hour) { return hour < 6 || hour >= 18; }

void drawBg() {
  TJpgDec.setJpgScale(1);
  if (bgShown == 1) TJpgDec.drawJpg(0, 0, bg_night, bg_night_len);
  else              TJpgDec.drawJpg(0, 0, bg_day, bg_day_len);
}


void restoreBg(int x, int y, int w, int h) {
  tft.setViewport(x, y, w, h, false);
  drawBg();
  tft.resetViewport();
}


void drawSourceTag(bool fromR4) {
  restoreBg(250, 218, 70, 20);
  tft.setTextDatum(TR_DATUM);
  tft.setTextPadding(0);
  tft.setTextColor(fromR4 ? tint(SPOTIFY_GREEN) : tint(TFT_WHITE));
  tft.drawString(fromR4 ? "R4" : "local", 314, 222, 2);
}

void drawWeather() {
  restoreBg(0, 106, 320, 134);
  for (int x = 8; x < 312; x += 10) tft.fillRect(x, 104, 6, 3, tint(COL_DIM));  // dashed divider

  const char *loc = (r4Loc[0] != 0) ? r4Loc : LOCATION_NAME;
  char lb[17];
  strlcpy(lb, loc, sizeof(lb));
  pixText(lb, 14, 220, 2, tint(COL_ACCENT), TL_DATUM, false);

  if (!wx.ok) {
    pixText("NO WEATHER DATA", 160, 160, 2, tint(COL_DIM), TC_DATUM, false);
    drawSourceTag(r4Fresh());
    return;
  }

  drawWeatherIcon(iconFor(wx.cond, currentHour()), 22, 122, 4);

  char tb[8];
  snprintf(tb, sizeof(tb), "%d", wx.temp);
  int tx = 110, ty = 116;
  int endx = drawGlyphStr(tb, tx, ty, 5, tint(COL_TIME), tint(COL_SHADOW), nullptr);
  tft.drawRect(endx + 2, ty + 2, 8, 8, tint(COL_TIME));      // degree sign
  tft.drawRect(endx + 3, ty + 3, 6, 6, tint(COL_TIME));
  pixText("F", endx + 16, ty + 3, 4, tint(COL_TIME), TL_DATUM, true);

  char cb[15];
  strlcpy(cb, wx.cond, sizeof(cb));
  pixText(cb, 110, 160, 2, tint(TFT_WHITE), TL_DATUM, true);

  char hb[12], lbuf[12];
  snprintf(hb, sizeof(hb), "HI %d", wx.hi);
  snprintf(lbuf, sizeof(lbuf), "LO %d", wx.lo);
  pixText(hb, 14, 190, 2, tint(COL_HI), TL_DATUM, false);
  pixText(lbuf, 110, 190, 2, tint(COL_ACCENT), TL_DATUM, false);

  drawSourceTag(r4Fresh());
}

void drawTime(int h24, int mn, bool full) {
  static char shown[8] = "";
  static int shownPM = -1;
  char tm[8];
  int h = h24 % 12;
  snprintf(tm, sizeof(tm), "%d:%02d", h ? h : 12, mn);

  const int S = 8;
  int tw = glyphStrWidth(tm, S);
  int x0 = (320 - (tw + 46)) / 2, x = x0;
  bool all = full || strlen(tm) != strlen(shown) || (h24 >= 12) != shownPM;
  if (all) restoreBg(0, 0, 320, 76);

  for (int i = 0; tm[i]; i++) {
    int w = glyphCells(tm[i]) * S;
    if (tm[i] == ':') { colX = x; colY = 10; colS = S; }
    if (all || tm[i] != shown[i]) {
      if (!all) restoreBg(x, 10, w + 6, 62);
      drawGlyph(tm[i], x, 10, S, tint(COL_TIME), tint(COL_SHADOW));
      if (tm[i] == ':') colOn = true;
    }
    x += w + S;
  }
  if (all) pixText(h24 < 12 ? "AM" : "PM", x0 + tw + 10, 42, 3, tint(COL_ACCENT), TL_DATUM, true);
  strlcpy(shown, tm, sizeof(shown));
  shownPM = (h24 >= 12);
}

void updateClock(bool full) {
  static char shownDate[24] = "", shownAlarm[16] = "";
  int h24, mn;
  char d[24];
  bool srcR4 = r4Fresh();

  if (srcR4) {
    h24 = r4Clock.h;
    mn = r4Clock.m;
    strlcpy(d, r4Clock.d, sizeof(d));
  } else {
    struct tm t;
    if (!getLocalTime(&t, 50)) return;
    h24 = t.tm_hour;
    mn = t.tm_min;
    strftime(d, sizeof(d), "%a, %b %e", &t);
  }

  bool rowChanged = full || strcmp(d, shownDate) != 0 || strcmp(alarmTxt, shownAlarm) != 0;
  if (!rowChanged && mn == lastMin && srcR4 == lastSrcR4) return;
  bool srcChanged = full || srcR4 != lastSrcR4;
  lastMin = mn;
  lastSrcR4 = srcR4;

  drawTime(h24, mn, full);
  if (rowChanged) {
    restoreBg(0, 76, 320, 27);
    pixText(d, 160, 78, 2, tint(TFT_WHITE), TC_DATUM, false);
    if (alarmTxt[0]) {
      tft.setTextDatum(TR_DATUM);
      tft.setTextColor(tint(0xF800));
      tft.drawString(alarmTxt, 314, 80, 2);   // red, right side
    }
    strlcpy(shownDate, d, sizeof(shownDate));
    strlcpy(shownAlarm, alarmTxt, sizeof(shownAlarm));
  }
  if (srcChanged) drawSourceTag(srcR4);
}

void blinkColon() {
  if (colX < 0) return;
  bool on = ((millis() / 1000) % 2) == 0;
  if (on == colOn) return;
  colOn = on;
  restoreBg(colX, colY, 2 * colS + colS / 3 + 2, 7 * colS + colS / 3 + 2);
  if (on) drawGlyph(':', colX, colY, colS, tint(COL_TIME), tint(COL_SHADOW));
}


void updateClockPage(bool full) {
  int want = isNight(currentHour()) ? 1 : 0;
  if (full || want != bgShown) {
    bgShown = want;
    drawBg();
    lastMin = -1;
    full = true;
  }
  updateClock(full);
  if (full || wxDirty) {
    drawWeather();
    wxDirty = false;
  }
  if (!r4Fresh() && millis() > nextWeather) {
    nextWeather = millis() + WEATHER_POLL_MS;
    if (fetchWeather() || !wx.ok) drawWeather();
  }
  blinkColon();
}


void onCurrentlyPlaying(CurrentlyPlaying cp) {
  strlcpy(np.title, cp.trackName ? cp.trackName : "", sizeof(np.title));
  const char *artist = (cp.numArtists > 0 && cp.artists[0].artistName) ? cp.artists[0].artistName : "";
  strlcpy(np.artist, artist, sizeof(np.artist));
  np.isPlaying = cp.isPlaying;
  np.progressMs = cp.progressMs;
  np.durationMs = cp.durationMs;
  np.artUrl[0] = 0;
  np.artWidth = 0;
  if (cp.numImages > 0) {
    int idx = (cp.numImages > 1) ? 1 : 0;
    if (cp.albumImages[idx].url) strlcpy(np.artUrl, cp.albumImages[idx].url, sizeof(np.artUrl));
    np.artWidth = cp.albumImages[idx].width;
  }
}

void drawArt() {
  tft.fillRect(8, 8, 160, 160, TFT_BLACK);
  if (np.artUrl[0] == 0) return;

  int scale = 1;
  while (np.artWidth / scale > 160 && scale < 8) scale *= 2;

  uint8_t *img = nullptr;
  int imgSize = 0;
  bool got = spotify.getImage(np.artUrl, &img, &imgSize);

  if (got) {
    TJpgDec.setJpgScale(scale);
    TJpgDec.drawJpg(8, 8, img, imgSize);
    free(img);
  }
}

void drawTrackText() {
  drawFitted(np.title, 8, 172, 4, 304, tint(TFT_WHITE));
  drawFitted(np.artist, 8, 202, 2, 304, tint(GREY));
}

void drawButtons() {
  tft.fillRect(170, 100, 150, 52, TFT_BLACK);
  uint16_t c = tint(TFT_WHITE);
  const Btn *bs[3] = {&BTN_PREV, &BTN_PLAY, &BTN_NEXT};
  for (int i = 0; i < 3; i++) tft.drawRoundRect(bs[i]->x, bs[i]->y, bs[i]->w, bs[i]->h, 6, tint(GREY));

  int cx = BTN_PREV.x + BTN_PREV.w / 2, cy = BTN_PREV.y + BTN_PREV.h / 2;
  tft.fillRect(cx - 10, cy - 8, 3, 16, c);
  tft.fillTriangle(cx + 8, cy - 8, cx + 8, cy + 8, cx - 6, cy, c);

  cx = BTN_PLAY.x + BTN_PLAY.w / 2; cy = BTN_PLAY.y + BTN_PLAY.h / 2;
  if (np.isPlaying) {
    tft.fillRect(cx - 8, cy - 9, 6, 18, c);
    tft.fillRect(cx + 2, cy - 9, 6, 18, c);
  } else {
    tft.fillTriangle(cx - 6, cy - 9, cx - 6, cy + 9, cx + 9, cy, c);
  }

  cx = BTN_NEXT.x + BTN_NEXT.w / 2; cy = BTN_NEXT.y + BTN_NEXT.h / 2;
  tft.fillRect(cx + 7, cy - 8, 3, 16, c);
  tft.fillTriangle(cx - 8, cy - 8, cx - 8, cy + 8, cx + 6, cy, c);
}

void drawTrackStatus() {
  tft.setTextPadding(100);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(np.isPlaying ? tint(SPOTIFY_GREEN) : tint(TFT_YELLOW), TFT_BLACK);
  tft.drawString(np.isPlaying ? "PLAYING" : "PAUSED", 176, 14, 2);

  char a[12], b[12], line[32];
  fmtMs(np.progressMs, a, sizeof(a));
  fmtMs(np.durationMs, b, sizeof(b));
  tft.setTextPadding(120);
  tft.setTextColor(tint(TFT_WHITE), TFT_BLACK);
  tft.drawString(a, 176, 40, 4);
  snprintf(line, sizeof(line), "of %s", b);
  tft.setTextColor(tint(GREY), TFT_BLACK);
  tft.drawString(line, 176, 72, 2);
  tft.setTextPadding(0);

  int barW = 304;
  int filled = (np.durationMs > 0) ? (int)((float)np.progressMs / np.durationMs * barW) : 0;
  if (filled < 0) filled = 0;
  if (filled > barW) filled = barW;
  tft.fillRect(8, 228, barW, 6, tint(0x2104));
  tft.fillRect(8, 228, filled, 6, tint(SPOTIFY_GREEN));
}

void showWaiting() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextPadding(0);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(tint(SPOTIFY_GREEN), TFT_BLACK);
  tft.drawString("Waiting for playback", 160, 120, 4);
  drawClockIcon();
  shownTitle[0] = 0;
  shownArt[0] = 0;
  shownPlaying = -1;
}

void showSpotifyError(int status) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextPadding(0);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(tint(TFT_RED), TFT_BLACK);
  tft.drawString("Spotify error", 160, 110, 4);
  char buf[24];
  snprintf(buf, sizeof(buf), "code %d", status);
  tft.setTextColor(tint(GREY), TFT_BLACK);
  tft.drawString(buf, 160, 145, 2);
  drawClockIcon();
  shownTitle[0] = 0;
  shownArt[0] = 0;
  shownPlaying = -1;
}

void updateSpotify() {
  int status = spotify.getCurrentlyPlaying(onCurrentlyPlaying, SPOTIFY_MARKET);
  lastTick = millis();
  Serial.printf("Spotify status %d, free heap %u, largest block %u\n",
                status, ESP.getFreeHeap(), ESP.getMaxAllocHeap());

  if (status == 200) {
    if (spotifyFull || spState != 1) {
      tft.fillScreen(TFT_BLACK);
      drawClockIcon();
      shownTitle[0] = 0;
      shownArt[0] = 0;
      shownPlaying = -1;
      spotifyFull = false;
    }
    spState = 1;
    if (strcmp(np.artUrl, shownArt) != 0) {
      drawArt();
      strlcpy(shownArt, np.artUrl, sizeof(shownArt));
    }
    if (strcmp(np.title, shownTitle) != 0) {
      drawTrackText();
      strlcpy(shownTitle, np.title, sizeof(shownTitle));
    }
    if (shownPlaying != (int)np.isPlaying) {
      drawButtons();
      shownPlaying = np.isPlaying;
    }
    drawTrackStatus();

    int st = np.isPlaying ? 1 : 0;
    if (st != sentState || strcmp(np.title, sentTitle) != 0) {
      sendToR4(np.isPlaying, np.title, np.artist);
      sentState = st;
      strlcpy(sentTitle, np.title, sizeof(sentTitle));
    }
  } else if (status == 204) {
    if (spState != 2 || spotifyFull) {
      showWaiting();
      spotifyFull = false;
    }
    spState = 2;
    if (sentState != 0) {
      sendToR4(false, "", "");
      sentState = 0;
      sentTitle[0] = 0;
    }
  } else {
    if (spState != 0 || spotifyFull) {
      showSpotifyError(status);
      spotifyFull = false;
    }
    spState = 0;
  }
}

void tickProgress() {
  if (spState != 1 || millis() - lastTick < 1000) return;
  unsigned long dt = millis() - lastTick;
  lastTick = millis();
  if (np.isPlaying) {
    np.progressMs += dt;
    if (np.progressMs > np.durationMs) np.progressMs = np.durationMs;
  }
  drawTrackStatus();
}


void switchPage() {
  page = (page == PAGE_CLOCK) ? PAGE_SPOTIFY : PAGE_CLOCK;
  tft.fillScreen(TFT_BLACK);
  if (page == PAGE_CLOCK) {
    updateClockPage(true);
  } else {
    spotifyFull = true;
    nextSpotify = 0;
  }
}

void cycleFilter() {
  filterMode = (filterMode + 1) % N_FILTERS;
  if (page == PAGE_CLOCK) {
    updateClockPage(true);
  } else {
    spotifyFull = true;
    nextSpotify = 0;
  }
}

void handleSpotifyTap(int x, int y) {
  if (x >= 266 && y <= 40) {
    switchPage();
    return;
  }
  if (spState != 1) return;

  if (inBtn(BTN_PLAY.x, BTN_PLAY.y, BTN_PLAY.w, BTN_PLAY.h, x, y)) {
    bool ok = np.isPlaying ? spotify.pause() : spotify.play();
    if (ok) {
      np.isPlaying = !np.isPlaying;
      drawButtons();
      shownPlaying = np.isPlaying;
      drawTrackStatus();
    }
    nextSpotify = millis() + 800;
  } else if (inBtn(BTN_NEXT.x, BTN_NEXT.y, BTN_NEXT.w, BTN_NEXT.h, x, y)) {
    spotify.nextTrack();
    nextSpotify = millis() + 800;
  } else if (inBtn(BTN_PREV.x, BTN_PREV.y, BTN_PREV.w, BTN_PREV.h, x, y)) {
    spotify.previousTrack();
    nextSpotify = millis() + 800;
  }
}

void checkTouch() {
  bool t = ts.tirqTouched() && ts.touched();
  if (t && !wasTouched && millis() - lastTap > 300) {
    lastTap = millis();
    TS_Point p = ts.getPoint();
    int x = constrain(map(p.x, TS_MINX, TS_MAXX, 0, 320), 0, 319);
    int y = constrain(map(p.y, TS_MINY, TS_MAXY, 0, 240), 0, 239);
    if (page == PAGE_CLOCK) switchPage();
    else handleSpotifyTap(x, y);
  }
  wasTouched = t;
}


void connectWiFi() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(300);

  // status: 1 = network not found, 4 = wrong password, 6 = disconnected, 3 = connected
  for (int attempt = 1; attempt <= 3 && WiFi.status() != WL_CONNECTED; attempt++) {
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) {
      delay(500);
      Serial.printf("WiFi attempt %d, status %d\n", attempt, WiFi.status());
    }
  }
  if (WiFi.status() != WL_CONNECTED) {
    showMessage("WiFi failed", "Check name, password, 2.4 GHz");
    delay(5000);
    ESP.restart();
  }
  WiFi.setSleep(false);
  Serial.print("Connected, IP: ");
  Serial.println(WiFi.localIP());
}


void setup() {
  Serial.begin(115200);
  Serial2.begin(115200, SERIAL_8N1, R4_RX_PIN, R4_TX_PIN);

  backlightInit();

  tft.init();
  tft.invertDisplay(true);      // your panel shows correct colours with inversion ON
  tft.setRotation(3);
  tft.fillScreen(TFT_BLACK);

  touchSPI.begin(TOUCH_CLK, TOUCH_MISO, TOUCH_MOSI, TOUCH_CS);
  ts.begin(touchSPI);
  ts.setRotation(3);

  TJpgDec.setSwapBytes(true);
  TJpgDec.setCallback(tftOutput);

  showMessage("Connecting to Wi-Fi...", "");
  connectWiFi();

  configTzTime(TIMEZONE, "pool.ntp.org", "time.google.com");
  struct tm t;
  for (int i = 0; i < 20 && !getLocalTime(&t, 500); i++) {}

  
  spotifyClient.setInsecure();

  showMessage("Connecting to Spotify...", "");
  if (!spotify.refreshAccessToken()) {
    Serial.println("Failed to get Spotify access token");
  } else {
    Serial.println("Spotify access token OK");
  }

  spotifyFull = true;
  nextSpotify = 0;
  tft.fillScreen(TFT_BLACK);
}
void sendTimeToR4() {
  static unsigned long last = 0;
  time_t n = time(nullptr);
  if (millis() - last < 1000 || n < 1600000000) return;
  last = millis();
  struct tm t;
  localtime_r(&n, &t);
  Serial2.printf("T,%d,%d\n", t.tm_hour, t.tm_min);
}

void loop() {
  readR4();
  checkTouch();
  static unsigned long lastT = 0;
  if (millis() - lastT >= 1000) {
    lastT = millis();
    time_t n = time(nullptr);
    if (n > 1600000000) {
      struct tm t;
      localtime_r(&n, &t);
      Serial2.printf("T,%d,%d,%d\n", t.tm_hour, t.tm_min, t.tm_sec);
    }
  }

  if (page == PAGE_CLOCK) {
    updateClockPage(false);
  } else {
    if (millis() > nextSpotify) {
      nextSpotify = millis() + SPOTIFY_POLL_MS;
      updateSpotify();
    }
    tickProgress();
  }
}
