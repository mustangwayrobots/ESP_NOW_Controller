/**
 * ==============================================================================
 * MenuActions.ino - What SELECT does for each menu item
 * ==============================================================================
 */

// SELECT on the list: start editing, or run the item right away
void selectItem() {
  const Setting &s = settingsTable[menuRow];

  if (s.id == SET_INFO_HELP) { showHelp(0); return; }
  if (s.id == SET_CALIBRATE) { calibrateStick(); showList(); return; }
  if (s.id == SET_REFEREE)   { runReferee(); showList(); return; }
  if (s.id == SET_RECORD_RUN || s.id == SET_PLAY_RUN) {
    if (startRun(s.id == SET_RECORD_RUN)) closeMenu();      // else a message was shown: stay in the menu
    else showList();
    return;
  }

  menuScreen = MENU_EDIT;                  // "Pair a car" and "Factory reset" ask first
  editValue  = currentSettings[s.id];
  drawEdit(menuRow, editValue);
}

// Everything back to the factory values, except the stick calibration
static void factoryReset() {
  for (const Setting &s : settingsTable) {
    if (s.kind != KIND_HIDDEN) currentSettings[s.id] = s.factory;
  }
}

// SELECT on the edit screen: save, then do what the item is for
void saveItem() {
  const Setting &s = settingsTable[menuRow];

  if (s.id == SET_PAIR_CAR) restartIntoPairing();
  if (s.id == SET_DEFAULTS) factoryReset();
  else                      currentSettings[s.id] = editValue;
  saveSettings();

  if (s.id == SET_TEST_TRIM) {
    runTrimTest();
  } else if (s.id == SET_DEFAULTS) {
    showStatus("SETTINGS", "", "Reset done", "Pairing is kept");
    waitStopped(1200);
  } else {
    showStatus(s.label, "", "Saved", "");
    waitStopped(500);
  }
  showList();
}
