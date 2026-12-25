// ==============================================================================
// Screens.ino - Every OLED screen (128x64 SH1106 layout)
// ==============================================================================
// All screens share one layout:
//   rows  0-10  header bar (white bar, black text): title on the left, info on the right
//   rows 12-52  main area (big value or a list)
//   rows 54-63  footer: a short hint in small text
// Sending a full frame over I2C takes about 25 ms, so status screens only
// redraw when something on them actually changes.

// Text wider than 21 characters does not fit in the small font.

static char lastStatusKey[80] = "";

// Forget what is on screen, so the next showStatus() always redraws
void screenInvalidate() {
  lastStatusKey[0] = 0;
}

// White header bar with black text
static void drawHeader(const char* left, const char* right) {
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.setDrawColor(1);
  u8g2.drawBox(0, 0, 128, 11);
  u8g2.setDrawColor(0);
  u8g2.drawStr(2, 9, left);
  if (right && right[0]) u8g2.drawStr(126 - u8g2.getStrWidth(right), 9, right);
  u8g2.setDrawColor(1);
}

// Small text centered across the screen (font must already be set)
static void drawCentered(const char* text, int baseline) {
  u8g2.drawStr((128 - u8g2.getStrWidth(text)) / 2, baseline, text);
}

// Text as big as fits: large font, then medium, then small
static void drawBigCentered(const char* text, int baseline) {
  u8g2.setFont(u8g2_font_logisoso22_tf);
  if (u8g2.getStrWidth(text) > 126) u8g2.setFont(u8g2_font_helvB12_tf);
  if (u8g2.getStrWidth(text) > 126) u8g2.setFont(u8g2_font_6x10_tf);
  drawCentered(text, baseline);
}

// General status screen: header, one big line, footer hint.
// Pass "" for any part you do not want.
void showStatus(const char* header, const char* right, const char* big, const char* footer) {
  char key[80];
  snprintf(key, sizeof(key), "%s|%s|%s|%s", header, right, big, footer);
  if (strcmp(key, lastStatusKey) == 0) return;   // nothing changed, skip the I2C transfer
  strcpy(lastStatusKey, key);

  u8g2.clearBuffer();
  u8g2.setFontMode(1);
  if (header[0]) drawHeader(header, right);
  drawBigCentered(big, header[0] ? 41 : 38);
  if (footer[0]) {
    u8g2.setFont(u8g2_font_6x10_tf);
    drawCentered(footer, 62);
  }
  u8g2.sendBuffer();
}

// Turns a setting value into display text.
// longForm = true for the edit screen, false for the short list column.
void formatSettingValue(int kind, int value, char* buf, size_t len, bool longForm) {
  switch (kind) {
    case KIND_PERCENT:   snprintf(buf, len, "%d%%", value); break;
    case KIND_TRIM:      snprintf(buf, len, value ? "%+d" : "%d", value); break;
    case KIND_DEGREES:   snprintf(buf, len, "%d\xb0", value); break;   // degree sign
    case KIND_SECONDS:   snprintf(buf, len, "%d s", value); break;
    case KIND_DIRECTION: snprintf(buf, len, "%s", !value ? "Normal" : longForm ? "Reversed" : "Rev"); break;
    case KIND_YES_NO:    snprintf(buf, len, "%s", value ? "Yes" : "No"); break;
    case KIND_ACTION:    snprintf(buf, len, ">"); break;
    case KIND_TUNE:
      if (value == 0)     snprintf(buf, len, "Off");
      else if (!longForm) snprintf(buf, len, "#%d", value);
      else {                                  // tune name = text before the ':'
        int nameLength = strchr(songs2[value], ':') - songs2[value];
        snprintf(buf, len, "%.*s", nameLength, songs2[value]);
      }
      break;
    default:             snprintf(buf, len, "%d", value);
  }
}

// Four bars for the signal strength, drawn in the header (black on white)
static int signalBars(int dbm) {
  if (dbm > -60) return 4;
  if (dbm > -70) return 3;
  if (dbm > -80) return 2;
  return 1;
}

static void drawSignal(int bars) {
  u8g2.setDrawColor(0);
  for (int i = 0; i < 4; i++) {
    int height = i < bars ? 2 + i * 2 : 1;    // a missing bar is just a dot
    u8g2.drawBox(110 + i * 4, 9 - height, 3, height);
  }
  u8g2.setDrawColor(1);
}

// Battery level for one LiPo cell, 0-4 blocks
static int batteryBlocks(int mv) {
  if (mv > 3950) return 4;
  if (mv > 3800) return 3;
  if (mv > 3700) return 2;
  if (mv > 3600) return 1;
  return 0;
}

// The driving screen: signal strength, car battery and channel.
// batteryLow is the car's battery, remoteLow is our own.
void drawDriving(const char* channelText, int batteryMv, bool batteryLow, bool remoteLow, int signalDbm) {
  int bars = signalBars(signalDbm);
  int tenths = (batteryMv + 50) / 100;                 // 3.9 V: more digits only flicker

  char signalText[12];                                 // -40 is strong, -90 is weak
  snprintf(signalText, sizeof(signalText), "%ddBm", constrain(signalDbm, -99, 0));

  static unsigned long lastDraw = 0;
  char key[48], bodyKey[32];                           // the body is everything below the header
  snprintf(bodyKey, sizeof(bodyKey), "drive|%s|%d|%d|%d|%d|", channelText, tenths, batteryLow, remoteLow, driveFlip);
  snprintf(key, sizeof(key), "%s%s", bodyKey, signalText);
  if (strcmp(key, lastStatusKey) == 0) return;
  bool wasDriving = strncmp(lastStatusKey, "drive|", 6) == 0;
  if (wasDriving && millis() - lastDraw < 1000) return;  // each redraw delays a packet, so not too often
  lastDraw = millis();
  bool sameBody = strncmp(lastStatusKey, bodyKey, strlen(bodyKey)) == 0;
  strcpy(lastStatusKey, key);

  u8g2.clearBuffer();
  u8g2.setFontMode(1);
  drawHeader(batteryLow || remoteLow ? "LOW BATTERY" : driveFlip == 1 ? "FLIPPED  L/R" : driveFlip == 2 ? "FLIPPED  F/B" : "CONNECTED", "");
  drawSignal(bars);
  u8g2.setDrawColor(0);
  u8g2.drawStr(106 - u8g2.getStrWidth(signalText), 9, signalText);
  u8g2.setDrawColor(1);

  // Battery symbol
  const int X = 4, Y = 20;
  u8g2.drawRFrame(X, Y, 41, 22, 3);
  u8g2.drawBox(X + 41, Y + 7, 3, 8);
  int blocks = batteryBlocks(batteryMv);
  for (int i = 0; i < blocks; i++) u8g2.drawBox(X + 4 + i * 9, Y + 4, 7, 14);
  if (batteryLow) {
    u8g2.setFont(u8g2_font_helvB12_tf);
    u8g2.drawStr(X + 18, Y + 17, "!");
  }

  char volts[12];
  if (batteryMv > 0) snprintf(volts, sizeof(volts), "%d.%d V", tenths / 10, tenths % 10);
  else               snprintf(volts, sizeof(volts), "-.- V");   // no reading yet
  u8g2.setFont(u8g2_font_logisoso22_tf);
  u8g2.drawStr(56, 42, volts);

  char footer[24];
  if (remoteLow) snprintf(footer, sizeof(footer), "Charge %sremote", batteryLow ? "car + " : "the ");
  else           snprintf(footer, sizeof(footer), "%s  %s", batteryLow ? "Charge the car" : "Car battery", channelText);
  u8g2.setFont(u8g2_font_6x10_tf);
  drawCentered(footer, 62);
  if (sameBody) u8g2.updateDisplayArea(0, 0, 16, 2);   // only the header changed: 6 ms instead of 25
  else          u8g2.sendBuffer();
}

// Page number for the header, such as "3/19"
static void pageText(int row, char* buf, size_t len) {
  snprintf(buf, len, "%d/%d", row + 1, MENU_ITEMS);
}

// Settings list: 4 rows visible, the selected row is highlighted
void drawMenuList(int current) {
  const int ROWS = 4;
  static int top = 0;                         // first row shown on screen
  if (current < top) top = current;
  if (current >= top + ROWS) top = current - ROWS + 1;

  char page[16];
  pageText(current, page, sizeof(page));

  u8g2.clearBuffer();
  u8g2.setFontMode(1);
  drawHeader("SETTINGS", page);
  u8g2.setFont(u8g2_font_6x10_tf);

  for (int r = 0; r < ROWS && top + r < MENU_ITEMS; r++) {
    const Setting &s = settingsTable[top + r];
    int y = 12 + r * 13;                      // row top
    if (top + r == current) {
      u8g2.drawRBox(0, y, 128, 13, 2);
      u8g2.setDrawColor(0);
    }
    char val[16];
    formatSettingValue(s.kind, currentSettings[s.id], val, sizeof(val), false);
    u8g2.drawStr(3, y + 10, s.label);
    u8g2.drawStr(125 - u8g2.getStrWidth(val), y + 10, val);
    u8g2.setDrawColor(1);
  }
  u8g2.sendBuffer();
  screenInvalidate();
}

// Edit screen: setting name, big value, range bar, hint
void drawEdit(int row, int value) {
  const Setting &s = settingsTable[row];
  char val[22];
  formatSettingValue(s.kind, value, val, sizeof(val), true);
  const char* hint = "UP/DN change " BTN_OK "=save";

  switch (s.id) {
    case SET_PAIR_CAR:      strcpy(val, "Pair now?"); hint = BTN_OK "=yes " BTN_BACK "=cancel";   break;
    case SET_DEFAULTS:      strcpy(val, "Reset?");    hint = BTN_OK "=reset " BTN_BACK "=cancel"; break;
    case SET_TEST_TRIM:     hint = BTN_OK "=save + run test";                             break;
    case SET_POWER_ON_TUNE: hint = BTN_OK "=save " BTN_PLAY "=play";                             break;
    default: break;
  }

  u8g2.clearBuffer();
  u8g2.setFontMode(1);
  drawHeader(s.label, s.kind == KIND_ACTION ? "" : "EDIT");
  drawBigCentered(val, 39);

  // Range bar, with a mark above it at the factory default
  int span = s.max - s.min;
  if (span > 1 && s.kind != KIND_TUNE) {
    u8g2.drawFrame(0, 45, 128, 6);
    u8g2.drawBox(2, 47, (value - s.min) * 124 / span, 2);
    u8g2.drawBox(1 + (s.factory - s.min) * 124 / span, 42, 2, 3);
  }

  u8g2.setFont(u8g2_font_6x10_tf);
  drawCentered(hint, 62);
  u8g2.sendBuffer();
  screenInvalidate();
}

// Help page: setting name in the header, up to 4 word-wrapped lines below
void drawHelp(int row) {
  char page[16];
  pageText(row, page, sizeof(page));

  u8g2.clearBuffer();
  u8g2.setFontMode(1);
  drawHeader(settingsTable[row].label, page);
  u8g2.setFont(u8g2_font_6x10_tf);

  const int MAX_CHARS = 21;                   // characters per line in this font
  const char* p = settingsTable[row].help;
  char line[MAX_CHARS + 1];
  for (int y = 23; *p && y <= 56; y += 11) {
    int n = strlen(p);
    if (n > MAX_CHARS) {                      // break at the last space that fits
      n = MAX_CHARS;
      while (n > 0 && p[n] != ' ') n--;
      if (n == 0) n = MAX_CHARS;
    }
    memcpy(line, p, n);
    line[n] = 0;
    u8g2.drawStr(0, y, line);
    p += n;
    while (*p == ' ') p++;
  }
  u8g2.sendBuffer();
  screenInvalidate();
}
