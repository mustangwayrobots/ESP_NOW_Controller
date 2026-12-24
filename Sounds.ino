// ==============================================================================
// Sounds.ino - Beeps and startup tunes (buzzer through a MOSFET)
// ==============================================================================
// tone() with a length plays in the background, so beeps never pause the driving.

// Beeps once every periodMs, for as long as you keep calling it
void beepEvery(unsigned long periodMs, int frequency, int lengthMs) {
  static unsigned long lastBeep = 0;
  if (millis() - lastBeep < periodMs) return;
  lastBeep = millis();
  tone(PIEZO_PIN, frequency, lengthMs);
}

void soundConnected() {   // up
  tone(PIEZO_PIN, 1319, 70);
  tone(PIEZO_PIN, 1976, 110);
}

void soundLost() {        // down
  tone(PIEZO_PIN, 988, 90);
  tone(PIEZO_PIN, 659, 160);
}

// ------------------------------------------------------------------------------
// Tunes are RTTTL text: "Name:d=4,o=5,b=160:8c,f,8a.,c6,p"
//   d = default note length (4 = quarter note), o = default octave, b = beats per minute
//   a note is: length (optional), letter or p for pause, #, a dot (half longer), octave
// ------------------------------------------------------------------------------
static int readNumber(const char* &p) {
  int n = 0;
  while (*p >= '0' && *p <= '9') n = n * 10 + (*p++ - '0');
  return n;
}

// Waits while a note plays. Returns true if a button was pushed.
static bool pressedDuring(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    waitingPass();
    if (anyButtonPressed()) return true;
  }
  return false;
}

// Plays a tune from songs2.h. Any button stops it. 0 = no tune.
void playTune(int index) {
  if (index <= 0 || index >= NUM_SONGS) return;

  char name[22];
  formatSettingValue(KIND_TUNE, index, name, sizeof(name), true);
  showStatus("", "", name, "Any button = skip");

  // Semitones of a, b, c, d, e, f, g above C, and the frequencies of octave 4
  static const int semitone[7] = {9, 11, 0, 2, 4, 5, 7};
  static const int octave4[12] = {262, 277, 294, 311, 330, 349, 370, 392, 415, 440, 466, 494};

  const char* p = strchr(songs2[index], ':') + 1;
  int defaultLength = 4, defaultOctave = 6, bpm = 63;
  while (*p && *p != ':') {                  // the "d=4,o=5,b=160" part
    char what = *p;
    p += 2;                                  // skip the letter and '='
    int n = readNumber(p);
    if (what == 'd' && n > 0) defaultLength = n;
    if (what == 'o' && n > 0) defaultOctave = n;
    if (what == 'b' && n > 0) bpm = n;
    if (*p == ',') p++;
  }
  if (*p == ':') p++;

  long wholeNote = 240000L / bpm;            // 4 beats, in ms
  while (*p) {
    int length = readNumber(p);
    long ms = wholeNote / (length ? length : defaultLength);

    char letter = *p++;
    int note = (letter >= 'a' && letter <= 'g') ? semitone[letter - 'a'] : -1;   // -1 = pause
    if (*p == '#') { note++; p++; }
    bool dotted = false;
    if (*p == '.') { dotted = true; p++; }
    int octave = readNumber(p);
    if (octave == 0) octave = defaultOctave;
    if (*p == '.') { dotted = true; p++; }   // some tunes put the dot last
    if (dotted) ms += ms / 2;
    if (*p == ',') p++;

    if (note >= 0) tone(PIEZO_PIN, octave4[note % 12] << (constrain(octave, 4, 7) - 4 + note / 12));
    bool stop = pressedDuring(ms);
    noTone(PIEZO_PIN);
    if (stop) return;
  }
}
