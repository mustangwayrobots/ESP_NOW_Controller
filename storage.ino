// ==============================================================================
// storage.ino - Everything that reads or writes the ESP32's flash (NVS)
// ==============================================================================
// Saved under the name "rc-config":
//   set_0, set_1, ...  the settings. The number is the SettingId in Settings.h.
//   set_ver            which settings upgrade has been done (see upgradeSettings)
//   mac                the paired car's MAC address, as text

const int SETTINGS_VERSION = 3;

static void settingKey(int id, char* key, size_t len) {
  snprintf(key, len, "set_%d", id);
}

// Changes values saved by older firmware, once, so they still mean the same thing
static void upgradeSettings(int savedVersion, bool hadSettings) {
  if (savedVersion < 2) {
    // Rev trim used to work the wrong way round, so flip a value that was tuned with it
    currentSettings[SET_REVERSE_TRIM] = -currentSettings[SET_REVERSE_TRIM];
    // Accel rate's default went from 50% to 90%. Move controllers still on the old default.
    if (currentSettings[SET_ACCEL_RATE] == 50) currentSettings[SET_ACCEL_RATE] = 90;
  }
  if (savedVersion < 3) {
    // Deadzone's default went from 20 to 80, because small stick movements now move the car
    if (currentSettings[SET_DEADZONE] == 20) currentSettings[SET_DEADZONE] = 80;
    // "Normal" now drives the wheels the other way. Flip the saved choices, so a car that
    // already drove the right way still does. A new controller has nothing to flip.
    if (hadSettings) {
      currentSettings[SET_MOTOR_A_DIR] = !currentSettings[SET_MOTOR_A_DIR];
      currentSettings[SET_MOTOR_B_DIR] = !currentSettings[SET_MOTOR_B_DIR];
    }
  }
}

// Load all settings into currentSettings[] (factory default if never saved or out of range)
void loadSettings() {
  preferences.begin("rc-config", false);
  for (const Setting &s : settingsTable) {
    currentSettings[s.id] = s.factory;
    if (s.kind == KIND_ACTION) continue;
    char key[12];
    settingKey(s.id, key, sizeof(key));
    int value = preferences.getInt(key, s.factory);
    if (value >= s.min && value <= s.max) currentSettings[s.id] = value;
  }
  int savedVersion = preferences.getInt("set_ver", 1);
  char dirKey[12];
  settingKey(SET_MOTOR_A_DIR, dirKey, sizeof(dirKey));
  bool hadSettings = preferences.isKey(dirKey);   // false on a brand new controller
  preferences.end();

  if (savedVersion < SETTINGS_VERSION) {
    upgradeSettings(savedVersion, hadSettings);
    saveSettings();
  }
}

// Save currentSettings[] to flash (values that did not change are not rewritten)
void saveSettings() {
  preferences.begin("rc-config", false);
  for (const Setting &s : settingsTable) {
    if (s.kind == KIND_ACTION) continue;
    char key[12];
    settingKey(s.id, key, sizeof(key));
    preferences.putInt(key, currentSettings[s.id]);
  }
  preferences.putInt("set_ver", SETTINGS_VERSION);
  preferences.end();
}

// Read the paired car's MAC into macOut (6 bytes). Returns false if none is saved.
bool readStoredMac(uint8_t* macOut) {
  preferences.begin("rc-config", true); // read-only
  String text = preferences.getString("mac", "");
  preferences.end();
  return sscanf(text.c_str(), "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx",
                &macOut[0], &macOut[1], &macOut[2], &macOut[3], &macOut[4], &macOut[5]) == 6;
}

// Save the paired car's MAC (6 bytes)
void writeStoredMac(const uint8_t* macIn) {
  char text[18];
  snprintf(text, sizeof(text), "%02x:%02x:%02x:%02x:%02x:%02x",
           macIn[0], macIn[1], macIn[2], macIn[3], macIn[4], macIn[5]);
  preferences.begin("rc-config", false);
  preferences.putString("mac", text);
  preferences.end();
}
