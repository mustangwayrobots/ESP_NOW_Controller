/**
 * ==============================================================================
 * Menu.ino - Moving around the settings menu
 * ==============================================================================
 *            LIST                      EDIT                  HELP
 *   MENU     close the menu            back, not saved       back to the list
 *   SELECT   edit or run the item      save                  back to the list
 *   UP/DOWN  move                      change the value      turn pages
 *   STICK    help on this item         play the tune         -
 *
 * On the five-button board (V5): MENU is LEFT, SELECT is OK, and RIGHT does the same as OK.
 * LEFT goes back, RIGHT goes in, UP/DOWN move or change, the left trigger is STICK.
 *
 * What SELECT does for each item is in MenuActions.ino. Drawing is in Screens.ino.
 * "row" is a line of settingsTable[] in Settings.h.
 */
enum MenuScreen { MENU_CLOSED, MENU_LIST, MENU_EDIT, MENU_HELP };
static MenuScreen menuScreen = MENU_CLOSED;
static int menuRow   = 0;    // kept when the menu closes, so it reopens at the same item
static int helpRow   = 0;
static int editValue = 0;

// OK, or RIGHT on the five-button board: go in, choose, save
static bool okPressed() {
#ifdef FIVE_BUTTONS
  return selectButton.pressed || rightButton.pressed;
#else
  return selectButton.pressed;
#endif
}

static void showList() {
  menuScreen = MENU_LIST;
  drawMenuList(menuRow);
}

static void showHelp(int row) {
  menuScreen = MENU_HELP;
  helpRow = row;
  drawHelp(helpRow);
}

static void listInput() {
  if (okPressed()) { selectItem(); return; }
  if (stickButton.pressed)  { showHelp(menuRow); return; }
  int step = readUpDown();
  if (step == 0) return;
  menuRow = (menuRow - step + MENU_ITEMS) % MENU_ITEMS;   // UP = previous item (higher on screen)
  drawMenuList(menuRow);
}

static void editInput() {
  const Setting &s = settingsTable[menuRow];
  if (okPressed()) { saveItem(); return; }
  if (s.kind == KIND_TUNE && stickButton.pressed) {
    playTune(editValue);
    drawEdit(menuRow, editValue);
    return;
  }

  int step = readUpDown();
  if (step == 0 || s.kind == KIND_ACTION) return;
  editValue += step;
  if (heldLong() && s.max - s.min >= 100 && s.kind != KIND_TUNE) {
    while (editValue % FAST_STEP != 0) editValue += step;   // jump to the next multiple of 5
  }
  editValue = constrain(editValue, s.min, s.max);
  drawEdit(menuRow, editValue);
}

static void helpInput() {
  if (okPressed()) { showList(); return; }
  int step = readUpDown();
  if (step != 0) showHelp((helpRow - step + MENU_ITEMS) % MENU_ITEMS);
}

// Back to the driving screen, nothing is saved
void closeMenu() {
  menuScreen = MENU_CLOSED;
  screenInvalidate();
}

// Runs the menu for one pass. Returns true while it is open.
bool ActiveMenu() {
  if (menuButton.pressed) {
    if (menuScreen == MENU_LIST) {
      menuScreen = MENU_CLOSED;
      screenInvalidate();          // the driving screen redraws on the next pass
    } else {
      if (menuScreen == MENU_CLOSED) ignoreHeldUpDown();   // UP may still be held for the weapon
      showList();                  // open the menu, or go back without saving
    }
    return menuScreen != MENU_CLOSED;
  }

  switch (menuScreen) {
    case MENU_LIST: listInput(); break;
    case MENU_EDIT: editInput(); break;
    case MENU_HELP: helpInput(); break;
    default: break;
  }
  return menuScreen != MENU_CLOSED;
}
