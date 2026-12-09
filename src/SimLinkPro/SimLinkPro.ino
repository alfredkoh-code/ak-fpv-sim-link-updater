// =====================================================
// AK SIMLINK PRO - PROTOTYPE PIN MAP
// Board: ESP32-S3 N16R8
//
// DAMAGED / DO NOT USE:
// GPIO7  = damaged ENTER pin
// GPIO18 = damaged / unreliable
//
// CURRENT WORKING PINS:
// GPIO4  = ELRS CRSF RX
// GPIO13 = Crossfire CRSF RX
// GPIO5  = ELRS power MOSFET
// GPIO15 = Crossfire power MOSFET
// GPIO16 = FrSky power MOSFET
// GPIO17 = Crossfire bind MOSFET
// GPIO14 = FrSky bind MOSFET
// GPIO6  = BACK button
// GPIO46 = ENTER button
// GPIO8  = NEXT button
// =====================================================

// REMARK: crossfire rx must use failsafe cut off

/*
 * AK FPV SIMLINK - FULL 16CH FIXED VERSION
 * CH1-4  = AXES (INVERTED)
 * CH5-16 = SWITCHES (TRUE DIGITAL)
 * LQ LED 60–100
 * BIND BUTTON PURPLE HOLD
 * JOY.CPL NAME FIXED
 */

// NOTE:
// Crossfire disconnect detection requires radio failsafe.
// Set CH16 normal = HIGH, failsafe = LOW.
// Firmware uses CH16 to detect radio ON/OFF.


#include <HardwareSerial.h>
#include "USB.h"
#include "USBHIDGamepad.h"
#include <Adafruit_NeoPixel.h>
#include <math.h>
#include <Arduino_GFX_Library.h>

// =====================================================
// AK SIMLINK LOGO BITMAP
// =====================================================
#include "ak_simlink_logo.h"

// =====================================================
// ESP32 FLASH STORAGE
// Used to save brightness after reboot.
// =====================================================
#include <Preferences.h>

// =====================================================
// AK SIMLINK PRO - DEVICE INFORMATION
// Change FW_VERSION here only.
// All screens will automatically use this same version.
// =====================================================
#define DEVICE_NAME "AK SimLink Pro"
// =====================================================
// //des FIRMWARE VERSION
// v2.2.0 introduces:
// - Switch Channel Wizard
// - Logical simulator switch mapping
// - Three mapping profiles
// - Automatic channel swapping
// - Skip unsupported or unused switch functions
// =====================================================
#define FW_VERSION "2.2.3"
#define HARDWARE_MODEL "ESP32-S3 N16R8"




#define TFT_SCK 36
#define TFT_MOSI 35
#define TFT_CS 10
#define TFT_DC 11
#define TFT_RST 12
#define TFT_BL 9

// =====================================================
// BOOT SCREEN BACKLIGHT PWM
// Used for smooth fade-in during startup
// =====================================================
#define TFT_BL_PWM_CHANNEL 0
#define TFT_BL_PWM_FREQ 5000
#define TFT_BL_PWM_RESOLUTION 8

// =====================================================
// SCREEN BRIGHTNESS SETTING
// 0-255 PWM value for TFT backlight.
// =====================================================
int screenBrightness = 200;
const int BRIGHTNESS_STEP = 5;
const int BRIGHTNESS_MIN = 25;
const int BRIGHTNESS_MAX = 255;

// =====================================================
// SCREEN SLEEP BRIGHTNESS
// PWM level while display is sleeping.
// 0 = completely off
// 13 = about 5% brightness
// =====================================================
const int SCREEN_SLEEP_BRIGHTNESS = 5;

// =====================================================
// RECEIVER PROTOCOL ENGINE
// Controls which receiver protocol is selected.
//
// 0 = ELRS
// 1 = Crossfire
// 2 = FrSky
//
// activeProtocol is the saved active receiver protocol.
// protocolMenuIndex is the temporary menu selection.
// =====================================================
enum ReceiverProtocol {
  RX_PROTOCOL_ELRS,
  RX_PROTOCOL_CROSSFIRE,
  RX_PROTOCOL_FRSKY
};

const char *protocolNames[] = {
  "ELRS",
  "Crossfire",
  "FrSky"
};

const int PROTOCOL_COUNT = 3;

int activeProtocol = RX_PROTOCOL_ELRS;
int protocolMenuIndex = RX_PROTOCOL_ELRS;

// =====================================================
// //des SWITCH CHANNEL WIZARD - CORE DEFINITIONS
//
// AK SimLink no longer needs to expose physical radio
// channels directly as USB buttons.
//
// Instead:
//
// Physical RX channel
//        ↓
// Logical simulator function
//        ↓
// Fixed USB HID button
//
// Example:
//
// ELRS Arm may be CH5.
// Crossfire Arm may be CH8.
// FrSky Arm may be CH7.
//
// All three are converted into USB Button 1.
//
// This keeps simulator controls consistent when changing
// receiver protocols.
// =====================================================


// =====================================================
// //des NUMBER OF SWITCH MAPPING PROFILES
//
// Each profile stores an independent mapping for:
//
// - ELRS
// - Crossfire
// - FrSky
//
// Initial version provides three profiles.
// =====================================================
const uint8_t SWITCH_PROFILE_COUNT = 3;


// =====================================================
// //des LOGICAL SIMULATOR SWITCH FUNCTIONS
//
// The enum order is also the USB HID button order.
//
// SWITCH_FUNCTION_ARM:
// USB Button 1.
//
// SWITCH_FUNCTION_RESET:
// USB Button 2.
//
// Additional functions continue from Button 3 onward.
// =====================================================
enum SwitchFunction {
  SWITCH_FUNCTION_ARM = 0,
  SWITCH_FUNCTION_RESET,
  SWITCH_FUNCTION_TURTLE,
  SWITCH_FUNCTION_BEEPER,
  SWITCH_FUNCTION_FLIGHT_MODE,
  SWITCH_FUNCTION_CAMERA,
  SWITCH_FUNCTION_7,
  SWITCH_FUNCTION_8,
  SWITCH_FUNCTION_9,
  SWITCH_FUNCTION_10,
  SWITCH_FUNCTION_11,
  SWITCH_FUNCTION_12,

  SWITCH_FUNCTION_COUNT
};


// =====================================================
// //des SWITCH FUNCTION NAMES
//
// These labels are displayed during the wizard.
//
// Keep the label short because the TFT is only 240 pixels
// wide.
// =====================================================
const char *switchFunctionNames[SWITCH_FUNCTION_COUNT] = {
  "Arm",
  "Reset",
  "Turtle Mode",
  "Beeper",
  "Flight Mode",
  "Camera",
  "Function 7",
  "Function 8",
  "Function 9",
  "Function 10",
  "Function 11",
  "Function 12"
};


// =====================================================
// //des CHANNEL ASSIGNMENT CONSTANTS
//
// Radio channels are stored internally as zero-based
// indexes:
//
// 4  = Radio CH5
// 5  = Radio CH6
// ...
// 15 = Radio CH16
//
// SWITCH_CHANNEL_SKIPPED means the user deliberately
// skipped this logical switch.
//
// No USB button will be generated for a skipped function.
// =====================================================
const int8_t SWITCH_CHANNEL_SKIPPED = -1;

const int8_t SWITCH_CHANNEL_FIRST = 4;  // Radio CH5
const int8_t SWITCH_CHANNEL_LAST = 15;  // Radio CH16


// =====================================================
// //des SWITCH PROFILE NAMES
//
// These can later be upgraded to custom names stored in
// Preferences.
//
// For v2.2.0 they use fixed names.
// =====================================================
const char *switchProfileNames[SWITCH_PROFILE_COUNT] = {
  "Profile 1",
  "Profile 2",
  "Profile 3"
};


// =====================================================
// //des ACTIVE SWITCH PROFILE
//
// Zero-based:
//
// 0 = Profile 1
// 1 = Profile 2
// 2 = Profile 3
// =====================================================
uint8_t activeSwitchProfile = 0;


// =====================================================
// //des COMPLETE SWITCH MAPPING TABLE
//
// Dimensions:
//
// [profile][protocol][logical function]
//
// Stored value:
//
// 4  = physical CH5
// 5  = physical CH6
// ...
// 15 = physical CH16
// -1 = skipped / disabled
//
// Example:
//
// switchChannelMap[0][RX_PROTOCOL_ELRS]
//                 [SWITCH_FUNCTION_ARM] = 4;
//
// Means:
//
// Profile 1
// ELRS
// Arm
// Physical CH5
// USB Button 1
// =====================================================
int8_t switchChannelMap
  [SWITCH_PROFILE_COUNT]
  [PROTOCOL_COUNT]
  [SWITCH_FUNCTION_COUNT];


// =====================================================
// //des DEFAULT SWITCH MAPPING
//
// Default behaviour matches the old firmware:
//
// CH5  -> USB Button 1
// CH6  -> USB Button 2
// ...
// CH16 -> USB Button 12
//
// This ensures existing users keep working normally
// before they run the wizard.
// =====================================================
void loadDefaultSwitchMappings() {

  for (uint8_t profile = 0;
       profile < SWITCH_PROFILE_COUNT;
       profile++) {

    for (uint8_t protocol = 0;
         protocol < PROTOCOL_COUNT;
         protocol++) {

      for (uint8_t function = 0;
           function < SWITCH_FUNCTION_COUNT;
           function++) {

        switchChannelMap[profile][protocol][function] =
          SWITCH_CHANNEL_FIRST + function;
      }
    }
  }
}

// =====================================================
// //des SWITCH CHANNEL WIZARD RUNTIME STATE
// =====================================================


// Wizard is currently active.
bool switchWizardActive = false;


// Logical function currently being configured.
//
// 0 = Arm
// 1 = Reset
// 2 = Turtle Mode
// etc.
// =====================================================
uint8_t switchWizardFunction = SWITCH_FUNCTION_ARM;


// Protocol being configured.
//
// The wizard uses the currently active receiver protocol.
// A separate variable is kept so the protocol cannot
// unexpectedly change halfway through setup.
// =====================================================
uint8_t switchWizardProtocol = RX_PROTOCOL_ELRS;


// Profile being configured.
uint8_t switchWizardProfile = 0;


// Candidate physical channel detected from radio movement.
//
// -1 means no channel has been detected yet.
// =====================================================
int8_t switchWizardDetectedChannel = SWITCH_CHANNEL_SKIPPED;


// Stores the channel values at the beginning of each
// wizard step.
//
// The firmware compares live values against this baseline
// to detect which radio switch was moved.
// =====================================================
uint16_t switchWizardBaseline[16] = { 0 };


// Time the current wizard item began.
unsigned long switchWizardStepStartTime = 0;


// Channel movement threshold.
//
// CRSF/SBUS channels normally range approximately:
//
// 172  = low
// 992  = centre
// 1811 = high
//
// A difference of 350 is large enough to identify a real
// switch movement while ignoring normal signal noise.
// =====================================================
const uint16_t SWITCH_WIZARD_MOVEMENT_THRESHOLD = 350;

// =====================================================
// //des SWITCH DETECTION STABILITY FILTER
//
// A physical switch normally moves quickly and then
// remains at one stable channel value.
//
// Gyro or analog channels may continue drifting while the
// user is holding or moving the transmitter.
//
// A candidate channel must therefore remain within the
// allowed variation for this period before it is accepted.
// =====================================================
const unsigned long SWITCH_DETECTION_STABLE_TIME_MS = 180;


// Maximum movement allowed while the candidate is being
// checked for stability.
//
// CRSF/SBUS noise should normally remain well below this.
//
// Increase slightly if real switches fail to confirm.
// Decrease if gyro channels are still falsely detected.
// =====================================================
const uint16_t SWITCH_DETECTION_STABLE_TOLERANCE = 45;

// =====================================================
// //des WIZARD CHANNEL SETTLING TIME
//
// After moving to a new wizard item, ignore channel
// movement briefly.
//
// This gives the user time to release ENTER and prevents
// the previous switch returning to position from being
// detected as the next function.
// =====================================================
const unsigned long SWITCH_WIZARD_SETTLE_TIME_MS = 500;

// Prevent the same movement from being repeatedly detected.
bool switchWizardMovementLatched = false;

// =====================================================
// //des FULL WIZARD STABLE CANDIDATE STATE
// =====================================================

// Physical channel currently being checked.
int8_t switchWizardCandidateChannel =
  SWITCH_CHANNEL_SKIPPED;


// Value recorded when this candidate began stabilizing.
uint16_t switchWizardCandidateValue = 0;


// Time the candidate began remaining stable.
unsigned long switchWizardCandidateStartTime = 0;

// =====================================================
// //des PREVIOUSLY CONFIRMED WIZARD CHANNEL
//
// Prevents the previous radio switch returning to its
// original position from immediately being detected as
// the next logical function.
//
// The previous channel is temporarily ignored at the
// beginning of the following wizard step.
// =====================================================
int8_t switchWizardPreviousChannel =
  SWITCH_CHANNEL_SKIPPED;


// Duration that the previous channel is ignored after
// advancing to the next wizard item.
// =====================================================
const unsigned long
  SWITCH_WIZARD_PREVIOUS_CHANNEL_IGNORE_MS = 1200;

// =====================================================
// //des AUTO SELECT RADIO MODE SETTING
//
// false = Manual protocol selection.
// true  = Automatically search ELRS, Crossfire and FrSky.
//
// This setting is stored in Preferences.
// The automatic search engine will use this value later.
// =====================================================
bool autoSelectRadioMode = false;

// =====================================================
// //des AUTO PROTOCOL SEARCH ENGINE
//
// AUTO_SEARCH_IDLE:
// Auto search is not currently running.
//
// AUTO_SEARCH_SCANNING:
// All receivers are powered and the firmware rotates
// between ELRS, Crossfire and FrSky.
//
// AUTO_SEARCH_LOCKED:
// A valid receiver has been detected and selected.
// Only the winning receiver remains powered.
// =====================================================
enum AutoSearchState {
  AUTO_SEARCH_IDLE,
  AUTO_SEARCH_SCANNING,
  AUTO_SEARCH_LOCKED
};

AutoSearchState autoSearchState = AUTO_SEARCH_IDLE;

// Protocol currently being tested during auto search.
int autoSearchProtocol = RX_PROTOCOL_ELRS;

// Time the current protocol scan started.
unsigned long autoSearchProtocolStartTime = 0;

// How long each protocol is tested before moving on.
const unsigned long AUTO_SEARCH_PROTOCOL_TIME_MS = 1200;

// How long the selected receiver must remain disconnected
// before Auto Mode starts searching again.
const unsigned long AUTO_SEARCH_DISCONNECT_TIME_MS = 5000;

// Time the locked receiver first became disconnected.
unsigned long autoSearchDisconnectStartTime = 0;

// Prevents an old connection result from immediately
// being accepted after changing the UART input.
unsigned long autoSearchIgnoreUntil = 0;

// =====================================================
// //des AUTO SEARCH ELRS PERIODIC REBOOT
//
// ExpressLRS receivers may enter Wi-Fi mode after being
// disconnected from a transmitter for approximately
// one minute.
//
// While Auto Search is still scanning, AK SimLink will
// power-cycle only the ELRS receiver every 50 seconds.
// This prevents the receiver from entering Wi-Fi mode.
//
// This feature runs only while AUTO_SEARCH_SCANNING.
// It stops immediately after a protocol is locked.
// =====================================================

// Reboot ELRS after this much continuous Auto Search time.
const unsigned long AUTO_SEARCH_ELRS_REBOOT_INTERVAL_MS = 50000;

// Keep ELRS power off for this duration during reboot.
const unsigned long AUTO_SEARCH_ELRS_POWER_OFF_MS = 500;

// Time of the previous ELRS reboot or Auto Search start.
unsigned long autoSearchElrsRebootTimer = 0;

// Time when ELRS power was switched off.
unsigned long autoSearchElrsPowerOffTime = 0;

// True while ELRS is temporarily powered off.
bool autoSearchElrsRebootActive = false;

// Short settling time after switching UART/protocol.
const unsigned long AUTO_SEARCH_SETTLE_TIME_MS = 250;

// =====================================================
// GET ACTIVE PROTOCOL NAME
// Safely returns the selected receiver protocol name.
// If activeProtocol is invalid, returns "Unknown".
// =====================================================
const char *getActiveProtocolName() {
  if (activeProtocol < 0 || activeProtocol >= PROTOCOL_COUNT) {
    return "Unknown";
  }

  return protocolNames[activeProtocol];
}

// =====================================================
// SCREEN TIMEOUT SETTINGS
// Controls automatic display sleep.
//
// timeoutIndex selects the timeout option.
// lastUserActivity stores the last button press.
// screenSleeping tells whether the display is asleep.
// =====================================================

// Timeout choices (seconds)
const uint16_t timeoutValues[] = {
  0,  // Never
  15,
  30,
  60,
  180,
  300,
  600
};

// Names shown in the menu
const char *timeoutLabels[] = {
  "Never",
  "15 sec",
  "30 sec",
  "1 min",
  "3 min",
  "5 min",
  "10 min"
};

// Current selected timeout
int timeoutIndex = 2;  // Default = 30 sec

// Last user interaction
unsigned long lastUserActivity = 0;


// =====================================================
// //des AUTO RETURN TO HOME SETTINGS
//
// Automatically returns normal UI pages to the Home
// screen after no button activity.
//
// autoReturnIndex selects one entry from:
//
// 0 = OFF
// 1 = 5 seconds
// 2 = 10 seconds
// 3 = 15 seconds
// 4 = 30 seconds
//
// Default is index 2 = 10 seconds.
// =====================================================
const uint16_t autoReturnValues[] = {
  0,
  5,
  10,
  15,
  30
};

const char *autoReturnLabels[] = {
  "OFF",
  "5 sec",
  "10 sec",
  "15 sec",
  "30 sec"
};

int autoReturnIndex = 2;

// Tracks the most recent UI button activity.
unsigned long lastUiActivityTime = 0;


// Screen sleep state
bool screenSleeping = false;

// =====================================================
// FLASH STORAGE OBJECT
// Stores user settings.
// =====================================================
Preferences prefs;


// =====================================================
// ELRS BIND POWER-CYCLE STATE
// Non-blocking bind sequence.
// Receiver power pin will pulse OFF/ON 3 times.
// =====================================================
bool bindActive = false;
bool bindDone = false;

int bindCycleCount = 0;
int bindPhase = 0;  // 0 = OFF, 1 = ON

unsigned long bindLastActionTime = 0;
unsigned long bindDoneTime = 0;

const int ELRS_BIND_CYCLES = 3;
const unsigned long BIND_OFF_MS = 300;
const unsigned long BIND_ON_MS = 300;

// =====================================================
// CROSSFIRE / FRSKY POWER-ON BIND TIMING
// =====================================================
const unsigned long BIND_POWER_OFF_MS = 1000;
const unsigned long BIND_PRE_HOLD_MS = 200;
const unsigned long BIND_BUTTON_HOLD_MS = 3000;

const unsigned long CROSSFIRE_BIND_CLICK_MS = 300;

const unsigned long FRSKY_POWER_OFF_MS = 2000;
const unsigned long FRSKY_PRE_HOLD_MS = 1000;
const unsigned long FRSKY_HOLD_AFTER_POWER_ON_MS = 2000;

unsigned long bindButtonStartTime = 0;

// =====================================================
// POWER-ON BIND STATE
// Used by Crossfire and FrSky.
// Sequence:
// Power OFF -> Hold bind -> Power ON -> Release bind.
// =====================================================
int bindButtonPhase = 0;
// 0 = power off, bind not held
// 1 = bind held before power on
// 2 = power on while bind held

// =====================================================
// define LQ
// =====================================================
uint8_t linkQuality = 0;
uint8_t lastLQ = 255;
bool receiverConnected = false;
bool lastReceiverConnected = false;

// =====================================================
// FRSKY SBUS LINK STATUS
// =====================================================
bool sbusFailsafe = false;
bool sbusFrameLost = false;

// =====================================================
// FRSKY CONNECTION DETECTION MODE
//
// Controls how AK SimLink determines whether the
// FrSky / SBUS radio link is connected.
//
// FRSKY_LINK_INTERNAL:
// Uses the SBUS failsafe flag received inside the
// SBUS packet. Recommended for genuine FrSky receivers
// such as the R-XSR.
//
// FRSKY_LINK_CH16:
// Uses SBUS Channel 16 as the connection indicator.
// CH16 above the threshold = Connected.
// CH16 below the threshold = Disconnected.
// Recommended for receivers such as the X-BOSS AC900
// that continue sending SBUS packets after RF signal loss.
// =====================================================
enum FrSkyLinkDetectionMode {
  FRSKY_LINK_INTERNAL = 0,
  FRSKY_LINK_CH16 = 1
};

// Default = Internal SBUS failsafe detection
int frskyLinkMode = FRSKY_LINK_INTERNAL;

// Temporary selection while inside the menu
int frskyLinkMenuIndex = FRSKY_LINK_INTERNAL;

// Names shown on the FrSky Link Check page
const char *frskyLinkModeLabels[] = {
  "Internal",
  "CH16 Signal"
};

const int FRSKY_LINK_MODE_COUNT = 2;

// AC900 disconnected CH16 was approximately 193.
// Values above 300 are treated as connected.
const uint16_t FRSKY_CH16_LINK_THRESHOLD = 300;

// =====================================================
// FRSKY CH16 LINK FILTER
//
// Prevents one unusual SBUS frame from immediately
// changing the connection state.
//
// Connected requires approximately 100 ms of CH16 high.
// Disconnected requires approximately 250 ms of CH16 low.
// =====================================================
unsigned long frskyCh16HighSince = 0;
unsigned long frskyCh16LowSince = 0;

const unsigned long FRSKY_CH16_CONNECT_DELAY_MS = 100;
const unsigned long FRSKY_CH16_DISCONNECT_DELAY_MS = 250;

// =====================================================
// LIVE RECEIVER DATA FOR HOME UI
// =====================================================
uint16_t crsfChannels[16];
bool channelDataReady = false;
unsigned long packetCounter = 0;


// =====================================================
// For 2Sec delay on the LQ print
// =====================================================
uint8_t displayLQ = 0;
unsigned long lastLQDisplayUpdate = 0;

// =====================================================
// For signal dropout
// =====================================================
unsigned long lastGoodFrame = 0;

// =====================================================
// FRSKY SBUS DECODER VARIABLES
// SBUS frame = 25 bytes.
// Start byte = 0x0F.
// End byte usually = 0x00.
// =====================================================
uint8_t sbusFrame[25];
uint8_t sbusIndex = 0;
unsigned long lastSbusFrameTime = 0;

// =====================================================
// CROSSFIRE LINK STATUS ENGINE
// Crossfire may keep sending RC failsafe frames after
// radio is OFF, so RC frame alone cannot mean connected.
// Once Link Statistics is seen, only LQ controls online/offline.
// =====================================================
bool crossfireLinkStatsSeen = false;

// Allow Crossfire RC frames to provide temporary startup
// connection status while waiting for Link Statistics.
unsigned long crossfireStartupTime = 0;

const unsigned long CROSSFIRE_LINK_STATS_WAIT_MS = 2000;

// =====================================================
// CROSSFIRE REAL LINK MONITOR
// RC frame proves Crossfire receiver is alive.
// Link Statistics updates real LQ when available.
// No CH channel is used for connection detection.
// =====================================================
uint8_t crossfireLQ = 0;
unsigned long lastCrossfireFrameTime = 0;
unsigned long lastCrossfireLQTime = 0;

// =====================================================
// CROSSFIRE FAILSAFE CHANNEL DEBUG
// We first display CH16 raw value before using it strictly.
// =====================================================
const int CROSSFIRE_SIGNAL_CH = 15;  // CH16
const int CROSSFIRE_SIGNAL_ON_THRESHOLD = 1200;
uint16_t crossfireSignalValue = 0;

// =====================================================
// RECEIVER CONNECTION TIMEOUT
// ELRS uses valid RC frame as proof.
// Crossfire uses Link Statistics LQ > 0 as proof.
// =====================================================
const unsigned long RX_SIGNAL_TIMEOUT_MS = 1200;

const unsigned long SBUS_SIGNAL_TIMEOUT_MS = 2500;

// =====================================================
// Arduino GFX Setup
// =====================================================
Arduino_DataBus *bus = new Arduino_ESP32SPI(
  TFT_DC,
  TFT_CS,
  TFT_SCK,
  TFT_MOSI,
  GFX_NOT_DEFINED,
  HSPI);

Arduino_GFX *gfx = new Arduino_ST7789(
  bus,
  TFT_RST,
  0,     // rotation
  true,  // IPS
  240,   // width
  240    // height
);




// =====================================================
// TFT Color code
// =====================================================
#define COLOR_BG 0x0000
#define COLOR_WHITE 0xFFFF
#define COLOR_CYAN 0x07FF
#define COLOR_GREEN 0x07E0
#define COLOR_DARK 0x1020
#define RED 0xF800
#define COLOR_YELLOW 0xFFE0
#define COLOR_BLUE 0x001F


// GET TOP BAR STATUS COLOR
// Green  = receiver online
// Yellow = binding active
// Blue   = USB only / no receiver yet
// Red    = disconnected
// =====================================================
uint16_t getTopStatusColor() {

  if (bindActive) {
    return COLOR_YELLOW;
  }

  if (receiverConnected) {
    return COLOR_GREEN;
  }

  if (!receiverConnected) {
    return RED;
  }

  return COLOR_BLUE;
}

// =====================================================
// UI TOP BAR
// Shows device name, firmware version, and live status dot.
// =====================================================
void drawTopBar() {
  gfx->fillRect(0, 0, 240, 22, COLOR_DARK);

  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);

  // Left side: product name
  gfx->setCursor(5, 6);
  gfx->print("AK SimLink");

  // Firmware version
  gfx->setCursor(155, 6);
  gfx->print("FW");
  gfx->print(FW_VERSION);

  // Live status dot
  gfx->fillCircle(230, 11, 5, getTopStatusColor());
}

// =====================================================
// UPDATE TOP STATUS DOT ONLY
// Keeps every page status live without full redraw.
// =====================================================
void updateTopStatusDot() {
  gfx->fillCircle(230, 11, 6, COLOR_DARK);
  gfx->fillCircle(230, 11, 5, getTopStatusColor());
}

// =====================================================
// UI FOOTER
// =====================================================
// Draws the bottom button labels.
//
// The footer keeps all pages consistent.
//
// Left   = BACK
// Center = ENTER
// Right  = NEXT

void drawFooter(String leftText, String centerText, String rightText) {

  // Clear footer area
  gfx->fillRect(0, 212, 240, 28, COLOR_BG);

  // Separator line
  gfx->drawFastHLine(0, 212, 240, COLOR_DARK);

  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);

  // Left label
  gfx->setCursor(28, 222);
  gfx->print(leftText);

  // Center label
  gfx->setCursor(96, 222);
  gfx->print(centerText);

  // Right label
  gfx->setCursor(178, 222);
  gfx->print(rightText);
}

// =====================================================
// DRAW BOOT PROGRESS
// Draws a clean yellow progress fill inside the boot bar.
// percent = 0 to 100.
// Keeps the white outline untouched.
// =====================================================
void drawBootProgress(int percent) {

  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;

  int barX = 35;
  int barY = 190;
  int barW = 170;
  int barH = 14;

  int fillX = barX + 3;
  int fillY = barY + 3;
  int fillMaxW = barW - 6;
  int fillH = barH - 6;

  int fillW = map(percent, 0, 100, 0, fillMaxW);

  // Clear only inside the progress bar
  gfx->fillRect(fillX, fillY, fillMaxW, fillH, COLOR_BG);

  // Draw yellow fill
  if (fillW > 0) {
    gfx->fillRoundRect(fillX, fillY, fillW, fillH, 3, COLOR_YELLOW);
  }
}

// =====================================================
// BOOT / INITIALISE SCREEN
// =====================================================
// Shows AK SimLink logo, real startup steps,
// smooth progress bar, and fade-in backlight.
// =====================================================
void drawBootScreen() {

  // Start screen fully black
  gfx->fillScreen(COLOR_BG);

  // ---------------- LOGO POSITION ----------------
  int logoX = (240 - AK_LOGO_W) / 2;
  int logoY = 18;

  // ---------------- DRAW WHITE LOGO ----------------
  gfx->drawBitmap(
    logoX,
    logoY,
    akLogoBitmap,
    AK_LOGO_W,
    AK_LOGO_H,
    COLOR_GREEN);

  // ---------------- TITLE TEXT ----------------
  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(76, 145);
  gfx->print("AK SimLink Pro");

  // ---------------- STATUS TEXT AREA ----------------
  gfx->setCursor(78, 163);
  gfx->print("Initializing...");

  // ---------------- PROGRESS BAR OUTLINE ----------------
  gfx->drawRoundRect(35, 190, 170, 14, 4, COLOR_WHITE);

  // ---------------- FIRMWARE VERSION ----------------
  gfx->setCursor(89, 220);
  gfx->print("FW ");
  gfx->print(FW_VERSION);

  // ---------------- BACKLIGHT FADE-IN ----------------
  for (int b = 0; b <= 255; b += 8) {
    ledcWrite(TFT_BL, b);
    delay(8);
  }

  // ---------------- STARTUP STEP 1 ----------------
  gfx->fillRect(50, 163, 150, 10, COLOR_BG);
  gfx->setCursor(70, 163);
  gfx->print("Display Ready");
  // ---------------- PROGRESS 20% ----------------
  drawBootProgress(20);
  delay(250);

  // ---------------- STARTUP STEP 2 ----------------
  gfx->fillRect(50, 163, 150, 10, COLOR_BG);
  gfx->setCursor(78, 163);
  gfx->print("USB HID Ready");
  // ---------------- PROGRESS 40% ----------------
  drawBootProgress(40);
  delay(250);

  // ---------------- STARTUP STEP 3 ----------------
  gfx->fillRect(50, 163, 150, 10, COLOR_BG);
  gfx->setCursor(72, 163);
  gfx->print("Receiver Ready");
  // ---------------- PROGRESS 60% ----------------
  drawBootProgress(60);
  delay(250);

  // ---------------- STARTUP STEP 4 ----------------
  gfx->fillRect(50, 163, 150, 10, COLOR_BG);
  gfx->setCursor(78, 163);
  gfx->print("Buttons Ready");
  // ---------------- PROGRESS 80% ----------------
  drawBootProgress(80);
  delay(250);

  // ---------------- STARTUP STEP 5 ----------------
  gfx->fillRect(50, 163, 150, 10, COLOR_BG);
  gfx->setCursor(100, 163);
  gfx->print("Ready");
  // ---------------- PROGRESS 100% ----------------
  drawBootProgress(100);
  delay(400);
}

// // =====================================================
// // DRAW UPGRADED HOME SCREEN
// // =====================================================
// void drawHomeScreen() {
//   gfx->fillScreen(COLOR_BG);

//   drawTopBar();

//   // ---------------- CONNECTION STATUS ----------------
//   if (receiverConnected) {
//     drawHomeCard(10, 32, 105, 55, "LINK", "ONLINE", COLOR_GREEN);
//   } else {
//     drawHomeCard(10, 32, 105, 55, "LINK", "OFFLINE", RED);
//   }

//   // ---------------- LQ CARD ----------------
//   String lqText;

//   if (receiverConnected) {
//     lqText = String(displayLQ) + "%";
//   } else {
//     lqText = "--";
//   }

//   drawHomeCard(125, 32, 105, 55, "LQ", lqText, receiverConnected ? COLOR_GREEN : RED);

//   // ---------------- CHANNEL MONITOR ----------------
//   gfx->setTextSize(1);
//   gfx->setTextColor(COLOR_WHITE);
//   gfx->setCursor(12, 98);
//   gfx->print("Live Channels");

//   if (receiverConnected && channelDataReady) {

//     drawHomeCard(10, 112, 105, 40, "CH1 Roll", String(crsfChannels[0]), COLOR_CYAN);
//     drawHomeCard(125, 112, 105, 40, "CH2 Pitch", String(crsfChannels[1]), COLOR_CYAN);

//     drawHomeCard(10, 160, 105, 40, "CH3 Thr", String(crsfChannels[2]), COLOR_CYAN);
//     drawHomeCard(125, 160, 105, 40, "CH4 Yaw", String(crsfChannels[3]), COLOR_CYAN);

//   } else {
//     gfx->setTextSize(2);
//     gfx->setTextColor(RED);
//     gfx->setCursor(25, 145);
//     gfx->print("No RX Signal");
//   }

//   drawFooter("", "MENU", "");
// }

// =====================================================
// DRAW CENTERED TEXT
// Automatically centers text horizontally.
// Uses Arduino_GFX getTextBounds().
// =====================================================
void drawCenteredText(String text, int y, uint16_t color, uint8_t size) {
  gfx->setTextSize(size);
  gfx->setTextColor(color);

  int16_t x1, y1;
  uint16_t w, h;

  gfx->getTextBounds(text, 0, y, &x1, &y1, &w, &h);

  gfx->setCursor((240 - w) / 2, y);
  gfx->print(text);
}

// =====================================================
// DRAW PREMIUM HOME SCREEN
// =====================================================
void drawHomeScreen() {
  gfx->fillScreen(COLOR_BG);

  drawTopBar();

  // =====================================================
  // //des HOME SCREEN AUTO SEARCH STATUS
  //
  // While Auto Mode is searching, show one stable message
  // instead of visibly cycling ELRS/Crossfire/FrSky.
  // =====================================================
  if (autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING) {

    gfx->setTextSize(2);
    gfx->setTextColor(COLOR_YELLOW);
    gfx->setCursor(43, 85);
    gfx->print("AUTO SEARCH");

    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_WHITE);
    gfx->setCursor(65, 112);
    gfx->print("Finding radio");

    drawFooter("", "MENU", "");

    return;
  }

  // ---------------- BIG LQ TITLE ----------------
  // =====================================================
  // HOME TITLE
  // ELRS shows Link Quality.
  // Crossfire / FrSky show Link Status only.
  // =====================================================
  if (activeProtocol == RX_PROTOCOL_ELRS) {
    drawCenteredText("LINK QUALITY", 32, COLOR_WHITE, 1);
  } else {
    drawCenteredText("LINK STATUS", 32, COLOR_WHITE, 1);
  }

  // =====================================================
  // HOME MAIN STATUS
  // ELRS = LQ
  // Crossfire = Connected / Disconnected
  // FrSky = Connected / Disconnected
  // =====================================================
  if (activeProtocol == RX_PROTOCOL_ELRS) {

    if (receiverConnected) {
      drawCenteredText(String(displayLQ) + "%", 48, COLOR_GREEN, 4);
    } else {
      drawCenteredText("OFF", 52, RED, 4);
    }

  } else if (activeProtocol == RX_PROTOCOL_CROSSFIRE) {

    if (receiverConnected) {
      drawCenteredText("CONNECTED", 60, COLOR_GREEN, 2);
    } else {
      drawCenteredText("DISCONNECTED", 60, RED, 2);
    }

  } else {  // FrSky

    if (receiverConnected) {
      drawCenteredText("CONNECTED", 60, COLOR_GREEN, 2);
    } else {
      drawCenteredText("DISCONNECTED", 60, RED, 2);
    }
  }

  // ---------------- LQ BAR ----------------
  gfx->drawRoundRect(25, 90, 190, 12, 4, COLOR_DARK);

  // =====================================================
  // LQ BAR FOR ELRS + CROSSFIRE
  // Both protocols use Link Quality percentage.
  // =====================================================
  if (receiverConnected && activeProtocol == RX_PROTOCOL_ELRS) {

    int barW = map(displayLQ, 0, 100, 0, 186);

    uint16_t barColor = COLOR_GREEN;

    if (displayLQ < 60) {
      barColor = RED;
    } else if (displayLQ < 85) {
      barColor = COLOR_YELLOW;
    }

    gfx->fillRoundRect(27, 92, barW, 8, 3, barColor);
  }

  // ---------------- STATUS ROWS ----------------
  gfx->setTextSize(1);

  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(20, 115);
  gfx->print("USB");

  gfx->setTextColor(COLOR_GREEN);
  gfx->setCursor(20, 128);
  gfx->print("Connected");

  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(120, 115);
  gfx->print("Receiver");

  if (receiverConnected) {
    gfx->setTextColor(COLOR_GREEN);
    gfx->setCursor(120, 128);
    gfx->print("Online");
  } else {
    gfx->setTextColor(RED);
    gfx->setCursor(120, 128);
    gfx->print("Offline");
  }

  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(20, 150);
  gfx->print("Protocol");

  // =====================================================
  // ACTIVE RECEIVER PROTOCOL
  // Shows the selected protocol from Protocol Engine.
  // Updates automatically when user changes RX Protocol.
  // =====================================================
  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(20, 163);
  gfx->print(getActiveProtocolName());

  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(120, 150);
  gfx->print("Packets");

  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(120, 163);
  gfx->print(packetCounter);

  // ---------------- NEXT PAGE HINT ----------------
  // Home page does not show live sticks.
  // This keeps Home stable and flicker-free.
  drawCenteredText("NEXT: Stick Monitor", 187, COLOR_WHITE, 1);

  // ---------------- FOOTER ----------------
  drawFooter("", "MENU", "");
}



// =====================================================
// DRAW MINI STICK MONITOR
// =====================================================
void drawStickMonitor(int centerX, int centerY, int size) {
  gfx->drawRect(centerX - size, centerY - size, size * 2, size * 2, COLOR_DARK);
  gfx->drawFastHLine(centerX - size, centerY, size * 2, COLOR_DARK);
  gfx->drawFastVLine(centerX, centerY - size, size * 2, COLOR_DARK);

  int dotX = centerX;
  int dotY = centerY;

  if (receiverConnected && channelDataReady) {
    dotX = map(crsfChannels[0], 172, 1811, centerX - size + 3, centerX + size - 3);
    dotY = map(crsfChannels[1], 172, 1811, centerY + size - 3, centerY - size + 3);
  }

  gfx->fillCircle(dotX, dotY, 4, COLOR_CYAN);
}

// =====================================================
// DRAW STICK BOX
// Used on Stick Monitor page.
// xChannel = horizontal channel
// yChannel = vertical channel
//
// FPV channel mapping:
// CH1 = Roll
// CH2 = Pitch
// CH3 = Throttle
// CH4 = Yaw
// Array index starts at 0:
// CH1 = crsfChannels[0]
// CH2 = crsfChannels[1]
// CH3 = crsfChannels[2]
// CH4 = crsfChannels[3]
// =====================================================
// =====================================================
// DRAW STICK BOX
// This clears only the small box area,
// not the whole screen.
// =====================================================
void drawStickBox(int x, int y, int size, int xChannel, int yChannel) {

  // Clear only inside this stick area
  gfx->fillRect(x - 2, y - 2, size + 4, size + 4, COLOR_BG);

  // Box outline
  gfx->drawRoundRect(x, y, size, size, 6, COLOR_DARK);

  int centerX = x + size / 2;
  int centerY = y + size / 2;

  // Center lines
  gfx->drawFastHLine(x + 4, centerY, size - 8, COLOR_DARK);
  gfx->drawFastVLine(centerX, y + 4, size - 8, COLOR_DARK);

  int dotX = centerX;
  int dotY = centerY;

  if (receiverConnected && channelDataReady) {
    dotX = map(crsfChannels[xChannel], 172, 1811, x + 6, x + size - 6);
    dotY = map(crsfChannels[yChannel], 172, 1811, y + size - 6, y + 6);
  }

  gfx->fillCircle(dotX, dotY, 5, COLOR_CYAN);
}


// =====================================================
// UPDATE STICK MONITOR ONLY
// This updates only the two stick boxes.
// It avoids full-screen redraw and prevents CRSF dropout.
// =====================================================
void updateStickMonitorLive() {

  // Left stick
  // Horizontal = CH4 Yaw
  // Vertical   = CH3 Throttle
  drawStickBox(20, 98, 80, 3, 2);

  // Right stick
  // Horizontal = CH1 Roll
  // Vertical   = CH2 Pitch
  drawStickBox(140, 98, 80, 0, 1);
}

// =====================================================
// DRAW STICK MONITOR PAGE
// This draws the static stick page layout only.
// The live stick movement is handled by updateStickMonitorLive().
// =====================================================
void drawStickMonitorPage() {

  // ---------------- CLEAR SCREEN ONCE ----------------
  gfx->fillScreen(COLOR_BG);

  // ---------------- TOP BAR ----------------
  drawTopBar();

  // ---------------- PAGE TITLE ----------------
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(25, 32);
  gfx->print("Stick Monitor");

  // ---------------- RECEIVER STATUS ----------------
  gfx->setTextSize(1);
  gfx->setCursor(20, 58);

  if (receiverConnected) {
    gfx->setTextColor(COLOR_GREEN);
    gfx->print("Receiver Online");
  } else {
    gfx->setTextColor(RED);
    gfx->print("Receiver Offline");
  }

  // ---------------- LEFT STICK LABEL ----------------
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(35, 82);
  gfx->print("THR/YAW");

  // ---------------- RIGHT STICK LABEL ----------------
  gfx->setCursor(145, 82);
  gfx->print("ROLL/PIT");

  // ---------------- DRAW STICK BOXES FIRST TIME ----------------
  updateStickMonitorLive();

  // ---------------- FOOTER ----------------
  drawFooter("HOME", "MENU", "");
}


// =====================================================
// CHANNEL MONITOR FUNCTION DECLARATIONS
// Needed because drawChannelMonitorPage()
// calls updateChannelMonitorLive()
// before the function is written below.
// =====================================================
void drawChannelMonitorPage();
void updateChannelMonitorLive();
void startElrsBind();
void updateElrsBind();
void drawBindRunningPage();
void updateBindRunningLive();

// =====================================================
// PROTOCOL-AWARE BIND FUNCTION DECLARATION
// startReceiverBind() chooses the correct bind method
// based on activeProtocol.
// =====================================================
void startReceiverBind();
void drawSettingsPage();

// =====================================================
// //des AUTO PROTOCOL FUNCTION DECLARATIONS
// =====================================================
void startAutoProtocolSearch();
void stopAutoProtocolSearch();
void selectAutoSearchProtocol(int protocol);
void lockAutoProtocol(int protocol);
void updateAutoProtocolSearch();
void powerAllReceivers();
void updateAutoSearchElrsReboot();

void drawBrightnessPage();
void updateBrightnessValue();

void drawReceiverInfoPage();
void updateReceiverInfoLive();

// =====================================================
// RECEIVER PROTOCOL PAGE DECLARATION
// Shows selectable receiver protocols.
// =====================================================
void drawProtocolPage();

// =====================================================
// SCREEN TIMEOUT PAGE DECLARATIONS
// These functions draw and update the timeout setting page.
// =====================================================
void drawScreenTimeoutPage();
void updateScreenTimeoutValue();

// =====================================================
// //des AUTO RETURN PAGE DECLARATIONS
// =====================================================
void drawAutoReturnPage();
void updateAutoReturnValue();
void updateAutoReturnHome();

// =====================================================
// FRSKY LINK MODE PAGE DECLARATIONS
// =====================================================
void drawFrSkyLinkModePage();

// =====================================================
// SCREEN SLEEP FUNCTION DECLARATIONS
// fadeScreenToSleep() smoothly fades display to black.
// wakeScreen() restores brightness and redraws the UI.
// =====================================================
void fadeScreenToSleep();
void wakeScreen();

// =====================================================
// PAGE TRANSITION DECLARATIONS
// Used when changing between UI pages.
// =====================================================
void pageTransitionFade();
void pageTransitionRestore();

// =====================================================
// SYSTEM PAGE FUNCTION DECLARATIONS
// drawSystemPage() shows reboot/reset options.
// factoryResetSettings() clears saved settings.
// =====================================================
void drawSystemPage();
void factoryResetSettings();

// =====================================================
// DEVICE INFO PAGE DECLARATION
// Shows firmware, hardware, receiver and USB information.
// =====================================================
void drawDeviceInfoPage();

// =====================================================
// //des SWITCH MAPPING DRAWING DECLARATIONS
// =====================================================
void drawSwitchMappingMenu();
void drawSwitchMappingViewPage();

void drawSwitchEditSelectPage();
void drawSwitchEditDetectPage();


// =====================================================
// //des SWITCH TEST PAGE DECLARATIONS
// =====================================================
void drawSwitchTestPage();
void updateSwitchTestLive();
void updateSwitchTestListPosition();
void drawSwitchTestScrollbar();


void drawSwitchProfileSelectPage();
void drawSwitchWizardPage();
// =====================================================
// //des FULL SWITCH WIZARD FUNCTION DECLARATIONS
// =====================================================
void startSwitchWizard();
void beginSwitchWizardStep();
void updateSwitchWizard();
void retrySwitchWizardDetection();
// =====================================================
// //des EDIT ONE SWITCH FUNCTION DECLARATIONS
// =====================================================
void openSwitchEditSelectPage();
void startSwitchEditDetection();
void updateSwitchEditDetection();
void retrySwitchEditDetection();
void saveSwitchEditAssignment();
void skipSwitchEditAssignment();
void cancelSwitchEditDetection();
void updateSwitchEditListPosition();
void advanceSwitchWizard();
void skipSwitchWizardFunction();
void finishSwitchWizard();

void assignSwitchChannelWithSwap(
  uint8_t profile,
  uint8_t protocol,
  uint8_t function,
  int8_t newChannel);

// =====================================================
// //des PRINT SWITCH CHANNEL ASSIGNMENT
//
// Converts the internal stored value into readable text.
//
// -1 = SKIP
// 4  = CH5
// 15 = CH16
// =====================================================
void printSwitchChannelAssignment(int8_t channel) {

  if (channel == SWITCH_CHANNEL_SKIPPED) {

    gfx->print("SKIP");

  } else if (
    channel >= SWITCH_CHANNEL_FIRST && channel <= SWITCH_CHANNEL_LAST) {

    gfx->print("CH");
    gfx->print(channel + 1);

  } else {

    gfx->print("ERR");
  }
}


// =====================================================
// //des SHOW MAPPING CHANGE CONFIRMATION
//
// Displays the edited function's old and new assignment.
//
// If automatic swapping changed another logical function,
// that second change is also displayed.
//
// Example:
//
// Reset
// CH6 -> CH8
//
// Auto-swapped:
// Arm
// CH8 -> CH6
// =====================================================
void showMappingChangeConfirmation(
  uint8_t profile,
  uint8_t protocol,
  uint8_t primaryFunction,
  const int8_t previousMap[SWITCH_FUNCTION_COUNT]) {

  bool primaryChanged =
    previousMap[primaryFunction] != switchChannelMap[profile][protocol][primaryFunction];

  int8_t secondaryFunction = -1;

  // =====================================================
  // //des FIND A SECOND FUNCTION CHANGED BY AUTO SWAP
  // =====================================================
  for (
    uint8_t function = 0;
    function < SWITCH_FUNCTION_COUNT;
    function++) {

    if (function == primaryFunction) {
      continue;
    }

    int8_t newAssignment =
      switchChannelMap
        [profile]
        [protocol]
        [function];

    if (
      previousMap[function] != newAssignment) {

      secondaryFunction = function;
      break;
    }
  }

  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  gfx->setTextSize(2);

  if (primaryChanged) {

    gfx->setTextColor(COLOR_GREEN);
    gfx->setCursor(26, 47);
    gfx->print("Mapping Updated");

  } else {

    gfx->setTextColor(COLOR_YELLOW);
    gfx->setCursor(42, 47);
    gfx->print("No Change");
  }

  // =====================================================
  // //des PRIMARY FUNCTION CHANGE
  // =====================================================
  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_YELLOW);
  gfx->setCursor(25, 84);
  gfx->print(
    switchFunctionNames[primaryFunction]);

  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(25, 102);

  printSwitchChannelAssignment(
    previousMap[primaryFunction]);

  gfx->print("  ->  ");

  printSwitchChannelAssignment(
    switchChannelMap
      [profile]
      [protocol]
      [primaryFunction]);

  // =====================================================
  // //des SECONDARY AUTO-SWAP CHANGE
  // =====================================================
  if (secondaryFunction >= 0) {

    gfx->setTextColor(COLOR_CYAN);
    gfx->setCursor(25, 134);
    gfx->print("Auto-swapped:");

    gfx->setTextColor(COLOR_YELLOW);
    gfx->setCursor(25, 151);
    gfx->print(
      switchFunctionNames[secondaryFunction]);

    gfx->setTextColor(COLOR_WHITE);
    gfx->setCursor(25, 169);

    printSwitchChannelAssignment(
      previousMap[secondaryFunction]);

    gfx->print("  ->  ");

    printSwitchChannelAssignment(
      switchChannelMap
        [profile]
        [protocol]
        [secondaryFunction]);

  } else {

    gfx->setTextColor(COLOR_CYAN);
    gfx->setCursor(25, 143);
    gfx->print("No channel conflict");
  }

  delay(1100);
}

uint32_t buildMappedHidButtons(
  const uint16_t channels[16],
  uint8_t protocol);

void saveSwitchMappings();
void loadSwitchMappings();

// =====================================================
// //des MAPPING CHANGE CONFIRMATION DECLARATIONS
// =====================================================
void printSwitchChannelAssignment(int8_t channel);

void showMappingChangeConfirmation(
  uint8_t profile,
  uint8_t protocol,
  uint8_t primaryFunction,
  const int8_t previousMap[SWITCH_FUNCTION_COUNT]);

// =====================================================
// //des ASSIGN CHANNEL WITH SAFE AUTOMATIC SWAPPING
//
// Normal two-way swap:
//
// Before:
// Arm  = CH5
// Reset = CH8
//
// Assign Arm to CH8.
//
// After:
// Arm  = CH8
// Reset = CH5
//
//
// Special skipped-function handling:
//
// Before:
// Turtle = SKIP
// Beeper = CH8
//
// Assign Turtle to CH8.
//
// Instead of disabling Beeper, move Beeper to the first
// currently unused physical channel.
//
// This prevents accidental missing switch assignments.
// =====================================================
void assignSwitchChannelWithSwap(
  uint8_t profile,
  uint8_t protocol,
  uint8_t function,
  int8_t newChannel) {

  // =====================================================
  // //des VALIDATE ARRAY INDEXES
  // =====================================================
  if (profile >= SWITCH_PROFILE_COUNT) return;
  if (protocol >= PROTOCOL_COUNT) return;
  if (function >= SWITCH_FUNCTION_COUNT) return;


  // =====================================================
  // //des DIRECTLY DISABLE FUNCTION WHEN SKIPPED
  // =====================================================
  if (newChannel == SWITCH_CHANNEL_SKIPPED) {

    switchChannelMap
      [profile]
      [protocol]
      [function] =
        SWITCH_CHANNEL_SKIPPED;

    return;
  }


  // =====================================================
  // //des ACCEPT ONLY PHYSICAL CH5-CH16
  // =====================================================
  if (
    newChannel < SWITCH_CHANNEL_FIRST || newChannel > SWITCH_CHANNEL_LAST) {

    return;
  }


  // Current assignment belonging to the logical function
  // being edited.
  int8_t previousChannel =
    switchChannelMap
      [profile]
      [protocol]
      [function];


  // If the user selects the channel already assigned to
  // this same logical function, nothing needs to change.
  if (previousChannel == newChannel) {
    return;
  }


  // =====================================================
  // //des FIND FUNCTION ALREADY USING NEW CHANNEL
  // =====================================================
  int8_t conflictingFunction = -1;

  for (
    uint8_t otherFunction = 0;
    otherFunction < SWITCH_FUNCTION_COUNT;
    otherFunction++) {

    if (otherFunction == function) {
      continue;
    }

    if (
      switchChannelMap
        [profile]
        [protocol]
        [otherFunction]
      == newChannel) {

      conflictingFunction = otherFunction;
      break;
    }
  }


  // =====================================================
  // //des ASSIGN NEW CHANNEL TO SELECTED FUNCTION
  // =====================================================
  switchChannelMap
    [profile]
    [protocol]
    [function] =
      newChannel;


  // No other function used the selected channel.
  //
  // The previous channel becomes unused. This is valid,
  // particularly when the profile already contains
  // skipped functions.
  if (conflictingFunction < 0) {
    return;
  }


  // =====================================================
  // //des NORMAL TWO-WAY CHANNEL SWAP
  //
  // The selected function previously had a real channel,
  // so give that channel to the conflicting function.
  // =====================================================
  if (
    previousChannel >= SWITCH_CHANNEL_FIRST && previousChannel <= SWITCH_CHANNEL_LAST) {

    switchChannelMap
      [profile]
      [protocol]
      [conflictingFunction] =
        previousChannel;

    return;
  }


  // =====================================================
  // //des SOURCE FUNCTION WAS PREVIOUSLY SKIPPED
  //
  // Find an unused physical channel for the displaced
  // conflicting function instead of disabling it.
  // =====================================================
  int8_t unusedChannel = SWITCH_CHANNEL_SKIPPED;

  for (
    int8_t candidateChannel = SWITCH_CHANNEL_FIRST;
    candidateChannel <= SWITCH_CHANNEL_LAST;
    candidateChannel++) {

    bool channelAlreadyUsed = false;

    for (
      uint8_t otherFunction = 0;
      otherFunction < SWITCH_FUNCTION_COUNT;
      otherFunction++) {

      if (
        switchChannelMap
          [profile]
          [protocol]
          [otherFunction]
        == candidateChannel) {

        channelAlreadyUsed = true;
        break;
      }
    }

    if (!channelAlreadyUsed) {

      unusedChannel = candidateChannel;
      break;
    }
  }


  // =====================================================
  // //des MOVE CONFLICTING FUNCTION TO UNUSED CHANNEL
  // =====================================================
  switchChannelMap
    [profile]
    [protocol]
    [conflictingFunction] =
      unusedChannel;
}

// =====================================================
// //des BUILD NORMALIZED USB HID BUTTONS
//
// Reads the channel mapping for:
//
// - Active profile
// - Current receiver protocol
//
// Each logical function always produces the same USB
// button number.
//
// Logical Arm:
// Always USB Button 1.
//
// Logical Reset:
// Always USB Button 2.
//
// This is independent of the physical channel used by
// ELRS, Crossfire or FrSky.
// =====================================================
uint32_t buildMappedHidButtons(
  const uint16_t channels[16],
  uint8_t protocol) {

  uint32_t buttons = 0;

  if (activeSwitchProfile >= SWITCH_PROFILE_COUNT) {
    return buttons;
  }

  if (protocol >= PROTOCOL_COUNT) {
    return buttons;
  }

  for (uint8_t function = 0;
       function < SWITCH_FUNCTION_COUNT;
       function++) {

    int8_t physicalChannel =
      switchChannelMap
        [activeSwitchProfile]
        [protocol]
        [function];

    // Skipped functions produce no USB button.
    if (physicalChannel == SWITCH_CHANNEL_SKIPPED) {
      continue;
    }

    // Protect against invalid flash data.
    if (
      physicalChannel < SWITCH_CHANNEL_FIRST || physicalChannel > SWITCH_CHANNEL_LAST) {

      continue;
    }

    // The logical function index becomes the USB button.
    //
    // function 0 = USB Button 1
    // function 1 = USB Button 2
    // etc.
    if (channels[physicalChannel] > 1500) {

      buttons |= (1UL << function);
    }
  }

  return buttons;
}

// =====================================================
// DRAW ONE CHANNEL BAR
// Draws one CH value as a horizontal bar.
// This updates only a small area.
// =====================================================
void drawChannelBar(int chIndex, int x, int y) {

  // ---------------- CLEAR THIS ROW ONLY ----------------
  gfx->fillRect(x, y, 220, 10, COLOR_BG);

  // ---------------- CHANNEL LABEL ----------------
  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(x, y + 1);
  gfx->print("CH");
  gfx->print(chIndex + 1);

  // ---------------- BAR OUTLINE ----------------
  int barX = x + 38;
  int barY = y + 1;
  int barW = 120;
  int barH = 7;

  gfx->drawRect(barX, barY, barW, barH, COLOR_DARK);

  // ---------------- CHANNEL VALUE ----------------
  int value = crsfChannels[chIndex];

  if (!receiverConnected || !channelDataReady) {
    value = 0;
  }

  // CRSF normal range is about 172 to 1811
  int fillW = map(value, 172, 1811, 0, barW - 2);

  if (fillW < 0) fillW = 0;
  if (fillW > barW - 2) fillW = barW - 2;

  // ---------------- BAR FILL ----------------
  gfx->fillRect(barX + 1, barY + 1, fillW, barH - 2, COLOR_CYAN);

  // ---------------- RAW VALUE ----------------
  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(x + 168, y + 1);

  if (receiverConnected && channelDataReady) {
    gfx->print(value);
  } else {
    gfx->print("---");
  }
}


// =====================================================
// DRAW CHANNEL MONITOR PAGE
// Static layout only.
// Live bars are updated by updateChannelMonitorLive().
// =====================================================
void drawChannelMonitorPage() {

  // ---------------- CLEAR SCREEN ONCE ----------------
  gfx->fillScreen(COLOR_BG);

  // ---------------- TOP BAR ----------------
  drawTopBar();

  // ---------------- TITLE ----------------
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(20, 30);
  gfx->print("Channel Monitor");

  // =====================================================
  // //des CHANNEL MONITOR STATUS
  // =====================================================
  gfx->setTextSize(1);
  gfx->setCursor(20, 52);


  // =====================================================
  // //des AUTO SEARCH ACTIVE MESSAGE
  //
  // Do not show temporary channel values while Auto Search
  // rotates between receiver protocols.
  // =====================================================
  if (
    autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING) {

    gfx->setTextColor(COLOR_YELLOW);
    gfx->print("Auto Search Active");

    gfx->setTextSize(2);
    gfx->setTextColor(COLOR_WHITE);
    gfx->setCursor(33, 91);
    gfx->print("Finding radio");

    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_CYAN);
    gfx->setCursor(28, 128);
    gfx->print("Channel data appears");

    gfx->setCursor(38, 145);
    gfx->print("after connection.");

  } else {

    // =====================================================
    // //des NORMAL RECEIVER STATUS
    // =====================================================
    if (receiverConnected) {

      gfx->setTextColor(COLOR_GREEN);
      gfx->print("Receiver Online");

    } else {

      gfx->setTextColor(RED);
      gfx->print("Receiver Offline");
    }

    // Draw CH1-CH16 only when not actively searching.
    updateChannelMonitorLive();
  }



  // ---------------- FOOTER ----------------
  drawFooter("STICK", "MENU", "HOME");
}


void updateChannelMonitorLive() {

  // =====================================================
  // //des PAUSE CHANNEL MONITOR DURING AUTO SEARCH
  //
  // Auto Search rotates internally between:
  //
  // ELRS -> Crossfire -> FrSky
  //
  // activeProtocol and the receiver UART therefore change
  // every scan cycle.
  //
  // Do not display temporary or mixed channel values while
  // no receiver protocol has been locked.
  // =====================================================
  if (
    autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING) {

    return;
  }

  // 16 rows fit between y=66 and y=205.
  for (int i = 0; i < 16; i++) {

    int y = 64 + (i * 9);

    drawChannelBar(i, 8, y);
  }
}

// =====================================================
// DRAW INFO ROW STATIC LABEL
// Draws one label/value row background.
// The value area updates separately later.
// =====================================================
void drawInfoRow(int y, String label) {

  // ---------------- LABEL ----------------
  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(20, y);
  gfx->print(label);

  // ---------------- VALUE AREA OUTLINE ----------------
  gfx->drawRoundRect(115, y - 4, 105, 15, 3, COLOR_DARK);
}

// =====================================================
// UPDATE INFO VALUE
// Clears and redraws only the small value area.
// This prevents flicker.
// =====================================================
void updateInfoValue(int y, String value, uint16_t color) {

  // ---------------- CLEAR VALUE AREA ONLY ----------------
  gfx->fillRect(118, y - 2, 98, 10, COLOR_BG);

  // ---------------- VALUE TEXT ----------------
  gfx->setTextSize(1);
  gfx->setTextColor(color);
  gfx->setCursor(122, y);
  gfx->print(value);
}

// =====================================================
// DRAW RECEIVER INFO PAGE
// Static layout only.
// Live values are updated by updateReceiverInfoLive().
// =====================================================
void drawReceiverInfoPage() {

  // ---------------- CLEAR SCREEN ONCE ----------------
  gfx->fillScreen(COLOR_BG);

  // ---------------- TOP BAR ----------------
  drawTopBar();

  // ---------------- TITLE ----------------
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(25, 30);
  gfx->print("Receiver Info");

  // ---------------- STATIC ROWS ----------------
  drawInfoRow(65, "Protocol");
  // =====================================================
  // UNIVERSAL SIGNAL ROW
  // Works for ELRS, Crossfire and FrSky.
  // Avoids protocol-specific label like CRSF.
  // =====================================================
  drawInfoRow(85, "Signal");
  drawInfoRow(105, "Receiver");
  if (activeProtocol == RX_PROTOCOL_ELRS) {
    drawInfoRow(125, "LQ");
  } else {
    drawInfoRow(125, "Link");
  }

  drawInfoRow(145, "Packets");
  drawInfoRow(165, "USB HID");
  drawInfoRow(185, "Firmware");

  // ---------------- FIRST VALUE UPDATE ----------------
  updateReceiverInfoLive();

  // ---------------- FOOTER ----------------
  drawFooter("CH", "MENU", "HOME");
}


// =====================================================
// UPDATE RECEIVER INFO LIVE
// Updates only the value fields.
// No full screen redraw.
// =====================================================
void updateReceiverInfoLive() {

  // =====================================================
  // ACTIVE RECEIVER PROTOCOL
  // Uses saved selected protocol instead of hardcoded ELRS.
  // =====================================================
  updateInfoValue(65, getActiveProtocolName(), COLOR_CYAN);

  // =====================================================
  // PROTOCOL-AWARE SIGNAL STATUS
  // ELRS / Crossfire use CRSF-style data.
  // FrSky will later use SBUS-style data.
  // =====================================================
  if (channelDataReady) {

    if (activeProtocol == RX_PROTOCOL_FRSKY) {
      updateInfoValue(85, "SBUS OK", COLOR_GREEN);
    } else {
      updateInfoValue(85, "CRSF OK", COLOR_GREEN);
    }

  } else {

    if (activeProtocol == RX_PROTOCOL_FRSKY) {
      updateInfoValue(85, "SBUS Wait", COLOR_YELLOW);
    } else {
      updateInfoValue(85, "CRSF Wait", COLOR_YELLOW);
    }
  }

  // ---------------- RECEIVER STATUS ----------------
  if (receiverConnected) {
    updateInfoValue(105, "Online", COLOR_GREEN);
  } else {
    updateInfoValue(105, "Offline", RED);
  }

  // ---------------- LQ / LINK STATUS ----------------
  if (activeProtocol == RX_PROTOCOL_ELRS) {

    if (receiverConnected) {
      updateInfoValue(125, String(displayLQ) + "%", COLOR_GREEN);
    } else {
      updateInfoValue(125, "--", RED);
    }

  } else if (activeProtocol == RX_PROTOCOL_CROSSFIRE) {

    if (receiverConnected) {
      updateInfoValue(125, "Connected", COLOR_GREEN);
    } else {
      updateInfoValue(125, "Disconnected", RED);
    }

  } else if (activeProtocol == RX_PROTOCOL_FRSKY) {

    if (receiverConnected) {
      updateInfoValue(125, "Connected", COLOR_GREEN);
    } else {
      updateInfoValue(125, "Disconnected", RED);
    }
  }


  // ---------------- PACKET COUNT ----------------
  updateInfoValue(145, String(packetCounter), COLOR_CYAN);

  // ---------------- USB HID ----------------
  updateInfoValue(165, "Connected", COLOR_GREEN);

  // ---------------- FIRMWARE ----------------
  updateInfoValue(185, FW_VERSION, COLOR_CYAN);
}

// =====================================================
// DRAW RECEIVER PROTOCOL PAGE
// Lets the user select ELRS, Crossfire, or FrSky.
// Selection is stored in protocolMenuIndex first.
// ENTER later saves it into activeProtocol.
// =====================================================
void drawProtocolPage() {
  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  // ---------------- PAGE TITLE ----------------
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(35, 32);
  gfx->print("RX Protocol");

  // ---------------- CURRENT ACTIVE PROTOCOL ----------------
  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(25, 58);
  gfx->print("Current:");

  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(80, 58);
  gfx->print(protocolNames[activeProtocol]);

  // ---------------- PROTOCOL LIST ----------------
  gfx->setTextSize(2);

  for (int i = 0; i < PROTOCOL_COUNT; i++) {
    int y = 82 + (i * 32);

    if (i == protocolMenuIndex) {
      gfx->fillRoundRect(15, y - 4, 210, 28, 5, COLOR_YELLOW);
      gfx->setTextColor(COLOR_BG);
      gfx->setCursor(25, y + 3);
      gfx->print("> ");
      gfx->print(protocolNames[i]);
    } else {
      gfx->setTextColor(COLOR_WHITE);
      gfx->setCursor(25, y + 3);
      gfx->print("  ");
      gfx->print(protocolNames[i]);
    }
  }

  // ---------------- FOOTER ----------------
  drawFooter("BACK", "SAVE", "NEXT");
}

// // =====================================================
// // Screen Function UI Engine V1
// // =====================================================
// void drawHomeScreen() {
//   gfx->fillScreen(COLOR_BG);

//   drawTopBar();
//   drawLQBox(displayLQ);

//   // =====================================================
//   // HOME PAGE HINT
//   // =====================================================
//   // Show the user how to access the main menu.

//   gfx->setTextSize(1);
//   gfx->setTextColor(COLOR_WHITE);
//   gfx->setCursor(45, 215);
//   gfx->print("> Press ENTER for Menu");
// }


// =====================================================
// USB IDENTITY (JOY.CPL FIX)
// =====================================================
USBHIDGamepad Gamepad;
HardwareSerial CrsfSerial(1);

// =====================================================
// FRSKY SBUS SERIAL
// FrSky receiver SBUS OUT connected to ESP32 GPIO20.
// SBUS uses 100000 baud, 8E2, inverted signal.
// =====================================================
HardwareSerial SbusSerial(2);

#define FRSKY_SBUS_RX_PIN 21
#define FRSKY_SBUS_TX_PIN -1


void setupUSBIdentity() {
  USB.VID(0x303A);
  USB.PID(0x4001);
  USB.productName("AK FPV SIMLINK");
  USB.manufacturerName("AK FPV");
}

// =====================================================
// LED
// =====================================================
#define RGB_PIN 48
#define NUMPIXELS 1
Adafruit_NeoPixel pixel(NUMPIXELS, RGB_PIN, NEO_GRB + NEO_KHZ800);

// =====================================================
// BUTTON PINS
// =====================================================
// These are the 3 physical buttons for screen navigation.
//
// BACK  = go back / move up
// ENTER = select / confirm
// NEXT  = move down / next item
//
// NOTE:
// GPIO6 was previously used as BUTTON_PIN for bind.
// From now on, GPIO6 becomes BTN_BACK.
// Binding will later move into the screen menu.
const int BTN_BACK = 6;
const int BTN_ENTER = 46;
// GPIO7 = DO NOT USE
// GPIO46 = ENTER button

const int BTN_NEXT = 8;


// =====================================================
// RECEIVER POWER CONTROL PIN
// =====================================================
// This pin controls receiver power cycling.
// For ELRS bind, the ESP32 can power-cycle the receiver
// several times to force bind mode.
const int RX_POWER_PIN = 5;

// =====================================================
// MULTI RECEIVER GPIO
// =====================================================
const int CROSSFIRE_POWER_PIN = 15;
const int FRSKY_POWER_PIN = 16;

const int CROSSFIRE_BIND_PIN = 17;
const int FRSKY_BIND_PIN = 14;

// =====================================================
// OLD BIND BUTTON PIN
// =====================================================
// Keep this temporarily so the old bind code still compiles.
// Later, we will remove BUTTON_PIN and replace it with
// menu-based bind confirmation.
const int BUTTON_PIN = BTN_BACK;

// =====================================================
// BUTTON ENGINE
// =====================================================
// This section converts raw button reading into clean button events.
//
// Why we need this:
// - Physical buttons can "bounce"
// - One press may accidentally trigger many times
// - This engine makes each press happen only once
//
// Button logic:
// INPUT_PULLUP means:
// - Not pressed = HIGH
// - Pressed     = LOW

bool backPressed = false;
bool enterPressed = false;
bool nextPressed = false;

bool lastBackState = HIGH;
bool lastEnterState = HIGH;
bool lastNextState = HIGH;

unsigned long lastButtonCheck = 0;
const unsigned long BUTTON_DEBOUNCE_MS = 80;

// =====================================================
// BACK BUTTON LONG HOLD
// Short press = move selection up
// Hold 2 sec  = go back / return Home
// =====================================================
bool backHoldActive = false;
bool backLongPressed = false;
unsigned long backHoldStartTime = 0;
const unsigned long BACK_HOLD_MS = 500;

// =====================================================
// BRIGHTNESS HOLD-TO-ADJUST TIMER
// Allows brightness to keep changing while holding
// BACK or NEXT on the brightness page.
// =====================================================
unsigned long lastBrightnessAdjustTime = 0;
const unsigned long BRIGHTNESS_HOLD_REPEAT_MS = 150;


// =====================================================
// READ BUTTONS
// =====================================================
// Call this once inside loop().
// It updates:
// - backPressed
// - enterPressed
// - nextPressed
//
// These variables become true for one loop only.
void readButtons() {

  // Clear old button events first
  backPressed = false;
  enterPressed = false;
  nextPressed = false;

  // Simple debounce timing
  if (millis() - lastButtonCheck < BUTTON_DEBOUNCE_MS) {
    return;
  }

  lastButtonCheck = millis();

  bool backState = digitalRead(BTN_BACK);
  bool enterState = digitalRead(BTN_ENTER);
  bool nextState = digitalRead(BTN_NEXT);

  // =====================================================
  // BACK LONG HOLD DETECTION
  // Hold BACK for 2 sec to trigger back/home action.
  // =====================================================
  backLongPressed = false;

  if (backState == LOW && !backHoldActive) {
    backHoldActive = true;
    backHoldStartTime = millis();
  }

  if (backState == LOW && backHoldActive) {
    if (millis() - backHoldStartTime >= BACK_HOLD_MS) {
      backLongPressed = true;
      backHoldActive = false;
    }
  }

  if (backState == HIGH) {
    backHoldActive = false;
  }

  // Detect new button press only.
  // HIGH -> LOW means button was just pressed.
  if (lastBackState == HIGH && backState == LOW) {
    backPressed = true;
  }

  if (lastEnterState == HIGH && enterState == LOW) {
    enterPressed = true;
  }

  if (lastNextState == HIGH && nextState == LOW) {
    nextPressed = true;
  }

  // =====================================================
  // SCREEN TIMEOUT ACTIVITY TRACKING
  // Any new button press resets the inactivity timer.
  // This prevents the screen from sleeping while user
  // is actively navigating the menu.
  // =====================================================
  if (backPressed || backLongPressed || enterPressed || nextPressed) {
    lastUserActivity = millis();
  }

  // Save current state for next loop
  lastBackState = backState;
  lastEnterState = enterState;
  lastNextState = nextState;
}


// =====================================================
// UI PAGE SYSTEM
// =====================================================
// This tells the firmware which screen is currently showing.
//
// We use page names instead of numbers so the code is readable.
// Example:
// currentPage = PAGE_HOME;
// currentPage = PAGE_MAIN_MENU;

enum UiPage {
  PAGE_HOME,
  PAGE_STICK_MONITOR,
  PAGE_CHANNEL_MONITOR,
  PAGE_RECEIVER_INFO,
  PAGE_PROTOCOL_SELECT,
  PAGE_MAIN_MENU,
  PAGE_BIND_CONFIRM,
  PAGE_BIND_RUNNING,
  PAGE_SETTINGS,
  PAGE_BRIGHTNESS,
  PAGE_SCREEN_TIMEOUT,
  PAGE_AUTO_RETURN,

  // =====================================================
  // FRSKY LINK DETECTION PAGE
  // Lets the user select Internal or CH16 Signal.
  // =====================================================
  PAGE_FRSKY_LINK_MODE,

  PAGE_SYSTEM,
  PAGE_DEVICE_INFO,

  // =====================================================
  // //des SWITCH MAPPING UI PAGES
  //
  // PAGE_SWITCH_MAPPING_MENU:
  // Main switch configuration menu.
  //
  // PAGE_SWITCH_MAPPING_VIEW:
  // Displays all saved assignments for the selected
  // profile and protocol.
  //
  // PAGE_SWITCH_PROFILE_SELECT:
  // Selects the active mapping profile.
  //
  // PAGE_SWITCH_WIZARD:
  // Detects and assigns physical radio channels.
  // =====================================================
  // =====================================================
  // //des SWITCH MAPPING UI PAGES
  //
  // PAGE_SWITCH_MAPPING_MENU:
  // Main switch configuration menu.
  //
  // PAGE_SWITCH_MAPPING_VIEW:
  // Displays saved assignments.
  //
  // PAGE_SWITCH_EDIT_SELECT:
  // Select one logical function to edit.
  //
  // PAGE_SWITCH_EDIT_DETECT:
  // Move a radio switch and assign it to the selected
  // logical function.
  //
  // PAGE_SWITCH_PROFILE_SELECT:
  // Select active profile.
  //
  // PAGE_SWITCH_WIZARD:
  // Full twelve-function setup wizard.
  // =====================================================
  // =====================================================
  // //des SWITCH MAPPING UI PAGES
  // =====================================================
  PAGE_SWITCH_MAPPING_MENU,
  PAGE_SWITCH_MAPPING_VIEW,
  PAGE_SWITCH_EDIT_SELECT,
  PAGE_SWITCH_EDIT_DETECT,

  // =====================================================
  // //des LIVE LOGICAL SWITCH TEST PAGE
  //
  // Shows the final mapped logical switch states:
  //
  // Physical channel
  //        ↓
  // Active profile mapping
  //        ↓
  // Logical function
  //        ↓
  // USB button ON / OFF
  // =====================================================
  PAGE_SWITCH_TEST,

  PAGE_SWITCH_PROFILE_SELECT,
  PAGE_SWITCH_WIZARD
};


UiPage currentPage = PAGE_HOME;
UiPage lastPage = PAGE_HOME;


// =====================================================
// UI REDRAW FLAG
// =====================================================
// screenNeedsRedraw tells the firmware when to redraw the screen.
//
// Why:
// - We should not redraw the TFT every loop
// - Redrawing only when needed makes the screen cleaner
// - It also reduces flicker

bool screenNeedsRedraw = true;

// =====================================================
// PAGE TRANSITION CONTROL
// True only when moving to a different page.
// False for simple menu selection redraws.
// =====================================================
bool usePageTransition = true;

// =====================================================
// STICK MONITOR PAGE REFRESH TIMER
// Only the stick page refreshes fast.
// Home page stays stable with no flicker.
// =====================================================
unsigned long lastStickPageRefresh = 0;

// =====================================================
// //des AUTO SEARCH DOT ANIMATION
//
// Updates only the small dot area.
// The complete screen is not cleared or redrawn.
// =====================================================
unsigned long lastAutoSearchDotUpdate = 0;
uint8_t autoSearchDotStep = 0;

// =====================================================
// CHANNEL MONITOR PAGE REFRESH TIMER
// Only refreshes channel bar areas.
// Does not redraw the full screen.
// =====================================================
unsigned long lastChannelPageRefresh = 0;

// =====================================================
// RECEIVER INFO PAGE REFRESH TIMER
// Updates only the changing values.
// No full screen redraw.
// =====================================================
unsigned long lastReceiverInfoRefresh = 0;

// =====================================================
// TOP STATUS DOT LIVE REFRESH
// Updates only the small dot on top bar.
// =====================================================
unsigned long lastTopStatusRefresh = 0;

// =====================================================
// BIND PAGE LIVE REFRESH TIMER
// Updates bind progress without redrawing whole screen.
// =====================================================
unsigned long lastBindPageRefresh = 0;

// =====================================================
// BIND PAGE LAST DISPLAY STATE
// Prevents redraw flicker by only updating changed text.
// =====================================================
int lastBindDisplayPhase = -99;
bool lastBindDisplayDone = false;
int lastBindDisplayProgress = -1;

// =====================================================
// STICK PAGE STATIC DRAW FLAG
// We draw the full Stick page only once.
// After that, only the stick boxes update.
// =====================================================
bool stickPageDrawn = false;


// =====================================================
// MAIN MENU SYSTEM
// =====================================================
// menuIndex = which menu item is currently selected.
// MAIN_MENU_COUNT = total number of menu items.
//
// BACK  = move selection up
// NEXT  = move selection down
// ENTER = open selected item

int menuIndex = 0;

// =====================================================
// //des SETTINGS MENU INDEX
//
// 0 = Brightness
// 1 = Screen Timeout
// 2 = Auto Select
// 3 = Auto Return
// 4 = FrSky Link Check
// =====================================================
int settingsIndex = 0;
const int SETTINGS_MENU_COUNT = 5;

// =====================================================
// SYSTEM MENU INDEX
// Tracks which System item is selected.
// 0 = Reboot Device
// 1 = Factory Reset
// =====================================================
int systemIndex = 0;
const int SYSTEM_MENU_COUNT = 2;

// =====================================================
// //des SWITCH MAPPING MENU INDEX
//
// 0 = Run full Channel Wizard
// 1 = View saved mapping
// 2 = Edit one logical switch
// 3 = Open live Switch Test
// 4 = Select active profile
// =====================================================
int switchMappingMenuIndex = 0;

const uint8_t SWITCH_MAPPING_MENU_COUNT = 5;


// Temporary profile selection while inside Profile page.
uint8_t switchProfileMenuIndex = 0;

// =====================================================
// //des VIEW MAPPING PAGE STATE
//
// The 240x240 display cannot show all twelve logical
// switch functions at once.
//
// The mapping list is therefore divided into two pages:
//
// List page 0:
// Functions 1-6.
//
// List page 1:
// Functions 7-12.
//
// BACK:
// Previous list page or return to Switch Mapping menu.
//
// NEXT:
// Next list page.
//
// ENTER:
// Change displayed receiver protocol.
// =====================================================
uint8_t switchMappingViewPage = 0;

const uint8_t SWITCH_MAPPING_VIEW_PAGE_COUNT = 2;


// Protocol currently displayed on View Mapping page.
//
// This does not change the device's active receiver.
// It only selects which saved protocol mapping is shown.
// =====================================================
uint8_t switchMappingViewProtocol = RX_PROTOCOL_ELRS;

// =====================================================
// //des SWITCH TEST PAGE RUNTIME STATE
//
// The Switch Test page displays five logical functions at
// one time and scrolls through all twelve functions.
// =====================================================


// Currently highlighted logical function.
//
// 0  = Arm
// 1  = Reset
// ...
// 11 = Function 12
// =====================================================
uint8_t switchTestFunctionIndex =
  SWITCH_FUNCTION_ARM;


// First logical function visible at the top of the list.
uint8_t switchTestListTop = 0;


// Number of logical functions visible at one time.
const uint8_t SWITCH_TEST_VISIBLE_ROWS = 5;


// =====================================================
// //des SWITCH TEST LIVE REFRESH TIMER
//
// The page updates the ON/OFF area every 80 ms without
// redrawing the complete screen.
// =====================================================
unsigned long lastSwitchTestRefresh = 0;

const unsigned long SWITCH_TEST_REFRESH_MS = 80;


// Last USB-style logical button state drawn on screen.
//
// A deliberately impossible initial value forces the first
// live refresh immediately after opening the page.
// =====================================================
uint32_t lastSwitchTestButtons = 0xFFFFFFFFUL;


// Last receiver status drawn in the Switch Test header.
bool lastSwitchTestReceiverConnected = false;


// Used so the first live refresh always updates the header.
bool switchTestLiveStateInitialized = false;

// =====================================================
// //des SWITCH TEST DISPLAY CONTEXT TRACKING
//
// The page uses the currently active profile and protocol.
//
// If Auto Select changes receiver protocol while Switch
// Test is open, the complete page must be redrawn so:
//
// - Protocol header updates
// - Physical channel labels update
// - Logical ON/OFF states remain matched to the labels
// =====================================================
uint8_t lastSwitchTestProtocol =
  0xFF;

uint8_t lastSwitchTestProfile =
  0xFF;

// =====================================================
// //des EDIT ONE SWITCH RUNTIME STATE
//
// This feature edits only one logical simulator function
// without running through the complete twelve-step wizard.
//
// The edit process always uses:
//
// - The currently active mapping profile
// - The currently active and connected receiver protocol
// =====================================================


// Logical function highlighted on the selection page.
//
// 0  = Arm
// 1  = Reset
// 2  = Turtle Mode
// ...
// 11 = Function 12
// =====================================================
uint8_t switchEditFunctionIndex = SWITCH_FUNCTION_ARM;


// First visible logical function on the scrolling list.
//
// The screen shows five items at once.
// =====================================================
uint8_t switchEditListTop = 0;

const uint8_t SWITCH_EDIT_VISIBLE_ROWS = 5;


// Profile being edited.
//
// Captured when Edit One Switch begins so the active
// profile cannot unexpectedly change halfway through.
// =====================================================
uint8_t switchEditProfile = 0;


// Receiver protocol being edited.
//
// Captured from activeProtocol when the user opens the
// detection page.
// =====================================================
uint8_t switchEditProtocol = RX_PROTOCOL_ELRS;


// Candidate physical radio channel detected by movement.
//
// -1 means no channel has been detected.
// =====================================================
int8_t switchEditDetectedChannel =
  SWITCH_CHANNEL_SKIPPED;


// Baseline channel values captured before the user moves
// the desired radio switch.
// =====================================================
uint16_t switchEditBaseline[16] = { 0 };


// Time when channel detection began.
//
// This is used for the short settling period.
// =====================================================
unsigned long switchEditStartTime = 0;


// Prevent repeated detection after one valid physical
// channel has been found.
// =====================================================
bool switchEditMovementLatched = false;

// =====================================================
// //des EDIT ONE SWITCH STABLE CANDIDATE STATE
// =====================================================
int8_t switchEditCandidateChannel =
  SWITCH_CHANNEL_SKIPPED;

uint16_t switchEditCandidateValue = 0;

unsigned long switchEditCandidateStartTime = 0;

// True only while the Move Switch detection page is open.
// =====================================================
bool switchEditActive = false;

// =====================================================
// MENU SCROLL POSITION
// =====================================================
// menuTop is the first menu item currently visible.
//
// Example:
//
// menuTop = 0
// > Bind
//   Protocol
//   Settings
//   System
//
// menuTop = 2
// > Settings
//   System
//   Brightness
//   Timeout
//
// This allows menus longer than the screen.

int menuTop = 0;


// =====================================================
// //des NUMBER OF MAIN MENU ITEMS VISIBLE
//
// Show five Main Menu items at one time.
//
// The Main Menu still contains six total items, so the
// final item remains accessible by scrolling.
//
// Example:
//
// First view:
// Bind Receiver
// RX Protocol
// Switch Mapping
// Settings
// System
//
// After scrolling down:
// RX Protocol
// Switch Mapping
// Settings
// System
// Device Info
// =====================================================
const int MENU_VISIBLE_ITEMS = 5;


// =====================================================
// //des MAIN MENU WITH SWITCH MAPPING
//
// Switch Mapping opens:
//
// - Channel Wizard
// - Profile selection
// =====================================================
const int MAIN_MENU_COUNT = 6;

String mainMenuItems[MAIN_MENU_COUNT] = {
  "Bind Receiver",
  "RX Protocol",
  "Switch Mapping",
  "Settings",
  "System",
  "Device Info"
};

// =====================================================
// //des UPDATE MAIN MENU SCROLL POSITION
//
// Keeps menuIndex inside the visible four-row window.
//
// Moving below the visible area scrolls downward.
//
// Moving above the visible area scrolls upward.
// =====================================================
void updateMainMenuScrollPosition() {

  // Selected item moved above the visible window.
  if (menuIndex < menuTop) {

    menuTop = menuIndex;
  }


  // Selected item moved below the visible window.
  else if (
    menuIndex >= menuTop + MENU_VISIBLE_ITEMS) {

    menuTop =
      menuIndex - MENU_VISIBLE_ITEMS + 1;
  }


  // =====================================================
  // //des LIMIT SCROLL POSITION
  // =====================================================
  int maximumMenuTop =
    MAIN_MENU_COUNT - MENU_VISIBLE_ITEMS;

  if (maximumMenuTop < 0) {
    maximumMenuTop = 0;
  }

  if (menuTop < 0) {
    menuTop = 0;
  }

  if (menuTop > maximumMenuTop) {
    menuTop = maximumMenuTop;
  }
}

// =====================================================
// //des DRAW MAIN MENU VERTICAL SCROLLBAR
//
// Draws a browser-style scrollbar on the right side.
//
// Track:
// Shows the complete scrollable menu area.
//
// Thumb:
// Shows which portion of the menu is currently visible.
//
// Example:
//
// menuTop = 0:
// Thumb appears at the top.
//
// menuTop = 1:
// Thumb moves to the bottom.
//
// The scrollbar is hidden automatically when every menu
// item fits on the screen.
// =====================================================
void drawMainMenuScrollbar() {

  // No scrolling is required when all items are visible.
  if (MAIN_MENU_COUNT <= MENU_VISIBLE_ITEMS) {
    return;
  }


  // =====================================================
  // //des SCROLLBAR POSITION AND SIZE
  // =====================================================
  const int barX = 231;

  const int barY = 64;

  const int barWidth = 4;

  const int barHeight = 124;


  // =====================================================
  // //des DRAW DARK SCROLLBAR TRACK
  // =====================================================
  gfx->fillRoundRect(
    barX,
    barY,
    barWidth,
    barHeight,
    2,
    gfx->color565(45, 45, 45));


  // =====================================================
  // //des CALCULATE THUMB HEIGHT
  //
  // Thumb size represents the percentage of the complete
  // list currently visible.
  //
  // visible items / total items
  //
  // 5 / 6 = approximately 83% of the track.
  // =====================================================
  int thumbHeight =
    (barHeight * MENU_VISIBLE_ITEMS) / MAIN_MENU_COUNT;


  // Keep the thumb visible for larger future menus.
  const int minimumThumbHeight = 18;

  if (thumbHeight < minimumThumbHeight) {
    thumbHeight = minimumThumbHeight;
  }

  if (thumbHeight > barHeight) {
    thumbHeight = barHeight;
  }


  // =====================================================
  // //des CALCULATE THUMB VERTICAL POSITION
  //
  // maximumMenuTop:
  // Maximum scrolling offset.
  //
  // maximumThumbTravel:
  // Available movement distance for the thumb.
  // =====================================================
  int maximumMenuTop =
    MAIN_MENU_COUNT - MENU_VISIBLE_ITEMS;

  int maximumThumbTravel =
    barHeight - thumbHeight;


  int thumbY = barY;

  if (maximumMenuTop > 0) {

    thumbY =
      barY + (maximumThumbTravel * menuTop) / maximumMenuTop;
  }


  // =====================================================
  // //des DRAW ACTIVE SCROLLBAR THUMB
  // =====================================================
  gfx->fillRoundRect(
    barX,
    thumbY,
    barWidth,
    thumbHeight,
    2,
    COLOR_CYAN);
}

// =====================================================
// //des DRAW SCROLLING MAIN MENU
//
// The Main Menu contains more items than can comfortably
// fit above the footer.
//
// Only MENU_VISIBLE_ITEMS rows are drawn at one time.
//
// menuTop:
// Index of the first visible menu item.
//
// menuIndex:
// Currently selected menu item.
//
// Example:
//
// menuTop = 0:
//
// Bind Receiver
// RX Protocol
// Switch Mapping
// Settings
//
// menuTop = 2:
//
// Switch Mapping
// Settings
// System
// Device Info
// =====================================================
void drawMainMenu() {

  gfx->fillScreen(COLOR_BG);
  drawTopBar();


  // =====================================================
  // //des MAIN MENU TITLE
  // =====================================================
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(20, 35);
  gfx->print("Main Menu");


  // =====================================================
  // //des DRAW ONLY VISIBLE MENU ITEMS
  //
  // visibleRow:
  // Screen row from 0 to MENU_VISIBLE_ITEMS - 1.
  //
  // itemIndex:
  // Actual index inside mainMenuItems[].
  // =====================================================
  gfx->setTextSize(2);

  for (
    int visibleRow = 0;
    visibleRow < MENU_VISIBLE_ITEMS;
    visibleRow++) {

    int itemIndex =
      menuTop + visibleRow;

    // Stop if fewer items remain than visible rows.
    if (itemIndex >= MAIN_MENU_COUNT) {
      break;
    }

    // =====================================================
    // //des FIVE-ROW MAIN MENU SPACING
    //
    // Five rows are displayed between the Main Menu title
    // and the footer.
    //
    // Start slightly higher and reduce vertical spacing so
    // the fifth row does not overlap the footer.
    // =====================================================
    int y =
      65 + (visibleRow * 25);


    // ===================================================
    // //des DISABLE BIND AND RX PROTOCOL IN AUTO MODE
    // ===================================================
    bool itemDisabled =
      autoSelectRadioMode && (itemIndex == 0 || itemIndex == 1);


    // ===================================================
    // //des SELECTED MENU ROW
    // ===================================================
    if (itemIndex == menuIndex) {

      if (itemDisabled) {

        gfx->fillRoundRect(
          10,
          y - 4,
          220,
          24,
          5,
          gfx->color565(65, 65, 65));

        gfx->setTextColor(
          gfx->color565(180, 180, 180));

      } else {

        gfx->fillRoundRect(
          10,
          y - 4,
          220,
          24,
          5,
          COLOR_YELLOW);

        gfx->setTextColor(COLOR_BG);
      }

      gfx->setCursor(20, y);
      gfx->print("> ");
    }


    // ===================================================
    // //des UNSELECTED MENU ROW
    // ===================================================
    else {

      gfx->setCursor(20, y);
      gfx->print("  ");

      if (itemDisabled) {

        gfx->setTextColor(
          gfx->color565(110, 110, 110));

      } else {

        gfx->setTextColor(COLOR_WHITE);
      }
    }


    // ===================================================
    // //des DRAW DYNAMIC BIND LABEL
    // ===================================================
    if (itemIndex == 0) {

      if (autoSelectRadioMode) {

        gfx->print("Bind Disabled");

      } else {

        gfx->print("Bind ");
        gfx->print(getActiveProtocolName());
      }
    }


    // ===================================================
    // //des DRAW RX PROTOCOL LABEL
    // ===================================================
    else if (itemIndex == 1) {

      gfx->print("RX Protocol");
    }


    // ===================================================
    // //des DRAW NORMAL MENU LABEL
    // ===================================================
    else {

      gfx->print(
        mainMenuItems[itemIndex]);
    }
  }


  // =====================================================
  // //des DRAW MAIN MENU SCROLL POSITION INDICATOR
  // =====================================================
  drawMainMenuScrollbar();

  drawFooter("BACK", "ENTER", "NEXT");
}

// =====================================================
// FUNCTION DECLARATION
// Tells Arduino this function exists later in the code.
// =====================================================
void drawStickMonitorPage();
void updateStickMonitorLive();

void drawChannelMonitorPage();
void updateChannelMonitorLive();

// =====================================================
// START ELRS BIND
// Starts receiver power-cycle bind sequence.
// This does not block the main loop.
// =====================================================
void startElrsBind() {

  bindActive = true;
  bindDone = false;

  bindCycleCount = 0;
  bindPhase = 0;

  bindLastActionTime = millis();

  // First action: receiver power OFF
  digitalWrite(RX_POWER_PIN, LOW);
}

// =====================================================
// START RECEIVER BIND
// Protocol-aware bind starter.
//
// ELRS:
// - Uses power-cycle bind sequence.
//
// Crossfire / FrSky:
// - Placeholder for now.
// - Later we will trigger bind-button MOSFET control.
// =====================================================
void startReceiverBind() {

  // =====================================================
  // //des BLOCK BIND DURING AUTO PROTOCOL SEARCH
  //
  // While Auto Mode is scanning, activeProtocol changes
  // between ELRS, Crossfire and FrSky every scan cycle.
  //
  // Binding during this period could activate the wrong
  // receiver. Binding is allowed again after Auto Mode
  // has locked onto a valid protocol.
  // =====================================================
  if (autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING) {

    bindActive = false;
    bindDone = false;

    screenNeedsRedraw = true;
    return;
  }

  // ---------------- ELRS BIND ----------------
  if (activeProtocol == RX_PROTOCOL_ELRS) {
    startElrsBind();
  }

  // ---------------- CROSSFIRE BIND ----------------
  // Crossfire enters bind mode by short pressing the bind button
  // while the receiver is already powered ON.
  else if (activeProtocol == RX_PROTOCOL_CROSSFIRE) {

    bindActive = true;
    bindDone = false;
    bindButtonPhase = 10;
    bindButtonStartTime = millis();

    // Make sure Crossfire receiver stays ON
    digitalWrite(CROSSFIRE_POWER_PIN, HIGH);

    // Click bind button
    digitalWrite(CROSSFIRE_BIND_PIN, HIGH);
  }

  // ---------------- FRSKY BIND ----------------
  else if (activeProtocol == RX_PROTOCOL_FRSKY) {

    bindActive = true;
    bindDone = false;
    bindButtonPhase = 0;
    bindButtonStartTime = millis();

    // Power OFF first
    digitalWrite(FRSKY_BIND_PIN, LOW);
    digitalWrite(FRSKY_POWER_PIN, LOW);
  }
}

// =====================================================
// SELECT ACTIVE RECEIVER POWER
// Powers ON only the selected receiver.
// =====================================================
void updateReceiverPower() {

  // Do not switch receiver power during bind sequence
  if (bindActive) return;

  // Turn everything OFF first
  digitalWrite(RX_POWER_PIN, LOW);
  digitalWrite(CROSSFIRE_POWER_PIN, LOW);
  digitalWrite(FRSKY_POWER_PIN, LOW);

  delay(50);

  switch (activeProtocol) {

    case RX_PROTOCOL_ELRS:
      digitalWrite(RX_POWER_PIN, HIGH);
      break;

    case RX_PROTOCOL_CROSSFIRE:
      digitalWrite(CROSSFIRE_POWER_PIN, HIGH);
      break;

    case RX_PROTOCOL_FRSKY:
      digitalWrite(FRSKY_POWER_PIN, HIGH);
      break;
  }
}

// =====================================================
// //des POWER ON ALL RECEIVERS FOR AUTO SEARCH
//
// During Auto Search:
// - ELRS receiver is ON.
// - Crossfire receiver is ON.
// - FrSky receiver is ON.
//
// Bind MOSFETs remain OFF.
// =====================================================
void powerAllReceivers() {

  if (bindActive) return;

  // Make sure receiver bind controls are not active.
  digitalWrite(CROSSFIRE_BIND_PIN, LOW);
  digitalWrite(FRSKY_BIND_PIN, LOW);

  digitalWrite(RX_POWER_PIN, HIGH);
  digitalWrite(CROSSFIRE_POWER_PIN, HIGH);
  digitalWrite(FRSKY_POWER_PIN, HIGH);
}

// =====================================================
// //des UPDATE AUTO SEARCH ELRS PERIODIC REBOOT
//
// Prevents ELRS from entering Wi-Fi mode during a long
// automatic protocol search.
//
// Reboot sequence:
//
// 1. Auto Search scans normally for 50 seconds.
// 2. Only the ELRS receiver is powered off.
// 3. Crossfire and FrSky remain powered and searchable.
// 4. After 500 ms, ELRS is powered on again.
// 5. The next 50-second timer begins.
//
// This is non-blocking. No delay() is used.
// =====================================================
void updateAutoSearchElrsReboot() {

  // Only operate while Auto Mode is actively searching.
  if (!autoSelectRadioMode || autoSearchState != AUTO_SEARCH_SCANNING || bindActive) {

    // Ensure ELRS is not accidentally left powered off.
    if (autoSearchElrsRebootActive) {
      digitalWrite(RX_POWER_PIN, HIGH);
    }

    autoSearchElrsRebootActive = false;
    autoSearchElrsPowerOffTime = 0;

    return;
  }

  // =====================================================
  // //des ELRS IS CURRENTLY POWERED OFF
  // =====================================================
  if (autoSearchElrsRebootActive) {

    // Keep ELRS off until the reboot off-time has elapsed.
    if (millis() - autoSearchElrsPowerOffTime >= AUTO_SEARCH_ELRS_POWER_OFF_MS) {

      // Power ELRS back on.
      digitalWrite(RX_POWER_PIN, HIGH);

      autoSearchElrsRebootActive = false;
      autoSearchElrsPowerOffTime = 0;

      // Begin a fresh 50-second interval.
      autoSearchElrsRebootTimer = millis();

      // If Auto Search is currently listening to ELRS,
      // discard any incomplete or stale CRSF data.
      if (autoSearchProtocol == RX_PROTOCOL_ELRS) {

        receiverConnected = false;
        channelDataReady = false;

        linkQuality = 0;
        displayLQ = 0;

        lastGoodFrame = millis();

        // Restart the ELRS UART input cleanly.
        startReceiverUART();

        // Allow the ELRS receiver time to boot before
        // accepting connection data.
        autoSearchIgnoreUntil =
          millis() + AUTO_SEARCH_SETTLE_TIME_MS;

        // Restart this ELRS scan period.
        autoSearchProtocolStartTime = millis();
      }
    }

    return;
  }

  // =====================================================
  // //des START ELRS REBOOT AFTER 50 SECONDS
  // =====================================================
  if (millis() - autoSearchElrsRebootTimer >= AUTO_SEARCH_ELRS_REBOOT_INTERVAL_MS) {

    // Power off only the ELRS receiver.
    // Crossfire and FrSky remain powered.
    digitalWrite(RX_POWER_PIN, LOW);

    autoSearchElrsRebootActive = true;
    autoSearchElrsPowerOffTime = millis();

    // Clear ELRS connection data if ELRS is currently
    // being inspected by Auto Search.
    if (autoSearchProtocol == RX_PROTOCOL_ELRS) {

      receiverConnected = false;
      channelDataReady = false;

      linkQuality = 0;
      displayLQ = 0;
    }
  }
}

// =====================================================
// UPDATE ELRS BIND
// Runs the bind power cycle without delay().
// OFF -> ON counts as one cycle.
// =====================================================
void updateElrsBind() {

  if (!bindActive) return;

  // Only ELRS should use this power-cycle bind updater
  if (activeProtocol != RX_PROTOCOL_ELRS) return;

  // ---------------- OFF PHASE ----------------
  if (bindPhase == 0) {

    if (millis() - bindLastActionTime >= BIND_OFF_MS) {

      // Turn receiver ON
      digitalWrite(RX_POWER_PIN, HIGH);

      bindPhase = 1;
      bindLastActionTime = millis();
    }
  }

  // ---------------- ON PHASE ----------------
  else if (bindPhase == 1) {

    if (millis() - bindLastActionTime >= BIND_ON_MS) {

      bindCycleCount++;

      // If more cycles needed, turn OFF again
      if (bindCycleCount < ELRS_BIND_CYCLES) {
        digitalWrite(RX_POWER_PIN, LOW);
        bindPhase = 0;
        bindLastActionTime = millis();
      }

      // Bind sequence finished
      else {
        digitalWrite(RX_POWER_PIN, HIGH);

        bindActive = false;
        bindDone = true;
        bindDoneTime = millis();
      }
    }
  }
}

// =====================================================
// UPDATE BIND BUTTON MOSFET
// Used for Crossfire and FrSky.
// Sequence:
// 1. Power OFF receiver
// 2. Wait full power-off time
// 3. Hold bind button
// 4. Power ON receiver while bind is held
// 5. Release bind button
// =====================================================
void updateBindButtonMosfet() {

  if (!bindActive) return;

  // ELRS uses separate power-cycle bind
  if (activeProtocol == RX_PROTOCOL_ELRS) return;

  // ---------------- CROSSFIRE SHORT CLICK ----------------
  // Crossfire bind = short press bind button while receiver is ON.
  if (activeProtocol == RX_PROTOCOL_CROSSFIRE) {

    if (bindButtonPhase == 10) {

      if (millis() - bindButtonStartTime >= CROSSFIRE_BIND_CLICK_MS) {

        digitalWrite(CROSSFIRE_BIND_PIN, LOW);

        bindActive = false;
        bindDone = true;
        bindDoneTime = millis();
        screenNeedsRedraw = true;
      }
    }

    return;
  }

  // ---------------- PHASE 0 ----------------
  // Receiver OFF. Bind button NOT held yet.
  if (bindButtonPhase == 0) {

    if (millis() - bindButtonStartTime >= FRSKY_POWER_OFF_MS) {

      // Now hold bind button
      if (activeProtocol == RX_PROTOCOL_CROSSFIRE) {
        digitalWrite(CROSSFIRE_BIND_PIN, HIGH);
      } else if (activeProtocol == RX_PROTOCOL_FRSKY) {
        digitalWrite(FRSKY_BIND_PIN, HIGH);
      }

      bindButtonPhase = 1;
      bindButtonStartTime = millis();
    }
  }

  // ---------------- PHASE 1 ----------------
  // Bind button held. Receiver still OFF.
  else if (bindButtonPhase == 1) {

    if (millis() - bindButtonStartTime >= FRSKY_PRE_HOLD_MS) {

      // Power receiver ON while bind is held
      if (activeProtocol == RX_PROTOCOL_CROSSFIRE) {
        digitalWrite(CROSSFIRE_POWER_PIN, HIGH);
      } else if (activeProtocol == RX_PROTOCOL_FRSKY) {

        // Power ON FrSky receiver
        digitalWrite(FRSKY_POWER_PIN, HIGH);

        // Force bind button to remain held after power-on
        digitalWrite(FRSKY_BIND_PIN, HIGH);
      }

      bindButtonPhase = 2;
      bindButtonStartTime = millis();
    }
  }

  // ---------------- PHASE 2 ----------------
  // Receiver ON. Bind button still held.
  else if (bindButtonPhase == 2) {

    // Keep FrSky bind held while receiver is already powered ON
    if (activeProtocol == RX_PROTOCOL_FRSKY) {
      digitalWrite(FRSKY_BIND_PIN, HIGH);
    }

    if (millis() - bindButtonStartTime >= FRSKY_HOLD_AFTER_POWER_ON_MS) {

      // Release bind button only.
      // Do NOT call updateReceiverPower() here,
      // because that power-cycles the receiver and exits bind mode.
      digitalWrite(CROSSFIRE_BIND_PIN, LOW);
      digitalWrite(FRSKY_BIND_PIN, LOW);

      bindActive = false;
      bindDone = true;
      bindDoneTime = millis();
    }
  }
}

// =====================================================
// DRAW BIND RUNNING PAGE
// Static layout only.
// Live progress is updated by updateBindRunningLive().
// =====================================================
void drawBindRunningPage() {

  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(25, 45);
  gfx->print(getActiveProtocolName());
  gfx->print(" Bind");

  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(38, 82);
  gfx->print("Please wait...");

  // Progress bar outline
  gfx->drawRoundRect(35, 115, 170, 14, 4, COLOR_WHITE);

  drawFooter("MENU", "", "");

  updateBindRunningLive();
}

// =====================================================
// UPDATE BIND RUNNING LIVE
// Updates only progress/status areas.
// Prevents full-screen flicker.
// =====================================================
void updateBindRunningLive() {

  // ---------------- STATUS TEXT UPDATE ONLY IF CHANGED ----------------
  if (bindButtonPhase != lastBindDisplayPhase || bindDone != lastBindDisplayDone) {

    gfx->fillRect(30, 78, 180, 22, COLOR_BG);

    gfx->setTextSize(1);

    if (bindDone) {
      gfx->setTextColor(COLOR_GREEN);
      gfx->setCursor(58, 82);
      gfx->print("Bind sequence done");
    } else {
      gfx->setTextColor(COLOR_YELLOW);

      if (activeProtocol == RX_PROTOCOL_ELRS) {
        gfx->setCursor(48, 82);
        gfx->print("Power cycling receiver");
      } else if (activeProtocol == RX_PROTOCOL_CROSSFIRE) {
        gfx->setCursor(50, 82);
        gfx->print("Clicking bind button");
      } else if (activeProtocol == RX_PROTOCOL_FRSKY) {

        if (bindButtonPhase == 0) {
          gfx->setCursor(70, 82);
          gfx->print("Powering off");
        } else if (bindButtonPhase == 1) {
          gfx->setCursor(60, 82);
          gfx->print("Holding button");
        } else if (bindButtonPhase == 2) {
          gfx->setCursor(45, 82);
          gfx->print("Power on + hold");
        }
      }
    }

    lastBindDisplayPhase = bindButtonPhase;
    lastBindDisplayDone = bindDone;
  }


  int progress = 0;

  if (bindDone) {
    progress = 164;
  } else {
    if (activeProtocol == RX_PROTOCOL_ELRS) {
      progress = map(bindCycleCount, 0, ELRS_BIND_CYCLES, 0, 164);
    } else if (activeProtocol == RX_PROTOCOL_CROSSFIRE) {
      unsigned long elapsed = millis() - bindButtonStartTime;
      progress = map(elapsed, 0, CROSSFIRE_BIND_CLICK_MS, 0, 164);
    } else if (activeProtocol == RX_PROTOCOL_FRSKY) {
      unsigned long elapsed = millis() - bindButtonStartTime;

      unsigned long phaseTotal = FRSKY_POWER_OFF_MS;

      if (bindButtonPhase == 1) {
        phaseTotal = FRSKY_PRE_HOLD_MS;
      } else if (bindButtonPhase == 2) {
        phaseTotal = FRSKY_HOLD_AFTER_POWER_ON_MS;
      }

      progress = map(elapsed, 0, phaseTotal, 0, 164);
    }
  }

  if (progress < 0) progress = 0;
  if (progress > 164) progress = 164;

  if (progress != lastBindDisplayProgress) {
    gfx->fillRect(38, 118, 164, 8, COLOR_BG);
    gfx->fillRoundRect(38, 118, progress, 8, 3, COLOR_GREEN);
    lastBindDisplayProgress = progress;
  }

  // ---------------- CLEAR DETAIL TEXT ----------------
  gfx->fillRect(40, 142, 160, 38, COLOR_BG);

  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);

  if (activeProtocol == RX_PROTOCOL_ELRS) {
    gfx->setCursor(82, 145);
    gfx->print("Cycle ");
    gfx->print(bindCycleCount);
    gfx->print("/");
    gfx->print(ELRS_BIND_CYCLES);
  } else {
    gfx->setCursor(75, 145);

    if (bindButtonPhase == 10) {
      gfx->print("Bind Click");
    } else if (bindButtonPhase == 0) {
      gfx->print("Power Off");
    } else if (bindButtonPhase == 1) {
      gfx->print("Button Hold");
    } else if (bindButtonPhase == 2) {
      gfx->print("Power On");
    }
  }

  if (bindDone) {
    gfx->setTextColor(COLOR_GREEN);
    gfx->setCursor(65, 168);
    gfx->print("Returning Home...");
  }
}

// =====================================================
// DRAW BRIGHTNESS PAGE
// Static layout for brightness setting.
// BACK lowers brightness.
// NEXT raises brightness.
// ENTER saves brightness.
// =====================================================
void drawBrightnessPage() {
  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  // ---------------- PAGE TITLE ----------------
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(35, 35);
  gfx->print("Brightness");

  // ---------------- HELP TEXT ----------------
  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(38, 68);
  gfx->print("Adjust screen backlight");

  // ---------------- BAR OUTLINE ----------------
  gfx->drawRoundRect(30, 135, 180, 18, 5, COLOR_WHITE);

  // ---------------- DIM / BRIGHT LABELS ----------------
  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(32, 160);
  gfx->print("DIM");

  gfx->setCursor(170, 160);
  gfx->print("BRIGHT");

  updateBrightnessValue();

  drawFooter("LOW", "SAVE", "HIGH");
}

// =====================================================
// UPDATE BRIGHTNESS VALUE
// Updates only the brightness percent and bar area.
// Uses BRIGHTNESS_MIN / BRIGHTNESS_MAX so the percentage
// matches the real adjustable range.
// =====================================================
void updateBrightnessValue() {

  // ---------------- APPLY BRIGHTNESS ----------------
  ledcWrite(TFT_BL, screenBrightness);

  // ---------------- CLEAR VALUE AREA ----------------
  gfx->fillRect(40, 90, 160, 35, COLOR_BG);
  gfx->fillRect(33, 138, 174, 12, COLOR_BG);

  // ---------------- CALCULATE DISPLAY VALUES ----------------
  int percent = map(screenBrightness, BRIGHTNESS_MIN, BRIGHTNESS_MAX, 0, 100);
  int barW = map(screenBrightness, BRIGHTNESS_MIN, BRIGHTNESS_MAX, 0, 174);

  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;

  if (barW < 0) barW = 0;
  if (barW > 174) barW = 174;

  // ---------------- BIG PERCENT TEXT ----------------
  gfx->setTextSize(3);
  gfx->setTextColor(COLOR_CYAN);

  if (percent < 10) {
    gfx->setCursor(85, 92);
  } else if (percent < 100) {
    gfx->setCursor(73, 92);
  } else {
    gfx->setCursor(61, 92);
  }

  gfx->print(percent);
  gfx->print("%");

  // ---------------- SMOOTH BAR FILL ----------------
  gfx->fillRoundRect(33, 138, barW, 12, 4, COLOR_GREEN);
}

// =====================================================
// DRAW SCREEN TIMEOUT PAGE
// Static layout for screen timeout setting.
// BACK returns to Settings.
// NEXT changes timeout option.
// ENTER saves timeout setting.
// =====================================================
void drawScreenTimeoutPage() {
  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  // ---------------- PAGE TITLE ----------------
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(25, 35);
  gfx->print("Screen Timeout");

  // ---------------- HELP TEXT ----------------
  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(33, 68);
  gfx->print("Auto sleep after inactivity");

  // ---------------- VALUE BOX ----------------
  gfx->drawRoundRect(35, 105, 170, 45, 8, COLOR_WHITE);

  updateScreenTimeoutValue();

  // ---------------- FOOTER ----------------
  drawFooter("BACK", "SAVE", "NEXT");
}


// =====================================================
// UPDATE SCREEN TIMEOUT VALUE
// Updates only the selected timeout value area.
// This keeps the page clean and avoids full redraw.
// =====================================================
void updateScreenTimeoutValue() {

  // ---------------- CLEAR VALUE AREA ----------------
  gfx->fillRect(45, 115, 150, 25, COLOR_BG);

  // ---------------- SELECTED VALUE ----------------
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_CYAN);

  // Simple center alignment for common label length
  if (timeoutIndex == 0) {
    gfx->setCursor(85, 120);  // Never
  } else {
    gfx->setCursor(80, 120);
  }

  gfx->print(timeoutLabels[timeoutIndex]);
}


// =====================================================
// //des DRAW AUTO RETURN PAGE
//
// Lets the user select how long the UI may remain idle
// before returning automatically to the Home screen.
//
// BACK  = return to Settings without saving
// ENTER = save selected value
// NEXT  = change selected timeout
// =====================================================
void drawAutoReturnPage() {

  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  // ---------------- PAGE TITLE ----------------
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(35, 35);
  gfx->print("Auto Return");

  // ---------------- HELP TEXT ----------------
  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(28, 68);
  gfx->print("Return Home after inactivity");

  // ---------------- VALUE BOX ----------------
  gfx->drawRoundRect(
    35,
    105,
    170,
    45,
    8,
    COLOR_WHITE);

  updateAutoReturnValue();

  // ---------------- FOOTER ----------------
  drawFooter("BACK", "SAVE", "NEXT");
}


// =====================================================
// //des UPDATE AUTO RETURN VALUE
//
// Clears and redraws only the value inside the selection
// box. This avoids a full-screen redraw when NEXT changes
// the selected timeout.
// =====================================================
void updateAutoReturnValue() {

  // Clear only the value area.
  gfx->fillRect(
    45,
    115,
    150,
    25,
    COLOR_BG);

  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_CYAN);

  // Approximate centre position for each label.
  if (autoReturnIndex == 0) {
    gfx->setCursor(100, 120);  // OFF
  } else {
    gfx->setCursor(80, 120);
  }

  gfx->print(autoReturnLabels[autoReturnIndex]);
}


// =====================================================
// FADE SCREEN TO SLEEP
// Smoothly reduces TFT backlight from current brightness
// down to 0, then marks the screen as sleeping.
// =====================================================
void fadeScreenToSleep() {

  // Do nothing if already sleeping
  if (screenSleeping) return;

  // Fade from current brightness down to black
  for (int b = screenBrightness; b >= SCREEN_SLEEP_BRIGHTNESS; b -= 5) {
    ledcWrite(TFT_BL, b);
    delay(8);
  }

  // Keep a very dim backlight
  ledcWrite(TFT_BL, SCREEN_SLEEP_BRIGHTNESS);

  screenSleeping = true;
}


// =====================================================
// WAKE SCREEN
// Redraws UI while backlight is still dim,
// then fades up smoothly.
// This prevents one-frame flicker on wake.
// =====================================================
void wakeScreen() {

  if (!screenSleeping) return;

  // Keep screen dim while preparing UI
  ledcWrite(TFT_BL, SCREEN_SLEEP_BRIGHTNESS);

  // Mark awake before redraw
  screenSleeping = false;

  // Redraw current page while screen is still dim
  drawCurrentPage();

  // Smooth fade back to saved brightness
  for (int b = SCREEN_SLEEP_BRIGHTNESS; b <= screenBrightness; b += 5) {
    ledcWrite(TFT_BL, b);
    delay(6);
  }

  // Ensure final brightness
  ledcWrite(TFT_BL, screenBrightness);

  screenNeedsRedraw = false;
  lastUserActivity = millis();
}

// =====================================================
// PAGE TRANSITION FADE
// Adds a short premium fade effect when changing pages.
// This only affects the TFT backlight, not the UI content.
// It keeps the device feeling smooth without heavy graphics.
// =====================================================
void pageTransitionFade() {

  // Do not animate if screen is sleeping
  if (screenSleeping) return;

  // Fade down slightly
  for (int b = screenBrightness; b >= 60; b -= 20) {
    ledcWrite(TFT_BL, b);
    delay(6);
  }

  // Small pause before redraw
  delay(20);
}

// =====================================================
// PAGE TRANSITION RESTORE
// Restores the TFT backlight after a page redraw.
// Uses saved brightness setting.
// =====================================================
void pageTransitionRestore() {

  // Do not animate if screen is sleeping
  if (screenSleeping) return;

  // Fade back to saved brightness
  for (int b = 60; b <= screenBrightness; b += 20) {
    ledcWrite(TFT_BL, b);
    delay(6);
  }

  // Ensure exact final brightness
  ledcWrite(TFT_BL, screenBrightness);
}

// =====================================================
// DRAW SYSTEM PAGE
// Shows device-level system actions.
// BACK returns to Main Menu.
// NEXT moves selection.
// ENTER runs selected system function.
// =====================================================
void drawSystemPage() {
  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(55, 35);
  gfx->print("System");

  String systemItems[SYSTEM_MENU_COUNT] = {
    "Reboot",
    "Factory Reset"
  };

  gfx->setTextSize(2);

  for (int i = 0; i < SYSTEM_MENU_COUNT; i++) {
    int y = 82 + (i * 36);

    if (i == systemIndex) {
      gfx->fillRoundRect(15, y - 4, 210, 28, 5, COLOR_YELLOW);
      gfx->setTextColor(COLOR_BG);
      gfx->setCursor(25, y + 3);
      gfx->print("> ");
      gfx->print(systemItems[i]);
    } else {
      gfx->setTextColor(COLOR_WHITE);
      gfx->setCursor(25, y + 3);
      gfx->print("  ");
      gfx->print(systemItems[i]);
    }
  }

  drawFooter("BACK", "ENTER", "NEXT");
}


// =====================================================
// FACTORY RESET SETTINGS
// Clears saved user settings from ESP32 flash.
// After reset, brightness and timeout return to default.
// =====================================================
void factoryResetSettings() {
  prefs.begin("ak_settings", false);
  prefs.clear();
  prefs.end();

  // =====================================================
  // //des FACTORY RESET SWITCH PROFILES
  //
  // Switch mappings use a separate Preferences namespace,
  // so it must also be cleared.
  // =====================================================
  prefs.begin("ak_switches", false);
  prefs.clear();
  prefs.end();

  activeSwitchProfile = 0;
  loadDefaultSwitchMappings();

  screenBrightness = 200;
  timeoutIndex = 2;

  // =====================================================
  // //des RESET AUTO SELECT RADIO MODE
  // Factory reset returns to normal Manual Mode.
  // =====================================================
  autoSelectRadioMode = false;

  // =====================================================
  // RESET FRSKY LINK DETECTION
  // Factory default returns to Internal mode.
  // =====================================================
  frskyLinkMode = FRSKY_LINK_INTERNAL;
  frskyLinkMenuIndex = FRSKY_LINK_INTERNAL;

  ledcWrite(TFT_BL, screenBrightness);
}

// =====================================================
// DRAW DEVICE INFO PAGE
// Shows product, firmware, hardware and connection details.
// Values like DEVICE_NAME / FW_VERSION / HARDWARE_MODEL
// are controlled from the top of the code.
// =====================================================
void drawDeviceInfoPage() {
  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(35, 32);
  gfx->print("Device Info");

  // ---------------- DEVICE NAME ----------------
  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(20, 65);
  gfx->print("Device");

  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(115, 65);
  gfx->print(DEVICE_NAME);

  // ---------------- FIRMWARE VERSION ----------------
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(20, 85);
  gfx->print("Firmware");

  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(115, 85);
  gfx->print(FW_VERSION);

  // ---------------- HARDWARE MODEL ----------------
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(20, 105);
  gfx->print("Hardware");

  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(115, 105);
  gfx->print(HARDWARE_MODEL);

  // ---------------- DISPLAY ----------------
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(20, 125);
  gfx->print("Display");

  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(115, 125);
  gfx->print("240x240 IPS");

  // ---------------- USB MODE ----------------
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(20, 145);
  gfx->print("USB Mode");

  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(115, 145);
  gfx->print("HID Gamepad");

  // ---------------- RECEIVER ----------------
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(20, 165);
  gfx->print("Receiver");

  // =====================================================
  // ACTIVE RECEIVER PROTOCOL
  // Shows selected receiver protocol from Protocol Engine.
  // =====================================================
  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(115, 165);
  // =====================================================
  // SAFE ACTIVE RECEIVER PROTOCOL NAME
  // Uses helper function to avoid invalid array access.
  // =====================================================
  gfx->print(getActiveProtocolName());

  // ---------------- FOOTER ----------------
  drawFooter("BACK", "", "");
}

// =====================================================
// DRAW SETTINGS PAGE
//
// Settings:
// 0 = Brightness
// 1 = Timeout
// 2 = FrSky Link Check
//
// FrSky Link Check remains visible even when another
// receiver protocol is selected. This allows the user
// to prepare the setting before switching to FrSky.
// =====================================================
// =====================================================
// //des DRAW SETTINGS PAGE
//
// Uses separate left-side labels and right-side values.
//
// This prevents:
// - "OFF" wrapping into two lines.
// - FrSky mode text overlapping the selected menu row.
// - Long menu labels extending outside the highlight box.
//
// Menu layout:
// 0 = Brightness
// 1 = Timeout
// 2 = Auto Select
// 3 = FrSky Link
// =====================================================
void drawSettingsPage() {
  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  // =====================================================
  // PAGE TITLE
  // =====================================================
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(35, 35);
  gfx->print("Settings");

  // =====================================================
  // SETTINGS LABELS
  //
  // Do not include ON/OFF inside the Auto Select label.
  // The current value is drawn separately on the right.
  // =====================================================
  const char *settingsItems[SETTINGS_MENU_COUNT] = {
    "Brightness",
    "Timeout",
    "Auto Select",
    "Auto Return",
    "FrSky Link"
  };
  // =====================================================
  // //des FIVE COMPACT SETTINGS ROWS
  //
  // Five rows must fit above the information area.
  // =====================================================
  const int firstRowY = 60;
  const int rowSpacing = 25;

  for (int i = 0; i < SETTINGS_MENU_COUNT; i++) {

    int y = firstRowY + (i * rowSpacing);

    // =====================================================
    // SELECTED ROW BACKGROUND
    // =====================================================
    if (i == settingsIndex) {
      gfx->fillRoundRect(
        15,
        y - 3,
        210,
        25,
        5,
        COLOR_YELLOW);

      gfx->setTextColor(COLOR_BG);
    } else {
      gfx->setTextColor(COLOR_WHITE);
    }

    // =====================================================
    // LEFT-SIDE MENU LABEL
    // =====================================================
    gfx->setTextSize(2);
    gfx->setCursor(23, y + 2);

    if (i == settingsIndex) {
      gfx->print(">");
    } else {
      gfx->print(" ");
    }

    gfx->setCursor(43, y + 2);
    gfx->print(settingsItems[i]);

    // =====================================================
    // AUTO SELECT ON/OFF VALUE
    //
    // Drawn separately at text size 1 so it cannot wrap.
    // =====================================================
    if (i == 2) {

      if (i == settingsIndex) {
        gfx->setTextColor(COLOR_BG);
      } else {
        gfx->setTextColor(
          autoSelectRadioMode ? COLOR_GREEN : COLOR_WHITE);
      }

      gfx->setTextSize(1);

      if (autoSelectRadioMode) {
        gfx->setCursor(199, y + 6);
        gfx->print("ON");
      } else {
        gfx->setCursor(193, y + 6);
        gfx->print("OFF");
      }
    }
  }

  // =====================================================
  // BOTTOM INFORMATION AREA
  //
  // The menu rows finish above this area.
  // Clear it first so previous information cannot remain.
  // =====================================================
  gfx->fillRect(15, 184, 210, 22, COLOR_BG);

  // =====================================================
  // SHOW CURRENT FRSKY LINK MODE
  //
  // FrSky Link is now settings item number 3.
  // This text is below the menu instead of on top of it.
  // =====================================================
  if (settingsIndex == 4) {

    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_CYAN);
    gfx->setCursor(25, 188);

    gfx->print("Mode: ");
    gfx->print(frskyLinkModeLabels[frskyLinkMode]);
  }

  // =====================================================
  // SHOW AUTO SELECT INFORMATION
  // =====================================================
  else if (settingsIndex == 2) {

    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_CYAN);
    gfx->setCursor(25, 188);

    if (autoSelectRadioMode) {
      gfx->print("Automatic protocol detection enabled");
    } else {
      gfx->print("Manual protocol selection enabled");
    }
  }

  // =====================================================
  // //des SHOW AUTO RETURN INFORMATION
  // =====================================================
  else if (settingsIndex == 3) {

    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_CYAN);
    gfx->setCursor(25, 188);

    gfx->print("Return Home: ");
    gfx->print(autoReturnLabels[autoReturnIndex]);
  }

  drawFooter("BACK", "ENTER", "NEXT");
}

// =====================================================
// DRAW FRSKY LINK MODE PAGE
//
// Internal:
// Uses the SBUS packet failsafe flag.
//
// CH16 Signal:
// Uses Channel 16 as the RF connection indicator.
// CH16 above threshold = Connected.
// CH16 below threshold = Disconnected.
// =====================================================
void drawFrSkyLinkModePage() {
  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(22, 34);
  gfx->print("FrSky Link");

  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(22, 58);
  gfx->print("Connection detection");

  const int optionY[FRSKY_LINK_MODE_COUNT] = {
    88,
    128
  };

  for (int i = 0; i < FRSKY_LINK_MODE_COUNT; i++) {
    int y = optionY[i];

    if (i == frskyLinkMenuIndex) {
      gfx->fillRoundRect(15, y - 6, 210, 30, 5, COLOR_YELLOW);

      gfx->setTextSize(2);
      gfx->setTextColor(COLOR_BG);
      gfx->setCursor(25, y);
      gfx->print("> ");
      gfx->print(frskyLinkModeLabels[i]);
    } else {
      gfx->setTextSize(2);
      gfx->setTextColor(COLOR_WHITE);
      gfx->setCursor(25, y);
      gfx->print("  ");
      gfx->print(frskyLinkModeLabels[i]);
    }
  }

  // =====================================================
  // MODE DESCRIPTION
  // Gives the user a short explanation of the selected mode.
  // =====================================================
  gfx->fillRect(15, 164, 210, 36, COLOR_BG);
  gfx->setTextSize(1);

  if (frskyLinkMenuIndex == FRSKY_LINK_INTERNAL) {
    gfx->setTextColor(COLOR_GREEN);
    gfx->setCursor(20, 168);
    gfx->print("Uses SBUS failsafe flag");

    gfx->setTextColor(COLOR_WHITE);
    gfx->setCursor(20, 182);
    gfx->print("Best for FrSky R-XSR");
  } else {
    gfx->setTextColor(COLOR_GREEN);
    gfx->setCursor(20, 168);
    gfx->print("CH16 low = disconnected");

    gfx->setTextColor(COLOR_WHITE);
    gfx->setCursor(20, 182);
    gfx->print("For AC900-style RX");
    // =====================================================
    // SHOW LIVE CH16 VALUE
    // Helpful for checking whether the receiver provides
    // a usable CH16 link or RSSI signal.
    // =====================================================
    gfx->setTextColor(COLOR_CYAN);
    gfx->setCursor(20, 196);
    gfx->print("CH16: ");
    gfx->print(crsfChannels[15]);
  }

  drawFooter("BACK", "SAVE", "NEXT");
}



// =====================================================
// //des UPDATE AUTO SEARCH DOTS WITHOUT FULL REDRAW
//
// Only clears and redraws a small rectangle containing
// the animated dots.
//
// This avoids fillScreen() and prevents TFT flickering.
// =====================================================
void updateAutoSearchDots() {

  // Only animate on the Home screen.
  if (currentPage != PAGE_HOME) {
    return;
  }

  // Only animate while Auto Search is actively scanning.
  if (!autoSelectRadioMode || autoSearchState != AUTO_SEARCH_SCANNING) {
    return;
  }

  // Update once every 450 milliseconds.
  if (millis() - lastAutoSearchDotUpdate < 450) {
    return;
  }

  lastAutoSearchDotUpdate = millis();

  // Cycle through:
  // no dots -> one dot -> two dots -> three dots.
  autoSearchDotStep++;

  if (autoSearchDotStep > 3) {
    autoSearchDotStep = 0;
  }

  // =====================================================
  // //des CLEAR ONLY THE SMALL DOT AREA
  // =====================================================
  gfx->fillRect(
    150,
    108,
    30,
    14,
    COLOR_BG);

  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(150, 112);

  for (uint8_t i = 0; i < autoSearchDotStep; i++) {
    gfx->print(".");
  }
}

// =====================================================
// //des DRAW SWITCH MAPPING MENU
// =====================================================
void drawSwitchMappingMenu() {

  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(24, 32);
  gfx->print("Switch Mapping");

  // =====================================================
  // //des SWITCH MAPPING MENU ITEMS
  // =====================================================
  const char *items[SWITCH_MAPPING_MENU_COUNT] = {
    "Channel Wizard",
    "View Mapping",
    "Edit One Switch",
    "Switch Test",
    "Select Profile"
  };

  for (uint8_t i = 0;
       i < SWITCH_MAPPING_MENU_COUNT;
       i++) {

    // =====================================================
    // //des FIVE-ITEM SWITCH MAPPING MENU SPACING
    //
    // Five items are fitted above the profile/protocol status
    // area.
    //
    // Row positions:
    //
    // 55, 79, 103, 127, 151
    // =====================================================
    int y = 55 + (i * 24);

    if (i == switchMappingMenuIndex) {

      gfx->fillRoundRect(
        15,
        y - 5,
        210,
        22,
        5,
        COLOR_YELLOW);

      gfx->setTextColor(COLOR_BG);

    } else {

      gfx->setTextColor(COLOR_WHITE);
    }

    gfx->setTextSize(1);
    gfx->setCursor(28, y + 2);

    if (i == switchMappingMenuIndex) {
      gfx->print("> ");
    } else {
      gfx->print("  ");
    }

    gfx->print(items[i]);
  }

  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(29, 176);
  gfx->print("Active: ");
  gfx->print(switchProfileNames[activeSwitchProfile]);

  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(29, 192);
  gfx->print("RX: ");
  gfx->print(getActiveProtocolName());

  drawFooter("BACK", "ENTER", "NEXT");
}

// =====================================================
// //des DRAW SAVED SWITCH MAPPING PAGE
//
// Displays six logical functions per screen.
//
// Header:
//
// Profile name
// Displayed receiver protocol
//
// Mapping values:
//
// CH5-CH16:
// Assigned physical receiver channel.
//
// SKIP:
// Logical function is disabled.
//
// ENTER:
// Cycle displayed protocol.
//
// BACK/NEXT:
// Move between list pages.
// =====================================================
void drawSwitchMappingViewPage() {

  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  // =====================================================
  // //des PAGE TITLE
  // =====================================================
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(35, 29);
  gfx->print("Mapping");


  // =====================================================
  // //des PROFILE AND PROTOCOL HEADER
  // =====================================================
  gfx->setTextSize(1);

  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(19, 55);
  gfx->print(switchProfileNames[activeSwitchProfile]);

  gfx->setTextColor(COLOR_YELLOW);
  gfx->setCursor(162, 55);
  gfx->print(protocolNames[switchMappingViewProtocol]);


  // =====================================================
  // //des DETERMINE FIRST FUNCTION ON THIS LIST PAGE
  //
  // Page 0 shows functions 0-5.
  // Page 1 shows functions 6-11.
  // =====================================================
  uint8_t firstFunction =
    switchMappingViewPage * 6;


  // =====================================================
  // //des DRAW SIX SAVED MAPPINGS
  // =====================================================
  for (uint8_t row = 0; row < 6; row++) {

    uint8_t function =
      firstFunction + row;

    if (function >= SWITCH_FUNCTION_COUNT) {
      break;
    }

    int y = 76 + (row * 20);

    // Logical function name.
    gfx->setTextColor(COLOR_WHITE);
    gfx->setCursor(19, y);
    gfx->print(switchFunctionNames[function]);

    // Current physical channel assignment.
    int8_t assignedChannel =
      switchChannelMap
        [activeSwitchProfile]
        [switchMappingViewProtocol]
        [function];

    if (
      assignedChannel == SWITCH_CHANNEL_SKIPPED) {

      gfx->setTextColor(COLOR_YELLOW);
      gfx->setCursor(184, y);
      gfx->print("SKIP");

    } else if (
      assignedChannel >= SWITCH_CHANNEL_FIRST && assignedChannel <= SWITCH_CHANNEL_LAST) {

      gfx->setTextColor(COLOR_GREEN);
      gfx->setCursor(190, y);
      gfx->print("CH");
      gfx->print(assignedChannel + 1);

    } else {

      // Protect against unexpected or invalid stored data.
      gfx->setTextColor(COLOR_YELLOW);
      gfx->setCursor(184, y);
      gfx->print("ERR");
    }
  }


  // =====================================================
  // //des LIST PAGE INDICATOR
  // =====================================================
  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(91, 202);
  gfx->print("Page ");
  gfx->print(switchMappingViewPage + 1);
  gfx->print("/");
  gfx->print(SWITCH_MAPPING_VIEW_PAGE_COUNT);


  // =====================================================
  // //des VIEW MAPPING FOOTER
  //
  // BACK:
  // Previous mapping list page.
  // On page 1, BACK returns to Switch Mapping menu.
  //
  // ENTER:
  // Cycle ELRS / Crossfire / FrSky display.
  //
  // NEXT:
  // Next mapping list page.
  // On final page, NEXT returns to first page.
  // =====================================================
  // =====================================================
  // //des VIEW MAPPING FOOTER
  //
  // While Auto Search is scanning, ENTER can cycle through
  // saved mappings for all receiver protocols.
  //
  // Once connected, the displayed mapping is locked to the
  // real connected protocol.
  // =====================================================
  if (
    autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING) {

    drawFooter(
      "BACK",
      "CHANGE RX",
      "NEXT");

  } else {

    drawFooter(
      "BACK",
      "CONNECTED",
      "NEXT");
  }
}

// =====================================================
// //des UPDATE SWITCH TEST LIST SCROLL POSITION
//
// Keeps the highlighted logical function visible inside
// the five-row Switch Test window.
//
// The selected function can move through all twelve
// logical functions while the visible window follows it.
// =====================================================
void updateSwitchTestListPosition() {

  // Selected function moved above the visible list.
  if (
    switchTestFunctionIndex < switchTestListTop) {

    switchTestListTop =
      switchTestFunctionIndex;
  }


  // Selected function moved below the visible list.
  else if (
    switchTestFunctionIndex >= switchTestListTop + SWITCH_TEST_VISIBLE_ROWS) {

    switchTestListTop =
      switchTestFunctionIndex - SWITCH_TEST_VISIBLE_ROWS + 1;
  }


  // =====================================================
  // //des LIMIT MAXIMUM LIST POSITION
  // =====================================================
  uint8_t maximumListTop =
    SWITCH_FUNCTION_COUNT - SWITCH_TEST_VISIBLE_ROWS;

  if (switchTestListTop > maximumListTop) {

    switchTestListTop =
      maximumListTop;
  }
}

// =====================================================
// //des DRAW SWITCH TEST VERTICAL SCROLLBAR
//
// Browser-style scrollbar:
//
// Track:
// Represents all twelve logical functions.
//
// Thumb:
// Represents the five currently visible functions.
//
// As the user moves through the list, the scrollbar thumb
// moves from top to bottom.
// =====================================================
void drawSwitchTestScrollbar() {

  if (
    SWITCH_FUNCTION_COUNT <= SWITCH_TEST_VISIBLE_ROWS) {

    return;
  }


  // =====================================================
  // //des SCROLLBAR GEOMETRY
  // =====================================================
  const int barX = 232;
  const int barY = 78;
  const int barWidth = 4;
  const int barHeight = 114;


  // Dark scrollbar track.
  gfx->fillRoundRect(
    barX,
    barY,
    barWidth,
    barHeight,
    2,
    gfx->color565(45, 45, 45));


  // =====================================================
  // //des THUMB HEIGHT
  //
  // Five visible functions out of twelve total functions.
  // =====================================================
  int thumbHeight =
    (barHeight * SWITCH_TEST_VISIBLE_ROWS) / SWITCH_FUNCTION_COUNT;

  const int minimumThumbHeight = 18;

  if (thumbHeight < minimumThumbHeight) {
    thumbHeight = minimumThumbHeight;
  }

  if (thumbHeight > barHeight) {
    thumbHeight = barHeight;
  }


  // =====================================================
  // //des THUMB POSITION
  // =====================================================
  int maximumListTop =
    SWITCH_FUNCTION_COUNT - SWITCH_TEST_VISIBLE_ROWS;

  int maximumThumbTravel =
    barHeight - thumbHeight;

  int thumbY = barY;

  if (maximumListTop > 0) {

    thumbY =
      barY + (maximumThumbTravel * switchTestListTop) / maximumListTop;
  }


  // Active cyan thumb.
  gfx->fillRoundRect(
    barX,
    thumbY,
    barWidth,
    thumbHeight,
    2,
    COLOR_CYAN);
}

// =====================================================
// //des DRAW LIVE LOGICAL SWITCH TEST PAGE
//
// This page shows the final logical switch result after:
//
// - Receiver decoding
// - Active profile selection
// - Protocol-specific channel mapping
// - Skip handling
// - USB button threshold logic
//
// The ON/OFF values therefore match the same logical
// button mask used by Gamepad.send().
// =====================================================
void drawSwitchTestPage() {

  gfx->fillScreen(COLOR_BG);
  drawTopBar();


  // =====================================================
  // //des PAGE TITLE
  // =====================================================
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(31, 28);
  gfx->print("Switch Test");


  // =====================================================
  // //des PROFILE AND PROTOCOL HEADER
  // =====================================================
  gfx->setTextSize(1);

  // =====================================================
  // //des PROFILE HEADER
  // =====================================================
  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(16, 53);
  gfx->print(
    switchProfileNames[activeSwitchProfile]);


  // =====================================================
  // //des AUTO SEARCH USES STABLE HEADER
  //
  // activeProtocol rotates internally through ELRS,
  // Crossfire and FrSky during Auto Search.
  //
  // Do not show that temporary protocol because it is not
  // yet the connected or selected receiver.
  // =====================================================
  gfx->setTextColor(COLOR_YELLOW);
  gfx->setCursor(162, 53);

  if (
    autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING) {

    gfx->print("AUTO");

  } else {

    gfx->print(
      protocolNames[activeProtocol]);
  }

  // =====================================================
  // //des PAUSE SWITCH TEST DURING AUTO SEARCH
  //
  // Auto Search rotates through all receiver protocols.
  //
  // Until one protocol is locked, there is no stable mapping
  // or valid logical switch source to test.
  //
  // Show one stable searching message instead of cycling
  // through ELRS, Crossfire and FrSky mappings.
  // =====================================================
  if (
    autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING) {

    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_YELLOW);
    gfx->setCursor(31, 72);
    gfx->print("Auto Search Active");

    gfx->setTextSize(2);
    gfx->setTextColor(COLOR_WHITE);
    gfx->setCursor(34, 103);
    gfx->print("Finding radio");

    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_CYAN);
    gfx->setCursor(28, 139);
    gfx->print("Switch test starts");

    gfx->setCursor(34, 156);
    gfx->print("after connection.");

    // =====================================================
    // //des STANDARD THREE-BUTTON FOOTER
    //
    // Display the physical button names consistently:
    //
    // BACK  = previous logical function
    // ENTER = return to Switch Mapping menu
    // NEXT  = next logical function
    // =====================================================
    drawFooter("BACK", "ENTER", "NEXT");

    // Record profile only.
    //
    // Protocol is deliberately not treated as stable during
    // Auto Search because it changes every scan step.
    lastSwitchTestProfile =
      activeSwitchProfile;

    switchTestLiveStateInitialized = false;

    return;
  }

  // =====================================================
  // //des RECEIVER STATUS AREA
  //
  // updateSwitchTestLive() refreshes this area later.
  // =====================================================
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(16, 67);
  gfx->print("Radio:");

  gfx->setCursor(57, 67);

  if (receiverConnected && channelDataReady) {

    gfx->setTextColor(COLOR_GREEN);
    gfx->print("Connected");

  } else {

    gfx->setTextColor(COLOR_YELLOW);
    gfx->print("No Signal");
  }


  // =====================================================
  // //des DRAW FIVE LOGICAL SWITCH ROWS
  // =====================================================
  for (
    uint8_t row = 0;
    row < SWITCH_TEST_VISIBLE_ROWS;
    row++) {

    uint8_t function =
      switchTestListTop + row;

    if (function >= SWITCH_FUNCTION_COUNT) {
      break;
    }

    int y = 88 + (row * 22);

    bool selected =
      function == switchTestFunctionIndex;


    // ===================================================
    // //des HIGHLIGHT SELECTED FUNCTION
    // ===================================================
    if (selected) {

      gfx->fillRoundRect(
        11,
        y - 5,
        216,
        20,
        4,
        COLOR_YELLOW);

      gfx->setTextColor(COLOR_BG);

    } else {

      gfx->setTextColor(COLOR_WHITE);
    }


    gfx->setTextSize(1);
    gfx->setCursor(18, y);

    if (selected) {
      gfx->print("> ");
    } else {
      gfx->print("  ");
    }

    gfx->print(
      switchFunctionNames[function]);


    // ===================================================
    // //des SHOW MAPPED PHYSICAL CHANNEL
    // ===================================================
    int8_t physicalChannel =
      switchChannelMap
        [activeSwitchProfile]
        [activeProtocol]
        [function];

    if (selected) {

      gfx->setTextColor(COLOR_BG);

    } else {

      gfx->setTextColor(COLOR_CYAN);
    }

    gfx->setCursor(159, y);

    if (
      physicalChannel == SWITCH_CHANNEL_SKIPPED) {

      gfx->print("SKIP");

    } else {

      gfx->print("CH");
      gfx->print(physicalChannel + 1);
    }


    // The state area at x=199 is populated immediately
    // below and updated live by updateSwitchTestLive().
  }


  drawSwitchTestScrollbar();

  // =====================================================
  // //des STANDARD THREE-BUTTON FOOTER
  //
  // Display the physical button names consistently:
  //
  // BACK  = previous logical function
  // ENTER = return to Switch Mapping menu
  // NEXT  = next logical function
  // =====================================================
  drawFooter("BACK", "ENTER", "NEXT");


  // =====================================================
  // //des RECORD CURRENT SWITCH TEST DISPLAY CONTEXT
  //
  // Used by updateSwitchTestLive() to detect whether Auto
  // Select changed protocol or the active profile changed.
  // =====================================================
  lastSwitchTestProtocol =
    activeProtocol;

  lastSwitchTestProfile =
    activeSwitchProfile;


  // =====================================================
  // //des FORCE FIRST LIVE STATE REFRESH
  // =====================================================
  switchTestLiveStateInitialized = false;

  lastSwitchTestButtons =
    0xFFFFFFFFUL;

  updateSwitchTestLive();
}

// =====================================================
// //des UPDATE SWITCH TEST LIVE VALUES
//
// Updates only:
//
// - Receiver status text
// - ON / OFF / SKIP state fields
//
// It does not redraw the complete page, preventing TFT
// flicker and avoiding unnecessary page transitions.
// =====================================================
void updateSwitchTestLive() {

  if (currentPage != PAGE_SWITCH_TEST) {
    return;
  }

  // =====================================================
  // //des PAUSE LIVE SWITCH TEST DURING AUTO SEARCH
  //
  // activeProtocol changes internally during scanning.
  //
  // Do not request redraws or calculate protocol-specific
  // mappings until Auto Search locks onto a receiver.
  // =====================================================
  if (
    autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING) {

    return;
  }

  // =====================================================
  // //des REDRAW PAGE WHEN PROFILE OR PROTOCOL CHANGES
  //
  // Auto Select may change activeProtocol while Switch Test
  // is open.
  //
  // The physical channel labels differ between protocols, so
  // updating only ON/OFF text would produce misleading rows.
  //
  // Request one complete page redraw instead.
  // =====================================================
  if (
    activeProtocol != lastSwitchTestProtocol || activeSwitchProfile != lastSwitchTestProfile) {

    screenNeedsRedraw = true;
    return;
  }


  // =====================================================
  // //des BUILD SAME LOGICAL BUTTON MASK USED BY USB HID
  // =====================================================
  uint32_t logicalButtons = 0;

  bool validReceiverData =
    receiverConnected && channelDataReady;

  if (validReceiverData) {

    logicalButtons =
      buildMappedHidButtons(
        crsfChannels,
        activeProtocol);
  }

  // =====================================================
  // //des SKIP LIVE REDRAW WHEN NOTHING CHANGED
  //
  // Do not redraw ON/OFF text every 80 ms when:
  //
  // - The logical USB button mask is unchanged
  // - Receiver connection status is unchanged
  //
  // This reduces TFT activity and prevents visible text
  // flickering.
  // =====================================================
  bool receiverStateChanged =
    !switchTestLiveStateInitialized || validReceiverData != lastSwitchTestReceiverConnected;

  bool logicalButtonsChanged =
    !switchTestLiveStateInitialized || logicalButtons != lastSwitchTestButtons;

  if (
    !receiverStateChanged && !logicalButtonsChanged) {

    return;
  }

  // =====================================================
  // //des UPDATE RECEIVER STATUS ONLY WHEN CHANGED
  // =====================================================
  if (
    !switchTestLiveStateInitialized || validReceiverData != lastSwitchTestReceiverConnected) {

    gfx->fillRect(
      56,
      62,
      99,
      12,
      COLOR_BG);

    gfx->setTextSize(1);
    gfx->setCursor(57, 67);

    if (validReceiverData) {

      gfx->setTextColor(COLOR_GREEN);
      gfx->print("Connected");

    } else {

      gfx->setTextColor(COLOR_YELLOW);
      gfx->print("No Signal");
    }

    lastSwitchTestReceiverConnected =
      validReceiverData;
  }


  // =====================================================
  // //des UPDATE VISIBLE FUNCTION STATES
  // =====================================================
  for (
    uint8_t row = 0;
    row < SWITCH_TEST_VISIBLE_ROWS;
    row++) {

    uint8_t function =
      switchTestListTop + row;

    if (function >= SWITCH_FUNCTION_COUNT) {
      break;
    }

    int y = 88 + (row * 22);

    bool selected =
      function == switchTestFunctionIndex;

    int8_t physicalChannel =
      switchChannelMap
        [activeSwitchProfile]
        [activeProtocol]
        [function];


    // Clear only the state text area.
    //
    // Use yellow background for the selected row so the
    // highlight remains intact.
    gfx->fillRect(
      198,
      y - 2,
      28,
      11,
      selected
        ? COLOR_YELLOW
        : COLOR_BG);


    gfx->setTextSize(1);
    gfx->setCursor(199, y);


    // ===================================================
    // //des SKIPPED LOGICAL FUNCTION
    // ===================================================
    if (
      physicalChannel == SWITCH_CHANNEL_SKIPPED) {

      gfx->setTextColor(
        selected
          ? COLOR_BG
          : COLOR_YELLOW);

      gfx->print("--");
    }


    // ===================================================
    // //des NO VALID RECEIVER DATA
    // ===================================================
    else if (!validReceiverData) {

      gfx->setTextColor(
        selected
          ? COLOR_BG
          : gfx->color565(110, 110, 110));

      gfx->print("--");
    }


    // ===================================================
    // //des LOGICAL FUNCTION IS ON
    //
    // The bit position matches the USB button:
    //
    // function 0 = USB Button 1
    // function 1 = USB Button 2
    // etc.
    // ===================================================
    else if (
      logicalButtons & (1UL << function)) {

      gfx->setTextColor(
        selected
          ? COLOR_BG
          : COLOR_GREEN);

      gfx->print("ON");
    }


    // ===================================================
    // //des LOGICAL FUNCTION IS OFF
    // ===================================================
    else {

      gfx->setTextColor(
        selected
          ? COLOR_BG
          : COLOR_WHITE);

      gfx->print("OFF");
    }
  }


  lastSwitchTestButtons =
    logicalButtons;

  switchTestLiveStateInitialized = true;
}

// =====================================================
// //des DRAW EDIT ONE SWITCH FUNCTION SELECTION
//
// Shows five logical simulator functions at once.
//
// BACK short:
// Move upward.
//
// NEXT:
// Move downward.
//
// ENTER:
// Edit the highlighted logical function.
//
// Hold BACK:
// Return to Switch Mapping menu.
// =====================================================
void drawSwitchEditSelectPage() {

  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  // =====================================================
  // //des PAGE TITLE
  // =====================================================
  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(24, 29);
  gfx->print("Edit Switch");


  // =====================================================
  // //des PROFILE AND ACTIVE RECEIVER INFORMATION
  // =====================================================
  gfx->setTextSize(1);

  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(18, 54);
  gfx->print(switchProfileNames[activeSwitchProfile]);

  gfx->setTextColor(COLOR_YELLOW);
  gfx->setCursor(165, 54);
  gfx->print(protocolNames[activeProtocol]);


  // =====================================================
  // //des DRAW FIVE VISIBLE LOGICAL FUNCTIONS
  // =====================================================
  for (uint8_t row = 0;
       row < SWITCH_EDIT_VISIBLE_ROWS;
       row++) {

    uint8_t function =
      switchEditListTop + row;

    if (function >= SWITCH_FUNCTION_COUNT) {
      break;
    }

    int y = 76 + (row * 25);

    bool selected =
      function == switchEditFunctionIndex;

    if (selected) {

      gfx->fillRoundRect(
        13,
        y - 6,
        214,
        23,
        4,
        COLOR_YELLOW);

      gfx->setTextColor(COLOR_BG);

    } else {

      gfx->setTextColor(COLOR_WHITE);
    }

    gfx->setTextSize(1);
    gfx->setCursor(23, y);

    if (selected) {
      gfx->print("> ");
    } else {
      gfx->print("  ");
    }

    gfx->print(switchFunctionNames[function]);


    // ===================================================
    // //des SHOW CURRENT CHANNEL BESIDE EACH FUNCTION
    // ===================================================
    int8_t assignedChannel =
      switchChannelMap
        [activeSwitchProfile]
        [activeProtocol]
        [function];

    if (assignedChannel == SWITCH_CHANNEL_SKIPPED) {

      if (selected) {
        gfx->setTextColor(COLOR_BG);
      } else {
        gfx->setTextColor(COLOR_YELLOW);
      }

      gfx->setCursor(190, y);
      gfx->print("SKIP");

    } else {

      if (selected) {
        gfx->setTextColor(COLOR_BG);
      } else {
        gfx->setTextColor(COLOR_GREEN);
      }

      gfx->setCursor(194, y);
      gfx->print("CH");
      gfx->print(assignedChannel + 1);
    }
  }


  // =====================================================
  // //des SELECTION POSITION INDICATOR
  // =====================================================
  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(92, 204);
  gfx->print(switchEditFunctionIndex + 1);
  gfx->print("/");
  gfx->print(SWITCH_FUNCTION_COUNT);

  drawFooter("BACK", "EDIT", "NEXT");
}

// =====================================================
// //des DRAW EDIT ONE SWITCH DETECTION PAGE
//
// The user moves one physical radio switch.
//
// BACK:
// Cancel without changing the assignment.
//
// ENTER:
// Save the detected channel with automatic swapping.
//
// NEXT:
// Disable or Skip this logical simulator function.
// =====================================================
void drawSwitchEditDetectPage() {

  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  // =====================================================
  // //des PROFILE AND PROTOCOL HEADER
  // =====================================================
  gfx->setTextSize(1);

  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(18, 31);
  gfx->print(switchProfileNames[switchEditProfile]);

  gfx->setTextColor(COLOR_YELLOW);
  gfx->setCursor(165, 31);
  gfx->print(protocolNames[switchEditProtocol]);


  // =====================================================
  // //des LOGICAL FUNCTION BEING EDITED
  // =====================================================
  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(27, 59);
  gfx->print("Editing");

  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_YELLOW);
  gfx->setCursor(27, 76);
  gfx->print(
    switchFunctionNames[switchEditFunctionIndex]);


  // =====================================================
  // //des CURRENT ASSIGNMENT
  // =====================================================
  int8_t currentAssignment =
    switchChannelMap
      [switchEditProfile]
      [switchEditProtocol]
      [switchEditFunctionIndex];

  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(28, 109);
  gfx->print("Current: ");

  if (currentAssignment == SWITCH_CHANNEL_SKIPPED) {

    gfx->setTextColor(COLOR_YELLOW);
    gfx->print("SKIP");

  } else {

    gfx->setTextColor(COLOR_GREEN);
    gfx->print("CH");
    gfx->print(currentAssignment + 1);
  }


  // =====================================================
  // //des USER INSTRUCTION
  // =====================================================
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(28, 132);
  gfx->print("Move desired radio switch");


  // =====================================================
  // //des DETECTED CHANNEL BOX
  // =====================================================
  gfx->drawRoundRect(
    24,
    149,
    192,
    35,
    5,
    COLOR_CYAN);

  gfx->setCursor(45, 162);

  if (
    switchEditDetectedChannel == SWITCH_CHANNEL_SKIPPED) {

    gfx->setTextColor(COLOR_YELLOW);
    gfx->print("Waiting for movement");

  } else {

    gfx->setTextColor(COLOR_GREEN);
    gfx->print("Detected: CH");
    gfx->print(switchEditDetectedChannel + 1);
  }


  // =====================================================
  // //des CONTEXT-SENSITIVE EDIT FOOTER
  //
  // Before detection:
  // BACK = Cancel
  //
  // After detection:
  // BACK = Retry
  // =====================================================
  if (
    switchEditDetectedChannel == SWITCH_CHANNEL_SKIPPED) {

    drawFooter("CANCEL", "SAVE", "SKIP");

  } else {

    drawFooter("RETRY", "SAVE", "SKIP");
  }
}

// =====================================================
// //des UPDATE EDIT FUNCTION LIST SCROLL POSITION
//
// Keeps the selected logical function visible inside the
// five-row scrolling list.
// =====================================================
void updateSwitchEditListPosition() {

  if (
    switchEditFunctionIndex < switchEditListTop) {

    switchEditListTop =
      switchEditFunctionIndex;
  }

  else if (
    switchEditFunctionIndex >= switchEditListTop + SWITCH_EDIT_VISIBLE_ROWS) {

    switchEditListTop =
      switchEditFunctionIndex - SWITCH_EDIT_VISIBLE_ROWS + 1;
  }

  uint8_t maximumTop =
    SWITCH_FUNCTION_COUNT - SWITCH_EDIT_VISIBLE_ROWS;

  if (switchEditListTop > maximumTop) {
    switchEditListTop = maximumTop;
  }
}

// =====================================================
// //des OPEN EDIT ONE SWITCH SELECTION PAGE
//
// Starts on Arm and uses the currently active profile.
// =====================================================
void openSwitchEditSelectPage() {

  switchEditFunctionIndex =
    SWITCH_FUNCTION_ARM;

  switchEditListTop = 0;

  currentPage =
    PAGE_SWITCH_EDIT_SELECT;

  usePageTransition = true;
  screenNeedsRedraw = true;
}

// =====================================================
// //des START EDIT ONE SWITCH CHANNEL DETECTION
//
// Requires one stable connected receiver.
//
// Auto Search may be enabled, but it must already have
// found and selected a connected protocol.
// =====================================================
void startSwitchEditDetection() {

  // =====================================================
  // //des BLOCK EDITING DURING ACTIVE AUTO SEARCH
  // =====================================================
  if (
    autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING) {

    gfx->fillRect(
      15,
      181,
      210,
      31,
      COLOR_BG);

    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_YELLOW);
    gfx->setCursor(31, 188);
    gfx->print("Wait for radio connection");

    gfx->setCursor(29, 202);
    gfx->print("before editing switch");

    delay(900);

    screenNeedsRedraw = true;
    return;
  }


  // =====================================================
  // //des REQUIRE VALID RECEIVER CHANNEL DATA
  // =====================================================
  if (!receiverConnected || !channelDataReady) {

    gfx->fillRect(
      15,
      181,
      210,
      31,
      COLOR_BG);

    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_YELLOW);
    gfx->setCursor(31, 188);
    gfx->print("Connect radio first");

    delay(900);

    screenNeedsRedraw = true;
    return;
  }


  // =====================================================
  // //des LOCK PROFILE AND PROTOCOL FOR THIS EDIT
  // =====================================================
  switchEditProfile =
    activeSwitchProfile;

  switchEditProtocol =
    activeProtocol;

  switchEditDetectedChannel =
    SWITCH_CHANNEL_SKIPPED;

  switchEditMovementLatched = false;

  // =====================================================
  // //des CLEAR EDIT STABLE CHANNEL CANDIDATE
  // =====================================================
  switchEditCandidateChannel =
    SWITCH_CHANNEL_SKIPPED;

  switchEditCandidateValue = 0;
  switchEditCandidateStartTime = 0;

  switchEditActive = true;

  switchEditStartTime = millis();


  // =====================================================
  // //des CAPTURE CHANNEL BASELINE
  // =====================================================
  for (uint8_t channel = 0;
       channel < 16;
       channel++) {

    switchEditBaseline[channel] =
      crsfChannels[channel];
  }

  currentPage =
    PAGE_SWITCH_EDIT_DETECT;

  usePageTransition = true;
  screenNeedsRedraw = true;
}

// =====================================================
// //des UPDATE EDIT ONE SWITCH CHANNEL DETECTION
//
// Looks only at CH5-CH16.
//
// The physical channel with the largest movement from its
// captured baseline becomes the detected candidate.
// =====================================================
void updateSwitchEditDetection() {

  if (!switchEditActive) return;

  if (
    currentPage != PAGE_SWITCH_EDIT_DETECT) {

    return;
  }

  if (!receiverConnected || !channelDataReady) {
    return;
  }

  if (switchEditMovementLatched) {
    return;
  }


  // =====================================================
  // //des SHORT SETTLING PERIOD
  //
  // Reuses the wizard settling-time constant already
  // present in the firmware.
  // =====================================================
  if (
    millis() - switchEditStartTime < SWITCH_WIZARD_SETTLE_TIME_MS) {

    return;
  }


  uint16_t largestMovement = 0;

  int8_t largestChannel =
    SWITCH_CHANNEL_SKIPPED;


  for (
    int8_t channel = SWITCH_CHANNEL_FIRST;
    channel <= SWITCH_CHANNEL_LAST;
    channel++) {

    uint16_t currentValue =
      crsfChannels[channel];

    uint16_t baselineValue =
      switchEditBaseline[channel];

    uint16_t movement;

    if (currentValue >= baselineValue) {

      movement =
        currentValue - baselineValue;

    } else {

      movement =
        baselineValue - currentValue;
    }

    if (movement > largestMovement) {

      largestMovement = movement;
      largestChannel = channel;
    }
  }


  // =====================================================
  // //des REQUIRE LARGE MOVEMENT BEFORE EDIT CANDIDATE
  // =====================================================
  if (
    largestChannel == SWITCH_CHANNEL_SKIPPED || largestMovement < SWITCH_WIZARD_MOVEMENT_THRESHOLD) {

    switchEditCandidateChannel =
      SWITCH_CHANNEL_SKIPPED;

    switchEditCandidateStartTime = 0;

    return;
  }


  uint16_t candidateLiveValue =
    crsfChannels[largestChannel];


  // =====================================================
  // //des BEGIN CHECKING NEW EDIT CANDIDATE
  // =====================================================
  if (
    switchEditCandidateChannel != largestChannel) {

    switchEditCandidateChannel =
      largestChannel;

    switchEditCandidateValue =
      candidateLiveValue;

    switchEditCandidateStartTime =
      millis();

    return;
  }


  // =====================================================
  // //des CHECK EDIT CANDIDATE STABILITY
  // =====================================================
  uint16_t candidateVariation;

  if (
    candidateLiveValue >= switchEditCandidateValue) {

    candidateVariation =
      candidateLiveValue - switchEditCandidateValue;

  } else {

    candidateVariation =
      switchEditCandidateValue - candidateLiveValue;
  }


  if (
    candidateVariation > SWITCH_DETECTION_STABLE_TOLERANCE) {

    switchEditCandidateValue =
      candidateLiveValue;

    switchEditCandidateStartTime =
      millis();

    return;
  }


  // =====================================================
  // //des ACCEPT EDIT CHANNEL AFTER STABLE PERIOD
  // =====================================================
  if (
    millis() - switchEditCandidateStartTime >= SWITCH_DETECTION_STABLE_TIME_MS) {

    switchEditDetectedChannel =
      switchEditCandidateChannel;

    switchEditMovementLatched = true;

    screenNeedsRedraw = true;
  }
}

// =====================================================
// //des SAVE EDITED SWITCH ASSIGNMENT
//
// Captures the complete mapping before changing it.
//
// After the assignment, the confirmation screen displays:
//
// - Selected logical function old/new channel
// - Any secondary function automatically swapped
// =====================================================
void saveSwitchEditAssignment() {

  if (
    switchEditDetectedChannel == SWITCH_CHANNEL_SKIPPED) {

    return;
  }

  // =====================================================
  // //des SNAPSHOT MAPPING BEFORE EDIT
  // =====================================================
  int8_t previousMap[SWITCH_FUNCTION_COUNT];

  for (
    uint8_t function = 0;
    function < SWITCH_FUNCTION_COUNT;
    function++) {

    previousMap[function] =
      switchChannelMap
        [switchEditProfile]
        [switchEditProtocol]
        [function];
  }

  // =====================================================
  // //des ASSIGN DETECTED CHANNEL
  // =====================================================
  assignSwitchChannelWithSwap(
    switchEditProfile,
    switchEditProtocol,
    switchEditFunctionIndex,
    switchEditDetectedChannel);

  saveSwitchMappings();

  switchEditActive = false;

  // =====================================================
  // //des SHOW EXACT MAPPING CHANGES
  // =====================================================
  showMappingChangeConfirmation(
    switchEditProfile,
    switchEditProtocol,
    switchEditFunctionIndex,
    previousMap);

  currentPage =
    PAGE_SWITCH_EDIT_SELECT;

  usePageTransition = true;
  screenNeedsRedraw = true;
}

// =====================================================
// //des SKIP EDITED LOGICAL FUNCTION
//
// Sets this logical simulator button to disabled.
//
// Other logical functions are not changed.
// =====================================================
void skipSwitchEditAssignment() {

  switchChannelMap
    [switchEditProfile]
    [switchEditProtocol]
    [switchEditFunctionIndex] =
      SWITCH_CHANNEL_SKIPPED;

  saveSwitchMappings();

  switchEditActive = false;


  // =====================================================
  // //des SKIP CONFIRMATION MESSAGE
  // =====================================================
  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_YELLOW);
  gfx->setCursor(52, 76);
  gfx->print("Disabled");

  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(31, 116);
  gfx->print(
    switchFunctionNames[switchEditFunctionIndex]);

  gfx->setCursor(31, 135);
  gfx->print("USB button now inactive");

  delay(800);

  currentPage =
    PAGE_SWITCH_EDIT_SELECT;

  usePageTransition = true;
  screenNeedsRedraw = true;
}

// =====================================================
// //des RETRY EDIT ONE SWITCH DETECTION
//
// Clears a wrong detected channel and captures a fresh
// channel baseline.
//
// The user remains on the same logical switch.
//
// No mapping is changed or saved.
// =====================================================
void retrySwitchEditDetection() {

  switchEditDetectedChannel =
    SWITCH_CHANNEL_SKIPPED;

  switchEditMovementLatched = false;

  // =====================================================
  // //des CLEAR STABILITY CANDIDATE
  // =====================================================
  switchEditCandidateChannel =
    SWITCH_CHANNEL_SKIPPED;

  switchEditCandidateValue = 0;
  switchEditCandidateStartTime = 0;

  // Restart settling time.
  switchEditStartTime = millis();

  // =====================================================
  // //des CAPTURE NEW CHANNEL BASELINE
  // =====================================================
  for (
    uint8_t channel = 0;
    channel < 16;
    channel++) {

    switchEditBaseline[channel] =
      crsfChannels[channel];
  }

  switchEditActive = true;

  usePageTransition = false;
  screenNeedsRedraw = true;
}

// =====================================================
// //des CANCEL EDIT ONE SWITCH DETECTION
//
// Returns to logical-function selection without changing
// or saving any mapping.
// =====================================================
void cancelSwitchEditDetection() {

  switchEditActive = false;

  switchEditDetectedChannel =
    SWITCH_CHANNEL_SKIPPED;

  currentPage =
    PAGE_SWITCH_EDIT_SELECT;

  usePageTransition = true;
  screenNeedsRedraw = true;
}

// =====================================================
// //des DRAW SWITCH PROFILE SELECTION
// =====================================================
void drawSwitchProfileSelectPage() {

  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(35, 32);
  gfx->print("Profile");

  for (uint8_t i = 0;
       i < SWITCH_PROFILE_COUNT;
       i++) {

    int y = 72 + (i * 38);

    if (i == switchProfileMenuIndex) {

      gfx->fillRoundRect(
        15,
        y - 5,
        210,
        29,
        5,
        COLOR_YELLOW);

      gfx->setTextColor(COLOR_BG);

    } else {

      gfx->setTextColor(COLOR_WHITE);
    }

    gfx->setTextSize(1);
    gfx->setCursor(28, y + 3);

    if (i == switchProfileMenuIndex) {
      gfx->print("> ");
    } else {
      gfx->print("  ");
    }

    gfx->print(switchProfileNames[i]);

    if (i == activeSwitchProfile) {
      gfx->print("  ACTIVE");
    }
  }

  drawFooter("BACK", "SAVE", "NEXT");
}

// =====================================================
// //des DRAW SWITCH CHANNEL WIZARD
//
// User moves the required switch on the radio.
//
// BACK:
// Skip this logical function.
//
// ENTER:
// Accept the detected channel.
//
// Hold NEXT:
// Exit the wizard.
// =====================================================
void drawSwitchWizardPage() {

  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_CYAN);
  gfx->setCursor(18, 31);
  gfx->print(switchProfileNames[switchWizardProfile]);

  gfx->setCursor(155, 31);
  gfx->print(protocolNames[switchWizardProtocol]);

  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(25, 57);
  gfx->print("Set ");

  gfx->setTextColor(COLOR_YELLOW);
  gfx->print(
    switchFunctionNames[switchWizardFunction]);

  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(28, 97);
  gfx->print("Move the radio switch");

  gfx->setCursor(28, 115);
  gfx->print("you want to use.");

  gfx->drawRoundRect(
    25,
    137,
    190,
    39,
    5,
    COLOR_CYAN);

  gfx->setCursor(43, 152);

  if (
    switchWizardDetectedChannel == SWITCH_CHANNEL_SKIPPED) {

    gfx->setTextColor(COLOR_YELLOW);
    gfx->print("Waiting for movement");

  } else {

    gfx->setTextColor(COLOR_GREEN);
    gfx->print("Detected: CH");
    gfx->print(switchWizardDetectedChannel + 1);
  }

  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(35, 188);
  gfx->print("Item ");
  gfx->print(switchWizardFunction + 1);
  gfx->print("/");
  gfx->print(SWITCH_FUNCTION_COUNT);

  // =====================================================
  // //des CONTEXT-SENSITIVE FULL WIZARD FOOTER
  //
  // Before detection:
  // BACK = Skip
  //
  // After detection:
  // BACK = Retry
  // =====================================================
  if (
    switchWizardDetectedChannel == SWITCH_CHANNEL_SKIPPED) {

    drawFooter("SKIP", "CONFIRM", "EXIT");

  } else {

    drawFooter("RETRY", "CONFIRM", "EXIT");
  }
}

// =====================================================
// //des BEGIN ONE SWITCH WIZARD STEP
//
// Captures all sixteen current channel values.
//
// The user must then move one radio switch away from this
// starting position.
// =====================================================
void beginSwitchWizardStep() {

  switchWizardDetectedChannel =
    SWITCH_CHANNEL_SKIPPED;

  switchWizardMovementLatched = false;

  // =====================================================
  // //des CLEAR STABLE CHANNEL CANDIDATE
  // =====================================================
  switchWizardCandidateChannel =
    SWITCH_CHANNEL_SKIPPED;

  switchWizardCandidateValue = 0;
  switchWizardCandidateStartTime = 0;

  switchWizardStepStartTime = millis();

  for (uint8_t i = 0; i < 16; i++) {
    switchWizardBaseline[i] = crsfChannels[i];
  }

  screenNeedsRedraw = true;
}


// =====================================================
// //des START SWITCH CHANNEL WIZARD
//
// Wizard configures the active profile and currently
// active receiver protocol.
// =====================================================
void startSwitchWizard() {

  // =====================================================
  // //des BLOCK WIZARD DURING ACTIVE AUTO SEARCH
  //
  // Auto Search changes the protocol being monitored.
  // The wizard requires one stable connected protocol
  // from beginning to end.
  // =====================================================
  if (
    autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING) {

    gfx->fillRect(
      15,
      181,
      210,
      31,
      COLOR_BG);

    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_YELLOW);
    gfx->setCursor(31, 188);
    gfx->print("Wait for radio connection");

    gfx->setCursor(29, 202);
    gfx->print("before starting wizard");

    delay(1000);

    screenNeedsRedraw = true;
    return;
  }

  // =====================================================
  // //des REQUIRE VALID LIVE CHANNEL DATA
  // =====================================================
  if (!receiverConnected || !channelDataReady) {

    gfx->fillRect(15, 188, 210, 18, COLOR_BG);
    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_YELLOW);
    gfx->setCursor(38, 194);
    gfx->print("Connect radio before wizard");

    delay(900);
    screenNeedsRedraw = true;
    return;
  }

  switchWizardActive = true;
  switchWizardFunction = SWITCH_FUNCTION_ARM;
  switchWizardProfile = activeSwitchProfile;
  switchWizardProtocol = activeProtocol;

  // =====================================================
  // //des NO PREVIOUS CHANNEL AT START OF FULL WIZARD
  // =====================================================
  switchWizardPreviousChannel =
    SWITCH_CHANNEL_SKIPPED;

  beginSwitchWizardStep();

  currentPage = PAGE_SWITCH_WIZARD;
  screenNeedsRedraw = true;
}


// =====================================================
// //des UPDATE SWITCH WIZARD CHANNEL DETECTION
//
// Checks CH5-CH16 only.
//
// The channel with the largest movement from the captured
// baseline becomes the candidate channel.
// =====================================================
void updateSwitchWizard() {

  if (!switchWizardActive) return;
  if (currentPage != PAGE_SWITCH_WIZARD) return;
  if (!receiverConnected || !channelDataReady) return;
  if (switchWizardMovementLatched) return;

  // =====================================================
  // //des WAIT FOR NEW WIZARD ITEM TO SETTLE
  // =====================================================
  if (
    millis() - switchWizardStepStartTime < SWITCH_WIZARD_SETTLE_TIME_MS) {

    return;
  }

  uint16_t largestMovement = 0;
  int8_t largestChannel = SWITCH_CHANNEL_SKIPPED;

  for (
    int8_t channel = SWITCH_CHANNEL_FIRST;
    channel <= SWITCH_CHANNEL_LAST;
    channel++) {

    // =====================================================
    // //des TEMPORARILY IGNORE PREVIOUS CONFIRMED CHANNEL
    //
    // This prevents returning the last radio switch to its
    // earlier position from being interpreted as the next
    // logical switch.
    //
    // After 1.2 seconds, that channel may be selected again
    // intentionally.
    // =====================================================
    if (
      channel == switchWizardPreviousChannel && millis() - switchWizardStepStartTime < SWITCH_WIZARD_PREVIOUS_CHANNEL_IGNORE_MS) {

      continue;
    }

    uint16_t currentValue = crsfChannels[channel];
    uint16_t baselineValue = switchWizardBaseline[channel];

    uint16_t movement;

    if (currentValue >= baselineValue) {
      movement = currentValue - baselineValue;
    } else {
      movement = baselineValue - currentValue;
    }

    if (movement > largestMovement) {
      largestMovement = movement;
      largestChannel = channel;
    }
  }

  // =====================================================
  // //des REQUIRE LARGE MOVEMENT BEFORE CANDIDATE CHECK
  // =====================================================
  if (
    largestChannel == SWITCH_CHANNEL_SKIPPED || largestMovement < SWITCH_WIZARD_MOVEMENT_THRESHOLD) {

    // No valid movement currently exists.
    //
    // Clear a partially detected candidate so that the
    // stability timer must restart when movement returns.
    switchWizardCandidateChannel =
      SWITCH_CHANNEL_SKIPPED;

    switchWizardCandidateStartTime = 0;

    return;
  }


  // Current live value of the strongest moving channel.
  uint16_t candidateLiveValue =
    crsfChannels[largestChannel];


  // =====================================================
  // //des BEGIN CHECKING A NEW CANDIDATE CHANNEL
  // =====================================================
  if (
    switchWizardCandidateChannel != largestChannel) {

    switchWizardCandidateChannel =
      largestChannel;

    switchWizardCandidateValue =
      candidateLiveValue;

    switchWizardCandidateStartTime =
      millis();

    return;
  }


  // =====================================================
  // //des CHECK WHETHER CANDIDATE VALUE REMAINS STABLE
  // =====================================================
  uint16_t candidateVariation;

  if (
    candidateLiveValue >= switchWizardCandidateValue) {

    candidateVariation =
      candidateLiveValue - switchWizardCandidateValue;

  } else {

    candidateVariation =
      switchWizardCandidateValue - candidateLiveValue;
  }


  // Candidate continued moving too much.
  //
  // Restart the stability period using the new value.
  if (
    candidateVariation > SWITCH_DETECTION_STABLE_TOLERANCE) {

    switchWizardCandidateValue =
      candidateLiveValue;

    switchWizardCandidateStartTime =
      millis();

    return;
  }


  // =====================================================
  // //des ACCEPT CHANNEL AFTER STABLE PERIOD
  // =====================================================
  if (
    millis() - switchWizardCandidateStartTime >= SWITCH_DETECTION_STABLE_TIME_MS) {

    switchWizardDetectedChannel =
      switchWizardCandidateChannel;

    switchWizardMovementLatched = true;

    screenNeedsRedraw = true;
  }
}

// =====================================================
// //des RETRY CURRENT FULL WIZARD ITEM
//
// Clears an incorrect detected channel and restarts the
// same logical-function step.
//
// The wizard does not advance.
//
// The current saved mapping remains unchanged.
// =====================================================
void retrySwitchWizardDetection() {

  beginSwitchWizardStep();

  usePageTransition = false;
  screenNeedsRedraw = true;
}

// =====================================================
// //des ADVANCE TO NEXT WIZARD FUNCTION
// =====================================================
void advanceSwitchWizard() {

  switchWizardFunction++;

  if (
    switchWizardFunction >= SWITCH_FUNCTION_COUNT) {

    finishSwitchWizard();
    return;
  }

  beginSwitchWizardStep();
}


// =====================================================
// //des SKIP CURRENT SWITCH FUNCTION
//
// Skip deliberately disables this logical USB button.
//
// This does not affect the other mappings.
// =====================================================
void skipSwitchWizardFunction() {

  switchChannelMap
    [switchWizardProfile]
    [switchWizardProtocol]
    [switchWizardFunction] =
      SWITCH_CHANNEL_SKIPPED;

  advanceSwitchWizard();
}


// =====================================================
// //des FINISH AND SAVE SWITCH WIZARD
// =====================================================
void finishSwitchWizard() {

  switchWizardActive = false;

  saveSwitchMappings();

  gfx->fillScreen(COLOR_BG);
  drawTopBar();

  gfx->setTextSize(2);
  gfx->setTextColor(COLOR_GREEN);
  gfx->setCursor(38, 83);
  gfx->print("Wizard Saved");

  gfx->setTextSize(1);
  gfx->setTextColor(COLOR_WHITE);
  gfx->setCursor(40, 119);
  gfx->print(switchProfileNames[switchWizardProfile]);

  gfx->setCursor(40, 137);
  gfx->print(protocolNames[switchWizardProtocol]);

  delay(900);

  currentPage = PAGE_SWITCH_MAPPING_MENU;
  screenNeedsRedraw = true;
}


// =====================================================
// DRAW CURRENT UI PAGE
// =====================================================
// This function decides which screen to draw.
//
// Instead of calling drawHomeScreen() directly everywhere,
// we call drawCurrentPage().
// Later, when we add menu/settings/bind pages,
// they will be added here.
void drawCurrentPage() {

  if (currentPage == PAGE_HOME) {
    drawHomeScreen();
  }

  else if (currentPage == PAGE_STICK_MONITOR) {
    drawStickMonitorPage();
  }

  else if (currentPage == PAGE_CHANNEL_MONITOR) {
    drawChannelMonitorPage();
  }

  else if (currentPage == PAGE_RECEIVER_INFO) {
    drawReceiverInfoPage();
  }

  else if (currentPage == PAGE_PROTOCOL_SELECT) {
    drawProtocolPage();
  }

  else if (currentPage == PAGE_MAIN_MENU) {
    drawMainMenu();
  }

  else if (currentPage == PAGE_SETTINGS) {
    drawSettingsPage();
  }

  else if (currentPage == PAGE_BRIGHTNESS) {
    drawBrightnessPage();
  }

  else if (currentPage == PAGE_SCREEN_TIMEOUT) {
    drawScreenTimeoutPage();
  }

  // =====================================================
  // //des DRAW AUTO RETURN SETTING PAGE
  // =====================================================
  else if (currentPage == PAGE_AUTO_RETURN) {
    drawAutoReturnPage();
  }

  // =====================================================
  // DRAW FRSKY LINK DETECTION PAGE
  // =====================================================
  else if (currentPage == PAGE_FRSKY_LINK_MODE) {
    drawFrSkyLinkModePage();
  }

  else if (currentPage == PAGE_SYSTEM) {
    drawSystemPage();
  }

  else if (currentPage == PAGE_DEVICE_INFO) {
    drawDeviceInfoPage();
  }

  // =====================================================
  // //des DRAW SWITCH MAPPING PAGES
  // =====================================================
  else if (currentPage == PAGE_SWITCH_MAPPING_MENU) {
    drawSwitchMappingMenu();
  }

  // =====================================================
  // //des DRAW SAVED SWITCH MAPPING PAGE
  // =====================================================
  else if (currentPage == PAGE_SWITCH_MAPPING_VIEW) {
    drawSwitchMappingViewPage();
  }

  // =====================================================
  // //des DRAW LIVE LOGICAL SWITCH TEST PAGE
  // =====================================================
  else if (currentPage == PAGE_SWITCH_TEST) {

    drawSwitchTestPage();
  }

  // =====================================================
  // //des DRAW EDIT ONE SWITCH FUNCTION SELECTION
  // =====================================================
  else if (currentPage == PAGE_SWITCH_EDIT_SELECT) {
    drawSwitchEditSelectPage();
  }


  // =====================================================
  // //des DRAW EDIT ONE SWITCH DETECTION
  // =====================================================
  else if (currentPage == PAGE_SWITCH_EDIT_DETECT) {
    drawSwitchEditDetectPage();
  }


  else if (currentPage == PAGE_SWITCH_PROFILE_SELECT) {
    drawSwitchProfileSelectPage();
  }

  else if (currentPage == PAGE_SWITCH_WIZARD) {
    drawSwitchWizardPage();
  }

  else if (currentPage == PAGE_BIND_CONFIRM) {

    // =====================================================
    // //des BLOCK BIND CONFIRM PAGE IN AUTO SELECT MODE
    // =====================================================
    if (autoSelectRadioMode) {

      currentPage = PAGE_MAIN_MENU;
      usePageTransition = false;
      screenNeedsRedraw = true;
      return;
    }

    gfx->fillScreen(COLOR_BG);
    drawTopBar();

    // =====================================================
    // PROTOCOL-AWARE BIND CONFIRM PAGE
    // Shows the selected protocol name so user knows
    // which receiver type will enter bind mode.
    // =====================================================
    gfx->setTextSize(2);
    gfx->setTextColor(COLOR_WHITE);
    gfx->setCursor(35, 55);
    gfx->print("Bind");

    gfx->setTextColor(COLOR_CYAN);
    gfx->setCursor(35, 82);
    gfx->print(getActiveProtocolName());

    gfx->setTextColor(COLOR_WHITE);
    gfx->setCursor(35, 112);
    gfx->print("Receiver?");

    drawFooter("NO", "YES", "");
  }




  else if (currentPage == PAGE_BIND_RUNNING) {
    drawBindRunningPage();
  }
}

// =====================================================
// HANDLE UI BUTTON ACTIONS
// =====================================================
// This function controls what the 3 buttons do
// depending on which screen is currently open.
//
// BACK  = go back
// NEXT  = move forward / open menu from Home
// ENTER = select / confirm

void handleUiButtons() {

  // =====================================================
  // //des RESET AUTO RETURN TIMER ON BUTTON ACTIVITY
  //
  // digitalRead() also keeps resetting the timer while a
  // button is being held, such as brightness adjustment.
  // =====================================================
  if (backPressed || enterPressed || nextPressed || digitalRead(BTN_BACK) == LOW || digitalRead(BTN_ENTER) == LOW || digitalRead(BTN_NEXT) == LOW) {

    lastUiActivityTime = millis();
  }


  // ---------------- HOME SCREEN ----------------
  if (currentPage == PAGE_HOME) {

    // ---------------- ENTER OPENS MAIN MENU ----------------
    if (enterPressed) {

      // =====================================================
      // //des KEEP CURRENT MENU ITEM VISIBLE
      //
      // If the selected menu item is outside the current
      // visible window, automatically scroll the menu so it
      // is visible before opening the Main Menu.
      // =====================================================
      updateMainMenuScrollPosition();

      currentPage = PAGE_MAIN_MENU;

      screenNeedsRedraw = true;
    }

    // ---------------- NEXT OPENS STICK MONITOR PAGE ----------------
    else if (nextPressed) {
      currentPage = PAGE_STICK_MONITOR;
      stickPageDrawn = false;
      screenNeedsRedraw = true;
    }
  }

  // ---------------- STICK MONITOR SCREEN ----------------
  else if (currentPage == PAGE_STICK_MONITOR) {

    // BACK returns to Home
    if (backPressed) {
      currentPage = PAGE_HOME;
      screenNeedsRedraw = true;
    }

    // ENTER opens Main Menu
    else if (enterPressed) {
      currentPage = PAGE_MAIN_MENU;

      screenNeedsRedraw = true;
    }

    // NEXT opens Channel Monitor
    // ---------------- NEXT OPENS CHANNEL MONITOR ----------------
    // Page 2 -> Page 3
    else if (nextPressed) {
      currentPage = PAGE_CHANNEL_MONITOR;
      screenNeedsRedraw = true;
    }
  }

  // ---------------- CHANNEL MONITOR SCREEN ----------------
  else if (currentPage == PAGE_CHANNEL_MONITOR) {

    // BACK returns to Stick Monitor
    if (backPressed) {
      currentPage = PAGE_STICK_MONITOR;
      screenNeedsRedraw = true;
    }

    // ENTER opens Main Menu
    else if (enterPressed) {
      currentPage = PAGE_MAIN_MENU;

      screenNeedsRedraw = true;
    }

    // ---------------- NEXT OPENS RECEIVER INFO ----------------
    // Page 3 -> Page 4
    else if (nextPressed) {
      currentPage = PAGE_RECEIVER_INFO;
      screenNeedsRedraw = true;
    }
  }

  // ---------------- RECEIVER INFO SCREEN ----------------
  else if (currentPage == PAGE_RECEIVER_INFO) {

    // BACK returns to Channel Monitor
    if (backPressed) {
      currentPage = PAGE_CHANNEL_MONITOR;
      screenNeedsRedraw = true;
    }

    // ENTER opens Main Menu
    else if (enterPressed) {
      currentPage = PAGE_MAIN_MENU;

      screenNeedsRedraw = true;
    }

    // NEXT returns to Home
    else if (nextPressed) {
      currentPage = PAGE_HOME;
      screenNeedsRedraw = true;
    }
  }


  // ---------------- MAIN MENU SCREEN ----------------
  else if (currentPage == PAGE_MAIN_MENU) {

    // =====================================================
    // BACK BUTTON ON MAIN MENU
    // =====================================================
    // On the Main Menu, BACK returns to the Home / LQ screen.
    // Menu selection is only moved by NEXT.

    if (backLongPressed) {
      currentPage = PAGE_HOME;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // //des MAIN MENU PREVIOUS ITEM WITH SCROLLING
    // =====================================================
    else if (backPressed) {

      menuIndex--;

      if (menuIndex < 0) {
        menuIndex = MAIN_MENU_COUNT - 1;
      }

      // Keep the selected row visible.
      updateMainMenuScrollPosition();

      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // //des MAIN MENU NEXT ITEM WITH SCROLLING
    // =====================================================
    else if (nextPressed) {

      menuIndex++;

      if (menuIndex >= MAIN_MENU_COUNT) {
        menuIndex = 0;
      }

      // Keep the selected row visible.
      updateMainMenuScrollPosition();

      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    else if (enterPressed) {

      // =====================================================
      // //des DISABLE BIND WHILE AUTO SELECT IS ENABLED
      //
      // Auto Select continuously changes the internal scan
      // protocol between ELRS, Crossfire and FrSky.
      //
      // Binding during this state could trigger the wrong
      // receiver, so Bind cannot be opened until Auto Select
      // is disabled in Settings.
      // =====================================================
      if (menuIndex == 0) {

        if (autoSelectRadioMode) {

          usePageTransition = false;

          // Clear the small message area only.
          gfx->fillRect(
            15,
            202,
            210,
            17,
            COLOR_BG);

          gfx->setTextSize(1);
          gfx->setTextColor(COLOR_YELLOW);
          gfx->setCursor(31, 207);
          gfx->print("Disable Auto Select to Bind");

          delay(900);

          screenNeedsRedraw = true;

        } else {

          currentPage = PAGE_BIND_CONFIRM;
        }
      }

      // =====================================================
      // =====================================================
      // //des OPEN RECEIVER PROTOCOL PAGE
      //
      // Manual protocol selection is disabled while
      // Auto Select is enabled.
      // =====================================================
      else if (menuIndex == 1) {

        if (autoSelectRadioMode) {

          usePageTransition = false;

          gfx->fillRect(20, 182, 200, 18, COLOR_BG);
          gfx->setTextSize(1);
          gfx->setTextColor(COLOR_YELLOW);
          gfx->setCursor(34, 188);
          gfx->print("Disable Auto Select first");

          delay(900);

          screenNeedsRedraw = true;

        } else {

          protocolMenuIndex = activeProtocol;
          currentPage = PAGE_PROTOCOL_SELECT;
        }
      }

      // =====================================================
      // //des OPEN SWITCH MAPPING MENU
      // =====================================================
      else if (menuIndex == 2) {

        switchMappingMenuIndex = 0;
        currentPage = PAGE_SWITCH_MAPPING_MENU;
      }


      // =====================================================
      // //des OPEN SETTINGS
      // Main-menu indexes moved down by one because
      // Switch Mapping was added.
      // =====================================================
      else if (menuIndex == 3) {
        currentPage = PAGE_SETTINGS;
      }


      // =====================================================
      // //des OPEN SYSTEM
      // =====================================================
      else if (menuIndex == 4) {
        currentPage = PAGE_SYSTEM;
      }


      // =====================================================
      // //des OPEN DEVICE INFO
      // =====================================================
      else if (menuIndex == 5) {
        currentPage = PAGE_DEVICE_INFO;
      }

      screenNeedsRedraw = true;
    }
  }

  // ---------------- RECEIVER PROTOCOL SCREEN ----------------
  else if (currentPage == PAGE_PROTOCOL_SELECT) {

    // =====================================================
    // BACK RETURNS TO MAIN MENU
    // Cancels protocol selection and returns to Main Menu.
    // =====================================================
    if (backLongPressed) {
      protocolMenuIndex = activeProtocol;
      currentPage = PAGE_MAIN_MENU;

      screenNeedsRedraw = true;
    }

    else if (backPressed) {
      protocolMenuIndex--;

      if (protocolMenuIndex < 0) {
        protocolMenuIndex = PROTOCOL_COUNT - 1;
      }

      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // NEXT MOVES PROTOCOL SELECTION
    // Cycles through ELRS, Crossfire, and FrSky.
    // =====================================================
    else if (nextPressed) {
      protocolMenuIndex++;

      if (protocolMenuIndex >= PROTOCOL_COUNT) {
        protocolMenuIndex = 0;
      }

      // =====================================================
      // PROTOCOL SELECTION REDRAW ONLY
      // Do not use page fade when only moving selection.
      // =====================================================
      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // ENTER SAVES SELECTED PROTOCOL
    // Stores selected protocol into flash memory.
    // Later, protocol-aware bind and hardware switching
    // will use activeProtocol.
    // =====================================================
    else if (enterPressed) {
      activeProtocol = protocolMenuIndex;

      // Switch receiver power immediately after saving protocol
      updateReceiverPower();
      startReceiverUART();

      saveSettings();

      gfx->fillRect(35, 178, 170, 22, COLOR_BG);
      gfx->setTextSize(1);
      gfx->setTextColor(COLOR_GREEN);
      gfx->setCursor(70, 186);
      gfx->print("Protocol Saved");

      delay(700);

      currentPage = PAGE_MAIN_MENU;

      screenNeedsRedraw = true;
    }
  }

  // ---------------- BIND CONFIRM SCREEN ----------------
  else if (currentPage == PAGE_BIND_CONFIRM) {

    if (backPressed) {
      currentPage = PAGE_MAIN_MENU;

      screenNeedsRedraw = true;
    }

    else if (enterPressed) {

      // =====================================================
      // //des FINAL AUTO SELECT BIND SAFETY CHECK
      //
      // Prevent any receiver bind command if Auto Select was
      // enabled after this page was opened.
      // =====================================================
      if (autoSelectRadioMode) {

        currentPage = PAGE_MAIN_MENU;
        usePageTransition = false;
        screenNeedsRedraw = true;
        return;
      }

      // =====================================================
      // START PROTOCOL-AWARE BIND
      // =====================================================
      startReceiverBind();

      lastBindPageRefresh = 0;
      lastBindDisplayPhase = -99;
      lastBindDisplayDone = false;
      lastBindDisplayProgress = -1;

      currentPage = PAGE_BIND_RUNNING;
      screenNeedsRedraw = true;
    }
  }

  // ---------------- BIND RUNNING SCREEN ----------------
  else if (currentPage == PAGE_BIND_RUNNING) {

    if (backPressed) {
      currentPage = PAGE_MAIN_MENU;

      screenNeedsRedraw = true;
    }
  }

  // ---------------- SETTINGS SCREEN ----------------
  else if (currentPage == PAGE_SETTINGS) {

    // =====================================================
    // BACK RETURNS TO MAIN MENU
    // Leaves Settings and returns to the main menu.
    // =====================================================
    if (backLongPressed) {
      currentPage = PAGE_MAIN_MENU;

      screenNeedsRedraw = true;
    }

    else if (backPressed) {
      settingsIndex--;

      if (settingsIndex < 0) {
        settingsIndex = SETTINGS_MENU_COUNT - 1;
      }

      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    // NEXT MOVES SETTINGS SELECTION
    // Cycles through Brightness, Timeout and FrSky Link.
    else if (nextPressed) {
      settingsIndex++;

      if (settingsIndex >= SETTINGS_MENU_COUNT) {
        settingsIndex = 0;
      }

      // =====================================================
      // SETTINGS SELECTION REDRAW ONLY
      // Do not use page fade when only moving cursor.
      // =====================================================
      usePageTransition = false;
      screenNeedsRedraw = true;
    }
    // =====================================================
    // ENTER OPENS SELECTED SETTINGS PAGE
    //
    // 0 = Brightness
    // 1 = Screen Timeout
    // 2 = Auto Select Radio Mode
    // 3 = Auto Return
    // 4 = FrSky Link Detection
    // =====================================================
    else if (enterPressed) {

      if (settingsIndex == 0) {
        currentPage = PAGE_BRIGHTNESS;
      }

      else if (settingsIndex == 1) {
        currentPage = PAGE_SCREEN_TIMEOUT;
      }

      // =====================================================
      // //des TOGGLE AUTO SELECT RADIO MODE
      //
      // ENTER changes Auto Select between ON and OFF.
      // The setting is immediately saved to flash.
      //
      // Automatic receiver searching is added in the next stage.
      // Manual protocol operation remains unchanged for now.
      // =====================================================
      // =====================================================
      // //des TOGGLE AUTO SELECT RADIO MODE
      //
      // ON:
      // Immediately power all three receivers and search.
      //
      // OFF:
      // Stop searching and retain the currently active
      // receiver as the manual protocol.
      // =====================================================
      else if (settingsIndex == 2) {

        autoSelectRadioMode = !autoSelectRadioMode;

        if (autoSelectRadioMode) {

          startAutoProtocolSearch();

        } else {

          stopAutoProtocolSearch();

          // Keep the last detected protocol selected in
          // the manual Receiver Protocol menu.
          protocolMenuIndex = activeProtocol;
        }

        saveSettings();

        usePageTransition = false;
        screenNeedsRedraw = true;
      }

      // =====================================================
      // //des OPEN FRSKY LINK DETECTION PAGE
      // FrSky Link is now Settings item number 3.
      // =====================================================
      // =====================================================
      // //des OPEN AUTO RETURN SETTING PAGE
      // =====================================================
      else if (settingsIndex == 3) {

        currentPage = PAGE_AUTO_RETURN;
      }

      // =====================================================
      // //des OPEN FRSKY LINK DETECTION PAGE
      //
      // FrSky Link is now Settings item number 4.
      // =====================================================
      else if (settingsIndex == 4) {

        frskyLinkMenuIndex = frskyLinkMode;

        currentPage = PAGE_FRSKY_LINK_MODE;
      }

      screenNeedsRedraw = true;
    }
  }
  // ---------------- BRIGHTNESS SCREEN ----------------
  else if (currentPage == PAGE_BRIGHTNESS) {

    // =====================================================
    // BACK LOWERS BRIGHTNESS
    // Single press lowers once.
    // Holding BACK keeps lowering smoothly.
    // =====================================================
    if (backPressed || digitalRead(BTN_BACK) == LOW) {

      if (millis() - lastBrightnessAdjustTime >= BRIGHTNESS_HOLD_REPEAT_MS) {
        lastBrightnessAdjustTime = millis();

        screenBrightness -= BRIGHTNESS_STEP;

        if (screenBrightness < BRIGHTNESS_MIN) {
          screenBrightness = BRIGHTNESS_MIN;
        }

        updateBrightnessValue();
      }
    }

    // =====================================================
    // NEXT RAISES BRIGHTNESS
    // Single press raises once.
    // Holding NEXT keeps raising smoothly.
    // =====================================================
    else if (nextPressed || digitalRead(BTN_NEXT) == LOW) {

      if (millis() - lastBrightnessAdjustTime >= BRIGHTNESS_HOLD_REPEAT_MS) {
        lastBrightnessAdjustTime = millis();

        screenBrightness += BRIGHTNESS_STEP;

        if (screenBrightness > BRIGHTNESS_MAX) {
          screenBrightness = BRIGHTNESS_MAX;
        }

        updateBrightnessValue();
      }
    }

    // ---------------- ENTER SAVES BRIGHTNESS ----------------
    else if (enterPressed) {

      // =====================================================
      // BRIGHTNESS SAVE CONFIRMATION
      // Saves brightness to flash memory and briefly shows
      // a confirmation message before returning to Settings.
      // =====================================================
      saveSettings();

      gfx->fillRect(35, 170, 170, 22, COLOR_BG);
      gfx->setTextSize(1);
      gfx->setTextColor(COLOR_GREEN);
      gfx->setCursor(78, 178);
      gfx->print("Brightness Saved");

      delay(700);

      currentPage = PAGE_SETTINGS;
      screenNeedsRedraw = true;
    }
  }

  // ---------------- SCREEN TIMEOUT SCREEN ----------------
  else if (currentPage == PAGE_SCREEN_TIMEOUT) {

    // =====================================================
    // BACK RETURNS TO SETTINGS
    // Cancels editing and returns to Settings page.
    // =====================================================
    if (backPressed) {
      currentPage = PAGE_SETTINGS;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // NEXT CHANGES TIMEOUT OPTION
    // Cycles through Never, 15 sec, 30 sec, etc.
    // =====================================================
    else if (nextPressed) {
      timeoutIndex++;

      if (timeoutIndex >= sizeof(timeoutValues) / sizeof(timeoutValues[0])) {
        timeoutIndex = 0;
      }

      updateScreenTimeoutValue();
    }

    // =====================================================
    // ENTER SAVES TIMEOUT
    // Saves selected timeout to flash memory.
    // =====================================================
    else if (enterPressed) {
      saveSettings();

      gfx->fillRect(35, 160, 170, 22, COLOR_BG);
      gfx->setTextSize(1);
      gfx->setTextColor(COLOR_GREEN);
      gfx->setCursor(78, 168);
      gfx->print("Timeout Saved");

      delay(700);

      currentPage = PAGE_SETTINGS;
      screenNeedsRedraw = true;
    }
  }

  // =====================================================
  // //des AUTO RETURN SETTING SCREEN
  // =====================================================
  else if (currentPage == PAGE_AUTO_RETURN) {

    // BACK cancels and returns to Settings.
    if (backPressed) {

      currentPage = PAGE_SETTINGS;
      screenNeedsRedraw = true;
    }

    // NEXT cycles through OFF, 5, 10, 15 and 30 seconds.
    else if (nextPressed) {

      autoReturnIndex++;

      if (autoReturnIndex >= sizeof(autoReturnValues) / sizeof(autoReturnValues[0])) {

        autoReturnIndex = 0;
      }

      updateAutoReturnValue();
    }

    // ENTER saves the selected Auto Return setting.
    else if (enterPressed) {

      saveSettings();

      gfx->fillRect(
        35,
        160,
        170,
        22,
        COLOR_BG);

      gfx->setTextSize(1);
      gfx->setTextColor(COLOR_GREEN);
      gfx->setCursor(68, 168);
      gfx->print("Auto Return Saved");

      delay(700);

      currentPage = PAGE_SETTINGS;

      // Begin a new inactivity period after returning.
      lastUiActivityTime = millis();

      screenNeedsRedraw = true;
    }
  }

  // =====================================================
  // //des FRSKY LINK MODE SCREEN
  // =====================================================
  else if (currentPage == PAGE_FRSKY_LINK_MODE) {

    // =====================================================
    // HOLD BACK CANCELS AND RETURNS TO SETTINGS
    //
    // A long press on BACK leaves the FrSky Link page
    // without saving the temporary selection.
    //
    // The selection returns to the currently saved mode.
    // =====================================================
    if (backLongPressed) {
      frskyLinkMenuIndex = frskyLinkMode;

      currentPage = PAGE_SETTINGS;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // SHORT BACK MOVES SELECTION UP
    //
    // A short BACK press does not leave this page.
    // It cycles backward between:
    //
    // 0 = Internal
    // 1 = CH16 Signal
    // =====================================================
    else if (backPressed) {
      frskyLinkMenuIndex--;

      if (frskyLinkMenuIndex < 0) {
        frskyLinkMenuIndex = FRSKY_LINK_MODE_COUNT - 1;
      }

      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // NEXT CHANGES DETECTION MODE
    // Cycles between Internal and CH16 Signal.
    // =====================================================
    else if (nextPressed) {
      frskyLinkMenuIndex++;

      if (frskyLinkMenuIndex >= FRSKY_LINK_MODE_COUNT) {
        frskyLinkMenuIndex = 0;
      }

      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // ENTER SAVES FRSKY LINK MODE
    // Copies temporary selection into active setting,
    // stores it in flash and returns to Settings.
    // =====================================================
    else if (enterPressed) {
      frskyLinkMode = frskyLinkMenuIndex;

      saveSettings();

      gfx->fillRect(30, 202, 180, 15, COLOR_BG);
      gfx->setTextSize(1);
      gfx->setTextColor(COLOR_GREEN);
      gfx->setCursor(70, 205);
      gfx->print("FrSky Mode Saved");

      delay(700);

      currentPage = PAGE_SETTINGS;
      screenNeedsRedraw = true;
    }
  }

  // ---------------- DEVICE INFO SCREEN ----------------
  else if (currentPage == PAGE_DEVICE_INFO) {

    // =====================================================
    // BACK RETURNS TO MAIN MENU
    // Device Info is read-only, so only BACK is needed.
    // =====================================================
    if (backPressed) {
      currentPage = PAGE_MAIN_MENU;

      screenNeedsRedraw = true;
    }
  }

  // ---------------- SYSTEM SCREEN ----------------
  else if (currentPage == PAGE_SYSTEM) {

    // =====================================================
    // BACK RETURNS TO MAIN MENU
    // Leaves System page and returns to Main Menu.
    // =====================================================
    if (backLongPressed) {
      currentPage = PAGE_MAIN_MENU;

      screenNeedsRedraw = true;
    }

    else if (backPressed) {
      systemIndex--;

      if (systemIndex < 0) {
        systemIndex = SYSTEM_MENU_COUNT - 1;
      }

      usePageTransition = false;
      screenNeedsRedraw = true;
    }
    // =====================================================
    // NEXT MOVES SYSTEM SELECTION
    // Cycles between Reboot and Factory Reset.
    // =====================================================
    else if (nextPressed) {
      systemIndex++;

      if (systemIndex >= SYSTEM_MENU_COUNT) {
        systemIndex = 0;
      }
      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // ENTER RUNS SELECTED SYSTEM ACTION
    // 0 = Reboot Device
    // 1 = Factory Reset
    // =====================================================
    else if (enterPressed) {

      // ---------------- REBOOT DEVICE ----------------
      if (systemIndex == 0) {
        gfx->fillScreen(COLOR_BG);
        drawTopBar();

        gfx->setTextSize(2);
        gfx->setTextColor(COLOR_GREEN);
        gfx->setCursor(55, 90);
        gfx->print("Rebooting");

        delay(700);
        ESP.restart();
      }

      // ---------------- FACTORY RESET ----------------
      else if (systemIndex == 1) {
        gfx->fillScreen(COLOR_BG);
        drawTopBar();

        gfx->setTextSize(2);
        gfx->setTextColor(COLOR_YELLOW);
        gfx->setCursor(35, 80);
        gfx->print("Factory Reset");

        gfx->setTextSize(1);
        gfx->setTextColor(COLOR_WHITE);
        gfx->setCursor(45, 115);
        gfx->print("Clearing settings...");

        factoryResetSettings();

        delay(900);
        ESP.restart();
      }
    }
  }

  // =====================================================
  // //des SWITCH MAPPING MENU BUTTON HANDLING
  // =====================================================
  else if (currentPage == PAGE_SWITCH_MAPPING_MENU) {

    // =====================================================
    // //des HOLD BACK RETURNS TO MAIN MENU
    //
    // When the user holds the physical BACK button while
    // inside the Switch Mapping menu, return to the parent
    // Main Menu.
    //
    // usePageTransition is enabled so the return behaves the
    // same as the other submenu pages.
    // =====================================================
    if (backLongPressed) {

      currentPage =
        PAGE_MAIN_MENU;

      usePageTransition = true;
      screenNeedsRedraw = true;
    }

    // Short BACK moves selection upward.
    else if (backPressed) {

      switchMappingMenuIndex--;

      if (switchMappingMenuIndex < 0) {
        switchMappingMenuIndex =
          SWITCH_MAPPING_MENU_COUNT - 1;
      }

      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    // NEXT moves selection downward.
    else if (nextPressed) {

      switchMappingMenuIndex++;

      if (
        switchMappingMenuIndex >= SWITCH_MAPPING_MENU_COUNT) {

        switchMappingMenuIndex = 0;
      }

      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    // ENTER opens selected item.
    else if (enterPressed) {

      // =====================================================
      // //des OPEN CHANNEL WIZARD
      // =====================================================
      if (switchMappingMenuIndex == 0) {

        startSwitchWizard();
      }


      // =====================================================
      // //des OPEN SAVED MAPPING VIEW
      //
      // During Auto Search scanning:
      //
      // Keep the protocol that the user previously selected.
      // The user can cycle through all protocol mappings.
      //
      // After Auto Search has connected:
      //
      // Always open the mapping for the connected protocol.
      // This prevents displaying ELRS mapping while Crossfire
      // is actually connected.
      // =====================================================
      else if (switchMappingMenuIndex == 1) {

        bool autoSearchIsScanning =
          autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING;


        // =====================================================
        // //des USE CONNECTED PROTOCOL WHEN NOT SCANNING
        // =====================================================
        if (!autoSearchIsScanning) {

          switchMappingViewProtocol =
            activeProtocol;
        }


        // Protect against an invalid runtime value.
        if (
          switchMappingViewProtocol >= PROTOCOL_COUNT) {

          switchMappingViewProtocol =
            RX_PROTOCOL_ELRS;
        }


        switchMappingViewPage = 0;

        currentPage =
          PAGE_SWITCH_MAPPING_VIEW;

        usePageTransition = true;
        screenNeedsRedraw = true;
      }

      // =====================================================
      // //des OPEN EDIT ONE SWITCH
      // =====================================================
      else if (switchMappingMenuIndex == 2) {

        openSwitchEditSelectPage();
      }


      // =====================================================
      // //des OPEN LIVE SWITCH TEST PAGE
      // =====================================================
      else if (switchMappingMenuIndex == 3) {

        switchTestFunctionIndex =
          SWITCH_FUNCTION_ARM;

        switchTestListTop = 0;

        switchTestLiveStateInitialized = false;

        lastSwitchTestButtons =
          0xFFFFFFFFUL;

        currentPage =
          PAGE_SWITCH_TEST;

        usePageTransition = true;
        screenNeedsRedraw = true;
      }


      // =====================================================
      // //des OPEN PROFILE SELECTION
      // Profile selection moves from index 3 to index 4 after
      // adding Switch Test.
      // =====================================================
      else if (switchMappingMenuIndex == 4) {

        switchProfileMenuIndex =
          activeSwitchProfile;

        currentPage =
          PAGE_SWITCH_PROFILE_SELECT;

        usePageTransition = true;
        screenNeedsRedraw = true;
      }
    }
  }

  // =====================================================
  // //des SAVED SWITCH MAPPING PAGE BUTTON HANDLING
  //
  // BACK:
  //
  // On second list page:
  // Return to first list page.
  //
  // On first list page:
  // Return to Switch Mapping menu.
  //
  // ENTER:
  //
  // Cycle displayed protocol:
  //
  // ELRS -> Crossfire -> FrSky -> ELRS
  //
  // This changes only the displayed mapping.
  // It does not switch receiver hardware.
  //
  // NEXT:
  //
  // Move to the next list page.
  // Final page wraps to first page.
  // =====================================================
  else if (
    currentPage == PAGE_SWITCH_MAPPING_VIEW) {

    // =====================================================
    // //des HOLD BACK RETURNS TO SWITCH MAPPING MENU
    //
    // Holding the physical BACK button always exits the
    // View Mapping page and returns to its parent menu.
    //
    // This removes the previous confusing behavior where
    // BACK sometimes changed the mapping list page and
    // sometimes exited the page.
    // =====================================================
    if (backLongPressed) {

      currentPage =
        PAGE_SWITCH_MAPPING_MENU;

      usePageTransition = true;
      screenNeedsRedraw = true;
    }


    // =====================================================
    // //des SHORT BACK SHOWS PREVIOUS MAPPING LIST PAGE
    //
    // Short BACK only navigates backward through the mapping
    // list pages.
    //
    // It never exits View Mapping.
    //
    // When currently on the first list page, it wraps to the
    // final mapping list page.
    // =====================================================
    else if (backPressed) {

      if (switchMappingViewPage == 0) {

        switchMappingViewPage =
          SWITCH_MAPPING_VIEW_PAGE_COUNT - 1;

      } else {

        switchMappingViewPage--;
      }

      usePageTransition = false;
      screenNeedsRedraw = true;
    }


    // =====================================================
    // //des ENTER CHANGES DISPLAYED PROTOCOL ONLY WHILE
    // AUTO SEARCH IS SCANNING
    //
    // During scanning:
    //
    // There is no connected receiver yet, so the user may
    // inspect ELRS, Crossfire and FrSky mappings.
    //
    // After connection:
    //
    // View Mapping is locked to the connected protocol to
    // avoid showing the wrong mapping.
    // =====================================================
    else if (enterPressed) {

      bool allowProtocolSelection =
        autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING;


      if (allowProtocolSelection) {

        switchMappingViewProtocol++;

        if (
          switchMappingViewProtocol >= PROTOCOL_COUNT) {

          switchMappingViewProtocol =
            RX_PROTOCOL_ELRS;
        }

        usePageTransition = false;
        screenNeedsRedraw = true;

      } else {

        // ===================================================
        // //des RESTORE CONNECTED PROTOCOL
        //
        // Normally it is already synchronized, but this also
        // protects against stale values.
        // ===================================================
        switchMappingViewProtocol =
          activeProtocol;

        usePageTransition = false;
        screenNeedsRedraw = true;
      }
    }


    // =====================================================
    // //des NEXT CHANGES MAPPING LIST PAGE
    // =====================================================
    else if (nextPressed) {

      switchMappingViewPage++;

      if (
        switchMappingViewPage >= SWITCH_MAPPING_VIEW_PAGE_COUNT) {

        switchMappingViewPage = 0;
      }

      usePageTransition = false;
      screenNeedsRedraw = true;
    }
  }

  // =====================================================
  // //des SWITCH TEST PAGE BUTTON HANDLING
  //
  // BACK short:
  // Select previous logical function.
  //
  // ENTER:
  // Exit to Switch Mapping menu.
  //
  // NEXT:
  // Select next logical function.
  //
  // The list scrolls automatically while keeping the
  // highlighted function visible.
  // =====================================================
  else if (currentPage == PAGE_SWITCH_TEST) {

    // =====================================================
    // //des HOLD BACK RETURNS TO SWITCH MAPPING MENU
    //
    // Holding the physical BACK button exits Switch Test
    // and returns to the parent Switch Mapping menu.
    //
    // This matches the navigation behavior used by the
    // other Switch Mapping pages.
    // =====================================================
    if (backLongPressed) {

      currentPage =
        PAGE_SWITCH_MAPPING_MENU;

      usePageTransition = true;
      screenNeedsRedraw = true;
    }


    // =====================================================
    // //des SHORT BACK SELECTS PREVIOUS FUNCTION
    //
    // Short BACK moves to the previous logical switch.
    // It wraps from Arm to the final switch function.
    // =====================================================
    else if (backPressed) {

      if (switchTestFunctionIndex == 0) {

        switchTestFunctionIndex =
          SWITCH_FUNCTION_COUNT - 1;

      } else {

        switchTestFunctionIndex--;
      }

      updateSwitchTestListPosition();

      usePageTransition = false;
      screenNeedsRedraw = true;
    }


    // =====================================================
    // //des ENTER EXITS SWITCH TEST
    // =====================================================
    else if (enterPressed) {

      currentPage =
        PAGE_SWITCH_MAPPING_MENU;

      usePageTransition = true;
      screenNeedsRedraw = true;
    }


    // =====================================================
    // //des NEXT SELECTS NEXT FUNCTION
    // =====================================================
    else if (nextPressed) {

      switchTestFunctionIndex++;

      if (
        switchTestFunctionIndex >= SWITCH_FUNCTION_COUNT) {

        switchTestFunctionIndex = 0;
      }

      updateSwitchTestListPosition();

      usePageTransition = false;
      screenNeedsRedraw = true;
    }
  }

  // =====================================================
  // //des EDIT ONE SWITCH SELECTION BUTTON HANDLING
  //
  // BACK short:
  // Previous logical function.
  //
  // NEXT:
  // Next logical function.
  //
  // ENTER:
  // Begin radio-channel detection.
  //
  // Hold BACK:
  // Return to Switch Mapping menu.
  // =====================================================
  else if (
    currentPage == PAGE_SWITCH_EDIT_SELECT) {

    // =====================================================
    // //des HOLD BACK RETURNS TO SWITCH MAPPING MENU
    // =====================================================
    if (backLongPressed) {

      currentPage =
        PAGE_SWITCH_MAPPING_MENU;

      usePageTransition = true;
      screenNeedsRedraw = true;
    }


    // =====================================================
    // //des SHORT BACK SELECTS PREVIOUS FUNCTION
    // =====================================================
    else if (backPressed) {

      if (switchEditFunctionIndex == 0) {

        switchEditFunctionIndex =
          SWITCH_FUNCTION_COUNT - 1;

      } else {

        switchEditFunctionIndex--;
      }

      updateSwitchEditListPosition();

      usePageTransition = false;
      screenNeedsRedraw = true;
    }


    // =====================================================
    // //des NEXT SELECTS NEXT FUNCTION
    // =====================================================
    else if (nextPressed) {

      switchEditFunctionIndex++;

      if (
        switchEditFunctionIndex >= SWITCH_FUNCTION_COUNT) {

        switchEditFunctionIndex = 0;
      }

      updateSwitchEditListPosition();

      usePageTransition = false;
      screenNeedsRedraw = true;
    }


    // =====================================================
    // //des ENTER STARTS CHANNEL DETECTION
    // =====================================================
    else if (enterPressed) {

      startSwitchEditDetection();
    }
  }

  // =====================================================
  // //des EDIT ONE SWITCH DETECTION BUTTON HANDLING
  //
  // BACK:
  // Cancel without saving.
  //
  // ENTER:
  // Save detected channel.
  //
  // NEXT:
  // Disable or Skip this logical function.
  // =====================================================
  else if (
    currentPage == PAGE_SWITCH_EDIT_DETECT) {

    // =====================================================
    // //des CONTEXT-SENSITIVE EDIT BACK BUTTON
    //
    // Before a channel is detected:
    // Cancel editing.
    //
    // After a channel is detected:
    // Clear it and retry the same logical switch.
    // =====================================================
    if (backPressed) {

      if (
        switchEditDetectedChannel == SWITCH_CHANNEL_SKIPPED) {

        cancelSwitchEditDetection();

      } else {

        retrySwitchEditDetection();
      }
    }


    // =====================================================
    // //des ENTER SAVES DETECTED CHANNEL
    // =====================================================
    else if (enterPressed) {

      if (
        switchEditDetectedChannel == SWITCH_CHANNEL_SKIPPED) {

        gfx->fillRect(
          24,
          187,
          192,
          16,
          COLOR_BG);

        gfx->setTextSize(1);
        gfx->setTextColor(COLOR_YELLOW);
        gfx->setCursor(52, 191);
        gfx->print("Move a switch first");

        delay(600);

        screenNeedsRedraw = true;

      } else {

        saveSwitchEditAssignment();
      }
    }


    // =====================================================
    // //des NEXT DISABLES THE LOGICAL FUNCTION
    //
    // This is the Edit One Switch equivalent of the full
    // wizard's Skip option.
    // =====================================================
    else if (nextPressed) {

      skipSwitchEditAssignment();
    }
  }

  // =====================================================
  // //des SWITCH PROFILE SELECTION BUTTON HANDLING
  //
  // This page selects which complete mapping profile is
  // currently active.
  //
  // BACK short:
  // Move to previous profile.
  //
  // ENTER:
  // Select and save the highlighted profile.
  //
  // NEXT:
  // Move to next profile.
  //
  // Hold BACK:
  // Cancel and return to Switch Mapping menu.
  // =====================================================
  else if (
    currentPage == PAGE_SWITCH_PROFILE_SELECT) {

    // =====================================================
    // //des HOLD BACK CANCELS PROFILE SELECTION
    //
    // Restore the highlighted item to the currently active
    // profile before returning.
    // =====================================================
    if (backLongPressed) {

      switchProfileMenuIndex =
        activeSwitchProfile;

      currentPage =
        PAGE_SWITCH_MAPPING_MENU;

      usePageTransition = true;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // //des SHORT BACK SELECTS PREVIOUS PROFILE
    // =====================================================
    else if (backPressed) {

      if (switchProfileMenuIndex == 0) {

        switchProfileMenuIndex =
          SWITCH_PROFILE_COUNT - 1;

      } else {

        switchProfileMenuIndex--;
      }

      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // //des NEXT SELECTS NEXT PROFILE
    // =====================================================
    else if (nextPressed) {

      switchProfileMenuIndex++;

      if (
        switchProfileMenuIndex >= SWITCH_PROFILE_COUNT) {

        switchProfileMenuIndex = 0;
      }

      usePageTransition = false;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // //des ENTER ACTIVATES AND SAVES PROFILE
    //
    // The selected profile immediately becomes the source
    // for USB switch button mapping.
    // =====================================================
    else if (enterPressed) {

      activeSwitchProfile =
        switchProfileMenuIndex;

      saveSwitchMappings();

      gfx->fillRect(
        25,
        191,
        190,
        18,
        COLOR_BG);

      gfx->setTextSize(1);
      gfx->setTextColor(COLOR_GREEN);
      gfx->setCursor(69, 197);
      gfx->print("Profile Selected");

      delay(700);

      currentPage =
        PAGE_SWITCH_MAPPING_MENU;

      usePageTransition = true;
      screenNeedsRedraw = true;
    }
  }


  // =====================================================
  // //des SWITCH CHANNEL WIZARD BUTTON HANDLING
  //
  // IMPORTANT:
  // This must be a separate currentPage condition.
  //
  // It must not be placed inside the Profile Select page
  // condition.
  //
  // Controls for the current version:
  //
  // BACK short:
  // Skip the current logical switch.
  //
  // ENTER:
  // Confirm the detected physical channel.
  //
  // NEXT short:
  // Exit the wizard and save all assignments already made.
  // =====================================================
  else if (currentPage == PAGE_SWITCH_WIZARD) {

    // =====================================================
    // //des NEXT EXITS THE WIZARD
    //
    // This currently uses a short NEXT press because the
    // firmware does not yet implement nextLongPressed.
    //
    // All previously confirmed or skipped items are saved.
    // The unfinished current item is left unchanged.
    // =====================================================
    if (nextPressed) {

      // =====================================================
      // //des EXIT WIZARD AND SAVE COMPLETED ITEMS
      //
      // Previously confirmed and skipped functions remain
      // saved.
      //
      // The currently unfinished function remains at its
      // previous assignment.
      // =====================================================
      switchWizardActive = false;

      saveSwitchMappings();

      gfx->fillScreen(COLOR_BG);
      drawTopBar();

      gfx->setTextSize(2);
      gfx->setTextColor(COLOR_YELLOW);
      gfx->setCursor(48, 78);
      gfx->print("Wizard Exit");

      gfx->setTextSize(1);
      gfx->setTextColor(COLOR_WHITE);
      gfx->setCursor(33, 116);
      gfx->print("Completed items saved");

      gfx->setCursor(28, 134);
      gfx->print("Current item unchanged");

      delay(900);

      currentPage =
        PAGE_SWITCH_MAPPING_MENU;

      usePageTransition = true;
      screenNeedsRedraw = true;
    }

    // =====================================================
    // //des CONTEXT-SENSITIVE FULL WIZARD BACK BUTTON
    //
    // Before a channel is detected:
    // Skip and disable the current logical function.
    //
    // After a channel is detected:
    // Clear the incorrect detection and retry the same item.
    // =====================================================
    else if (backPressed) {

      if (
        switchWizardDetectedChannel == SWITCH_CHANNEL_SKIPPED) {

        skipSwitchWizardFunction();

      } else {

        retrySwitchWizardDetection();
      }
    }

    // =====================================================
    // //des ENTER CONFIRMS DETECTED CHANNEL
    // =====================================================
    else if (enterPressed) {

      // No switch movement has been detected yet.
      if (
        switchWizardDetectedChannel == SWITCH_CHANNEL_SKIPPED) {

        gfx->fillRect(
          25,
          178,
          190,
          17,
          COLOR_BG);

        gfx->setTextSize(1);
        gfx->setTextColor(COLOR_YELLOW);
        gfx->setCursor(50, 183);
        gfx->print("Move a switch first");

        delay(600);

        screenNeedsRedraw = true;

      } else {

        // =====================================================
        // //des SNAPSHOT MAPPING BEFORE WIZARD CHANGE
        // =====================================================
        int8_t previousMap[SWITCH_FUNCTION_COUNT];

        for (
          uint8_t function = 0;
          function < SWITCH_FUNCTION_COUNT;
          function++) {

          previousMap[function] =
            switchChannelMap
              [switchWizardProfile]
              [switchWizardProtocol]
              [function];
        }


        // =====================================================
        // //des SAVE DETECTED CHANNEL WITH SWAP PROTECTION
        // =====================================================
        assignSwitchChannelWithSwap(
          switchWizardProfile,
          switchWizardProtocol,
          switchWizardFunction,
          switchWizardDetectedChannel);


        // =====================================================
        // //des SHOW EXACT WIZARD MAPPING CHANGES
        // =====================================================
        showMappingChangeConfirmation(
          switchWizardProfile,
          switchWizardProtocol,
          switchWizardFunction,
          previousMap);


        // =====================================================
        // //des REMEMBER LAST CONFIRMED PHYSICAL CHANNEL
        // =====================================================
        switchWizardPreviousChannel =
          switchWizardDetectedChannel;


        advanceSwitchWizard();
      }
    }
  }
}
// =====================================================
// Smoothed LQ for stable LED color
// =====================================================
float filteredLQ = 100.0f;
unsigned long lastPacketTime = 0;
unsigned long linkStartTime = 0;

// =====================================================
// BIND STATE
// =====================================================
unsigned long pressStart = 0;
bool buttonActive = false;
bool buttonOverrideLED = false;

// =====================================================
// CRSF
// =====================================================
#define CRSF_BAUD 420000
#define ELRS_RX_PIN 4
#define CROSSFIRE_RX_PIN 13
#define CRSF_TX_PIN 3

// =====================================================
// CRSF DEVICE ADDRESSES
// Crossfire receiver may send telemetry/link frames
// using receiver address 0xEC.
// If we ignore 0xEC, Link Statistics may never reach
// handleFrame(), causing radio-off to stay stuck online.
// =====================================================
static const uint8_t CRSF_ADDR_RADIO = 0xC8;
static const uint8_t CRSF_ADDR_FLIGHTCTRL = 0xEA;
static const uint8_t CRSF_ADDR_BROADCAST = 0xEE;
static const uint8_t CRSF_ADDR_RECEIVER = 0xEC;

static const uint8_t CRSF_TYPE_RC_CHANNELS_PACKED = 0x16;
static const uint8_t CRSF_TYPE_LINK_STATISTICS = 0x14;

// =====================================================
// PARSER
// =====================================================
enum CrsfState {
  WAIT_ADDR,
  WAIT_LEN,
  WAIT_DATA
};

CrsfState state = WAIT_ADDR;

uint8_t addr = 0;
uint8_t len = 0;
uint8_t buf[64];
uint8_t idx = 0;
uint8_t expected = 0;

// =====================================================
// CRSF PARSER RECOVERY TIMER
// If a frame stops halfway, reset the parser instead of
// waiting forever for the remaining bytes.
// =====================================================
unsigned long lastCrsfByteMicros = 0;

const unsigned long CRSF_INTERBYTE_TIMEOUT_US = 2000;

// =====================================================
// CRC
// =====================================================
uint8_t crsfCrc8(const uint8_t *data, uint8_t len) {
  uint8_t crc = 0;
  while (len--) {
    crc ^= *data++;
    for (int i = 0; i < 8; i++) {
      crc = (crc & 0x80) ? (crc << 1) ^ 0xD5 : (crc << 1);
    }
  }
  return crc;
}

// =====================================================
// RC DECODE
// =====================================================
void crsfDecodeRcChannels(const uint8_t *payload, uint16_t *ch) {

  for (int i = 0; i < 16; i++) {

    uint16_t bitIndex = i * 11;
    uint16_t byteIndex = bitIndex / 8;
    uint8_t shift = bitIndex % 8;

    uint32_t val =
      payload[byteIndex] | (payload[byteIndex + 1] << 8) | (payload[byteIndex + 2] << 16);

    ch[i] = (val >> shift) & 0x7FF;
  }
}

// =====================================================
// AXIS (INVERTED)
// =====================================================
int8_t mapAxis(int16_t v) {
  int16_t centered = v - 1024;
  return (-(centered)) / 8;
}

// =====================================================
// LQ LED (SMOOTH ALARM BREATHING)
// =====================================================
// =====================================================
// LQ LED (SMOOTH COLOR TRANSITION)
// Green (100)
// Yellow (~60)
// Orange -> Red (0)
// =====================================================
void setLQColor(uint8_t lq) {
  if (lq > 100) lq = 100;

  // =====================================================
  // Smooth LQ changes
  // Higher value = slower response
  // =====================================================
  filteredLQ = filteredLQ * 0.90f + lq * 0.10f;

  uint8_t r;
  uint8_t g;

  // =====================================================
  // 0 - 60 : RED -> ORANGE/YELLOW
  // =====================================================
  if (filteredLQ <= 60) {
    r = 255;

    // 0 = red
    // 60 = yellow
    g = map((int)filteredLQ, 0, 60, 0, 255);
  }

  // =====================================================
  // 60 - 100 : YELLOW -> GREEN
  // =====================================================
  else {
    r = map((int)filteredLQ, 60, 100, 255, 0);

    g = 255;
  }

  pixel.setPixelColor(0, pixel.Color(r, g, 0));
  pixel.show();
}

// =====================================================
// //des AUTO SEARCH PURPLE BREATHING LED
//
// Runs only while Auto Select Radio Mode is actively
// searching for ELRS, Crossfire, or FrSky.
//
// The brightness rises and falls smoothly without using
// delay(), so receiver detection, screen updates, and
// button handling continue running normally.
//
// AUTO_SEARCH_PURPLE_BREATH_MS:
// Total duration of one complete breathing cycle.
//
// AUTO_SEARCH_PURPLE_MIN_BRIGHTNESS:
// Prevents the LED from becoming completely dark.
//
// AUTO_SEARCH_PURPLE_MAX_BRIGHTNESS:
// Limits maximum brightness to reduce glare.
// =====================================================
const unsigned long AUTO_SEARCH_PURPLE_BREATH_MS = 3500;

const uint8_t AUTO_SEARCH_PURPLE_MIN_BRIGHTNESS = 2;
const uint8_t AUTO_SEARCH_PURPLE_MAX_BRIGHTNESS = 180;

void updateAutoSearchPurpleBreathingLED() {

  // Position inside the complete breathing cycle.
  unsigned long breathPosition =
    millis() % AUTO_SEARCH_PURPLE_BREATH_MS;

  // Half of the cycle fades brighter.
  // The other half fades darker.
  unsigned long halfCycle =
    AUTO_SEARCH_PURPLE_BREATH_MS / 2;

  uint8_t brightness;

  if (breathPosition < halfCycle) {

    // Fade from minimum brightness to maximum brightness.
    brightness = map(
      breathPosition,
      0,
      halfCycle,
      AUTO_SEARCH_PURPLE_MIN_BRIGHTNESS,
      AUTO_SEARCH_PURPLE_MAX_BRIGHTNESS);

  } else {

    // Fade from maximum brightness back to minimum brightness.
    brightness = map(
      breathPosition,
      halfCycle,
      AUTO_SEARCH_PURPLE_BREATH_MS,
      AUTO_SEARCH_PURPLE_MAX_BRIGHTNESS,
      AUTO_SEARCH_PURPLE_MIN_BRIGHTNESS);
  }

  // Purple = equal red and blue values.
  pixel.setPixelColor(
    0,
    pixel.Color(brightness, 0, brightness));

  pixel.show();
}

// =====================================================
// FRAME HANDLER
// =====================================================
void handleFrame(uint8_t addr, const uint8_t *frame, uint8_t length) {



  // =====================================================
  // DO NOT BLOCK CRSF FRAMES
  // Crossfire must be allowed to connect immediately.
  // UI can ignore display update, but parser must not ignore data.
  // =====================================================
  if (linkStartTime == 0) linkStartTime = millis();

  if (length < 2) return;

  uint8_t type = frame[0];
  uint8_t payloadLen = length - 2;

  // ---------------- RC CHANNELS ----------------
  if (type == CRSF_TYPE_RC_CHANNELS_PACKED && payloadLen == 22) {

    // =====================================================
    // Test print resume when connected to receiver
    // =====================================================
    // Serial.println("RC FRAME OK");

    // =====================================================
    // RC FRAME CONNECTION PROOF
    // ELRS:
    //   RC frame means connected.
    //
    // Crossfire:
    //   RC frame is only accepted before Link Statistics exists.
    //   After Link Statistics is detected, RC frames are NOT allowed
    //   to force receiverConnected true, because radio-off failsafe
    //   frames can keep coming.
    // =====================================================
    if (activeProtocol == RX_PROTOCOL_ELRS) {
      receiverConnected = true;
      lastGoodFrame = millis();
    }

    // =====================================================
    // CROSSFIRE CONNECTION FROM VALID RC FRAMES
    //
    // This restores the same connection method used by
    // the older working v2.1.2 firmware.
    //
    // A valid Crossfire RC channel frame means the receiver
    // is actively sending usable CRSF data to the ESP32.
    // No CH16 or other channel configuration is required.
    // =====================================================
    else if (activeProtocol == RX_PROTOCOL_CROSSFIRE) {

      receiverConnected = true;
      lastGoodFrame = millis();
      lastCrossfireFrameTime = millis();
    }


    // Crossfire connection is handled by CH16 failsafe marker below.

    // =====================================================
    // CROSSFIRE RC FRAME IS STICK DATA ONLY
    // Do not use it as connection proof.
    // Crossfire can keep sending failsafe RC frames after
    // radio is OFF.
    // =====================================================

    uint16_t ch[16];
    crsfDecodeRcChannels(&frame[1], ch);

    // =====================================================
    // COPY LIVE CHANNEL DATA FOR HOME UI
    // =====================================================
    for (int i = 0; i < 16; i++) {
      crsfChannels[i] = ch[i];
    }



    channelDataReady = true;
    packetCounter++;

    // ================= AXES (CH1–CH4) =================
    int8_t x = mapAxis(ch[0]);
    int8_t y = mapAxis(ch[1]);
    int8_t z = mapAxis(ch[2]);
    int8_t rz = mapAxis(ch[3]);

    // =====================================================
    // //des NORMALIZED CRSF SWITCH MAPPING
    //
    // ELRS and Crossfire may use different physical channels,
    // but logical functions always generate the same USB
    // button number.
    //
    // activeProtocol determines which protocol-specific
    // mapping is loaded.
    // =====================================================
    uint32_t buttons =
      buildMappedHidButtons(ch, activeProtocol);

    Gamepad.send(
      x, y, z, rz,
      0, 0,
      8,
      buttons);
  }

  // =====================================================
  // =====================================================
  // LINK STATISTICS / LQ
  //
  // CRSF Link Statistics frame type = 0x14.
  //
  // frame[1] = Uplink RSSI antenna 1
  // frame[2] = Uplink RSSI antenna 2
  // frame[3] = Uplink Link Quality
  //
  // ELRS:
  // Link Statistics supplies the LED LQ value.
  // RC packets control the connected status.
  //
  // Crossfire:
  // LQ above zero means the radio link is connected.
  // LQ zero means the radio link is disconnected.
  // =====================================================
  if (type == CRSF_TYPE_LINK_STATISTICS) {

    if (payloadLen >= 4) {

      uint8_t lq = frame[3];

      if (lq > 100) {
        lq = 100;
      }

      linkQuality = lq;

      // =====================================================
      // CROSSFIRE REAL CONNECTION DETECTION
      // =====================================================
      if (activeProtocol == RX_PROTOCOL_CROSSFIRE) {

        // Keep Link Statistics only for optional LQ display.
        // Connection status is controlled by valid RC frames.
        // Link Statistics is used only for optional LQ display.
        crossfireLQ = lq;
        lastCrossfireLQTime = millis();
        crossfireLinkStatsSeen = true;
      }
    }
  }
}
// =====================================================
// PARSER
// =====================================================
void processByte(uint8_t b) {

  unsigned long nowMicros = micros();

  // =====================================================
  // INCOMPLETE FRAME RECOVERY
  //
  // At 420000 baud, normal CRSF bytes arrive only about
  // 24 microseconds apart.
  //
  // A gap above 2000 microseconds means the previous frame
  // was interrupted or corrupted.
  // =====================================================
  if (state != WAIT_ADDR && lastCrsfByteMicros != 0 && nowMicros - lastCrsfByteMicros > CRSF_INTERBYTE_TIMEOUT_US) {

    state = WAIT_ADDR;
    idx = 0;
    len = 0;
    expected = 0;
  }

  lastCrsfByteMicros = nowMicros;

  switch (state) {

    // =====================================================
    // WAIT FOR VALID CRSF ADDRESS
    // =====================================================
    case WAIT_ADDR:

      if (b == CRSF_ADDR_RADIO || b == CRSF_ADDR_FLIGHTCTRL || b == CRSF_ADDR_BROADCAST || b == CRSF_ADDR_RECEIVER) {

        addr = b;
        state = WAIT_LEN;
      }

      break;

    // =====================================================
    // READ AND VALIDATE CRSF FRAME LENGTH
    // =====================================================
    case WAIT_LEN:

      len = b;

      if (len < 2 || len > sizeof(buf)) {

        state = WAIT_ADDR;
        idx = 0;
        len = 0;
        expected = 0;
        break;
      }

      idx = 0;
      expected = len;
      state = WAIT_DATA;

      break;

    // =====================================================
    // COLLECT FRAME DATA
    // =====================================================
    case WAIT_DATA:

      if (idx >= sizeof(buf)) {

        state = WAIT_ADDR;
        idx = 0;
        len = 0;
        expected = 0;
        break;
      }

      buf[idx++] = b;

      if (idx >= expected) {

        uint8_t calculatedCrc =
          crsfCrc8(buf, expected - 1);

        uint8_t receivedCrc =
          buf[expected - 1];

        if (calculatedCrc == receivedCrc) {
          handleFrame(addr, buf, expected);
        }

        state = WAIT_ADDR;
        idx = 0;
        len = 0;
        expected = 0;
      }

      break;
  }
}


// // =====================================================
// // AK SIMLINK INITIALIZE SCREEN
// // Logo + initializing text + progress bar
// // =====================================================
// void showInitScreen() {

//   // Clear screen to black
//   gfx->fillScreen(COLOR_BG);

//   // Center logo
//   int logoX = (240 - AK_LOGO_W) / 2;
//   int logoY = 20;

//   // Draw logo in white
//   gfx->drawBitmap(
//     logoX,
//     logoY,
//     akLogoBitmap,
//     AK_LOGO_W,
//     AK_LOGO_H,
//     COLOR_WHITE);

//   // Initializing text
//   gfx->setTextColor(COLOR_WHITE);
//   gfx->setTextSize(2);
//   gfx->setCursor(38, 155);
//   gfx->print("Initializing");

//   // Progress bar outline
//   gfx->drawRect(40, 190, 160, 12, COLOR_WHITE);

//   // Progress bar animation
//   for (int p = 0; p <= 100; p += 5) {
//     int fillW = map(p, 0, 100, 0, 156);
//     gfx->fillRect(42, 192, fillW, 8, COLOR_WHITE);
//     delay(60);
//   }

//   // Firmware version
//   gfx->setTextSize(1);
//   gfx->setCursor(105, 220);
//   gfx->print(FW_VERSION);

//   delay(500);
// }


// =====================================================
// LOAD SETTINGS FROM FLASH
// Loads saved brightness.
// If nothing saved yet, uses default 200.
// =====================================================
void loadSettings() {
  prefs.begin("ak_settings", true);

  screenBrightness = prefs.getInt("brightness", 200);
  // =====================================================
  // LOAD SCREEN TIMEOUT
  // Restore the user's saved timeout option.
  // Default = 30 seconds (Index 2)
  // =====================================================
  timeoutIndex = prefs.getInt("timeout", 2);

  // =====================================================
  // //des LOAD AUTO RETURN SETTING
  //
  // Devices upgrading from an earlier firmware will not
  // have this key, so the default is 10 seconds/index 2.
  // =====================================================
  autoReturnIndex = prefs.getInt("auto_return", 2);

  // =====================================================
  // LOAD RECEIVER PROTOCOL
  // Restore selected receiver protocol from flash.
  // Default = ELRS.
  // =====================================================
  activeProtocol = prefs.getInt("protocol", RX_PROTOCOL_ELRS);
  protocolMenuIndex = activeProtocol;

  // =====================================================
  // //des LOAD AUTO SELECT RADIO MODE
  //
  // Existing devices default to Manual Mode because
  // the saved value will not exist yet.
  // =====================================================
  autoSelectRadioMode = prefs.getBool("auto_radio", false);

  // =====================================================
  // LOAD FRSKY LINK DETECTION MODE
  //
  // Default = Internal.
  // Existing users upgrading firmware will automatically
  // receive Internal mode until they change the setting.
  // =====================================================
  frskyLinkMode = prefs.getInt(
    "frsky_link",
    FRSKY_LINK_INTERNAL);

  frskyLinkMenuIndex = frskyLinkMode;

  prefs.end();




  // =====================================================
  // VALIDATE BRIGHTNESS VALUE
  // Prevent invalid brightness values from flash memory.
  // Uses BRIGHTNESS_MIN / BRIGHTNESS_MAX so future changes
  // only need to be adjusted at the top of the code.
  // =====================================================
  if (screenBrightness < BRIGHTNESS_MIN) screenBrightness = BRIGHTNESS_MIN;
  if (screenBrightness > BRIGHTNESS_MAX) screenBrightness = BRIGHTNESS_MAX;

  // =====================================================
  // VALIDATE SCREEN TIMEOUT
  // Prevent invalid values if flash memory is corrupted.
  // =====================================================
  if (timeoutIndex < 0) timeoutIndex = 0;

  if (timeoutIndex >= sizeof(timeoutValues) / sizeof(timeoutValues[0])) {
    timeoutIndex = 2;
  }

  // =====================================================
  // //des VALIDATE AUTO RETURN SETTING
  // =====================================================
  if (autoReturnIndex < 0 || autoReturnIndex >= sizeof(autoReturnValues) / sizeof(autoReturnValues[0])) {

    autoReturnIndex = 2;
  }

  // =====================================================
  // VALIDATE RECEIVER PROTOCOL
  // Prevent invalid protocol values from flash memory.
  // =====================================================
  if (activeProtocol < 0) activeProtocol = RX_PROTOCOL_ELRS;

  if (activeProtocol >= PROTOCOL_COUNT) {
    activeProtocol = RX_PROTOCOL_ELRS;
  }

  protocolMenuIndex = activeProtocol;

  // =====================================================
  // VALIDATE FRSKY LINK MODE
  // Prevent invalid flash values from causing array errors.
  // =====================================================
  if (frskyLinkMode < 0 || frskyLinkMode >= FRSKY_LINK_MODE_COUNT) {
    frskyLinkMode = FRSKY_LINK_INTERNAL;
  }

  frskyLinkMenuIndex = frskyLinkMode;
}

// =====================================================
// //des SAVE SWITCH PROFILES AND CHANNEL MAPPINGS
// =====================================================
void saveSwitchMappings() {

  prefs.begin("ak_switches", false);

  prefs.putUChar(
    "active_profile",
    activeSwitchProfile);

  prefs.putBytes(
    "channel_map",
    switchChannelMap,
    sizeof(switchChannelMap));

  prefs.end();
}


// =====================================================
// //des LOAD SWITCH PROFILES AND CHANNEL MAPPINGS
//
// Default mapping is loaded first.
//
// If valid saved data exists, it replaces the defaults.
// This ensures older firmware upgrades remain compatible.
// =====================================================
void loadSwitchMappings() {

  loadDefaultSwitchMappings();

  prefs.begin("ak_switches", true);

  activeSwitchProfile =
    prefs.getUChar("active_profile", 0);

  size_t storedSize =
    prefs.getBytesLength("channel_map");

  if (storedSize == sizeof(switchChannelMap)) {

    prefs.getBytes(
      "channel_map",
      switchChannelMap,
      sizeof(switchChannelMap));
  }

  prefs.end();

  if (
    activeSwitchProfile >= SWITCH_PROFILE_COUNT) {

    activeSwitchProfile = 0;
  }

  // Validate every stored mapping.
  for (uint8_t profile = 0;
       profile < SWITCH_PROFILE_COUNT;
       profile++) {

    for (uint8_t protocol = 0;
         protocol < PROTOCOL_COUNT;
         protocol++) {

      for (uint8_t function = 0;
           function < SWITCH_FUNCTION_COUNT;
           function++) {

        int8_t channel =
          switchChannelMap
            [profile]
            [protocol]
            [function];

        if (
          channel != SWITCH_CHANNEL_SKIPPED && (channel < SWITCH_CHANNEL_FIRST || channel > SWITCH_CHANNEL_LAST)) {

          switchChannelMap
            [profile]
            [protocol]
            [function] =
              SWITCH_CHANNEL_FIRST + function;
        }
      }
    }
  }
}


// =====================================================
// SAVE SETTINGS TO FLASH
// Saves brightness so it stays after reboot.
// =====================================================
void saveSettings() {
  prefs.begin("ak_settings", false);

  prefs.putInt("brightness", screenBrightness);
  // =====================================================
  // SAVE SCREEN TIMEOUT
  // Store the selected screen timeout option in flash.
  // timeoutIndex points to timeoutValues[] and timeoutLabels[].
  // =====================================================
  prefs.putInt("timeout", timeoutIndex);

  // =====================================================
  // //des SAVE AUTO RETURN SETTING
  // =====================================================
  prefs.putInt("auto_return", autoReturnIndex);

  prefs.putInt("protocol", activeProtocol);

  // =====================================================
  // //des SAVE AUTO SELECT RADIO MODE
  // =====================================================
  prefs.putBool("auto_radio", autoSelectRadioMode);

  // =====================================================
  // SAVE FRSKY LINK DETECTION MODE
  // 0 = Internal SBUS failsafe
  // 1 = CH16 Signal
  // =====================================================
  prefs.putInt("frsky_link", frskyLinkMode);

  prefs.end();
}

// =====================================================
// START RECEIVER UART
// ELRS and Crossfire both use CRSF baud,
// but they listen on different GPIO RX pins.
// =====================================================
void startReceiverUART() {

  CrsfSerial.end();

  // Larger UART RX buffer prevents CRSF data loss while
  // the TFT or USB HID code briefly occupies the CPU.
  CrsfSerial.setRxBufferSize(1024);

  state = WAIT_ADDR;
  idx = 0;
  len = 0;
  expected = 0;
  lastCrsfByteMicros = 0;

  // =====================================================
  // //des START UART FOR SELECTED PROTOCOL
  //
  // ELRS and Crossfire share HardwareSerial 1 but use
  // different GPIO RX pins.
  //
  // FrSky uses the separate SbusSerial port, so CrsfSerial
  // must remain stopped while FrSky is being checked.
  // This prevents ELRS data from being incorrectly accepted
  // while Auto Search is testing FrSky.
  // =====================================================
  if (activeProtocol == RX_PROTOCOL_ELRS) {

    CrsfSerial.begin(
      CRSF_BAUD,
      SERIAL_8N1,
      ELRS_RX_PIN,
      CRSF_TX_PIN);

  } else if (activeProtocol == RX_PROTOCOL_CROSSFIRE) {

    CrsfSerial.begin(
      CRSF_BAUD,
      SERIAL_8N1,
      CROSSFIRE_RX_PIN,
      CRSF_TX_PIN);

  } else if (activeProtocol == RX_PROTOCOL_FRSKY) {

    // FrSky uses SbusSerial.
    // CrsfSerial remains stopped.
  }

  receiverConnected = false;
  channelDataReady = false;
  linkQuality = 0;
  displayLQ = 0;
  packetCounter = 0;
  lastGoodFrame = millis();
  crossfireLinkStatsSeen = false;
  crossfireStartupTime = 0;
  crossfireLQ = 0;
  lastCrossfireLQTime = 0;
}

// =====================================================
// //des SELECT CURRENT AUTO SEARCH PROTOCOL
//
// Changes the protocol input that the firmware is
// currently listening to.
//
// All three receivers remain powered while scanning.
// Only the UART/SBUS input being inspected changes.
// =====================================================
void selectAutoSearchProtocol(int protocol) {

  if (protocol < RX_PROTOCOL_ELRS || protocol > RX_PROTOCOL_FRSKY) {
    protocol = RX_PROTOCOL_ELRS;
  }

  autoSearchProtocol = protocol;
  activeProtocol = protocol;

  // Reset all previous connection data before listening
  // to the newly selected receiver.
  receiverConnected = false;
  channelDataReady = false;

  linkQuality = 0;
  displayLQ = 0;

  lastGoodFrame = millis();

  crossfireLinkStatsSeen = false;
  crossfireStartupTime = 0;
  crossfireLQ = 0;
  lastCrossfireLQTime = 0;

  // Reset FrSky frame collection so a partial frame from
  // an earlier scan cannot be accepted.
  sbusIndex = 0;
  lastSbusFrameTime = micros();

  // Start the correct CRSF RX pin.
  // For FrSky this stops CrsfSerial because FrSky uses
  // the separate SbusSerial port.
  startReceiverUART();

  autoSearchProtocolStartTime = millis();

  // Ignore connection results briefly after switching.
  autoSearchIgnoreUntil =
    millis() + AUTO_SEARCH_SETTLE_TIME_MS;

  // =====================================================
  // //des DO NOT REDRAW SCREEN FOR EACH SEARCH PROTOCOL
  //
  // Auto Search changes internally between:
  // ELRS -> Crossfire -> FrSky.
  //
  // The Home screen already shows the stable message:
  // "AUTO SEARCH - Finding radio..."
  //
  // Redrawing here every 1.2 seconds clears the entire
  // TFT and causes visible flickering.
  //
  // Do not set screenNeedsRedraw here.
  // =====================================================
}


// =====================================================
// //des START AUTO PROTOCOL SEARCH
//
// Called:
// - During boot when Auto Select is ON.
// - Immediately when Auto Select is enabled.
// - After the selected receiver has been disconnected
//   for five seconds.
//
// All receivers are powered before scanning begins.
// =====================================================
void startAutoProtocolSearch() {

  if (!autoSelectRadioMode) return;
  if (bindActive) return;

  autoSearchState = AUTO_SEARCH_SCANNING;

  // =====================================================
  // //des REDRAW LIVE DATA PAGES WHEN AUTO SEARCH STARTS
  //
  // Channel Monitor and Switch Test must stop showing data
  // from the previously connected receiver.
  //
  // Both pages switch to their stable Auto Search message.
  // =====================================================
  if (
    currentPage == PAGE_CHANNEL_MONITOR || currentPage == PAGE_SWITCH_TEST) {

    usePageTransition = false;
    screenNeedsRedraw = true;
  }

  autoSearchDisconnectStartTime = 0;

  // =====================================================
  // //des START ELRS 50-SECOND AUTO-SEARCH REBOOT TIMER
  // =====================================================
  autoSearchElrsRebootTimer = millis();
  autoSearchElrsPowerOffTime = 0;
  autoSearchElrsRebootActive = false;

  // =====================================================
  // //des RESET AUTO SEARCH DOT ANIMATION
  // =====================================================
  lastAutoSearchDotUpdate = millis();
  autoSearchDotStep = 0;

  // Power all receivers during detection.
  powerAllReceivers();

  // Start every new search from ELRS.
  selectAutoSearchProtocol(RX_PROTOCOL_ELRS);

  // =====================================================
  // //des DRAW AUTO SEARCH SCREEN ONCE
  //
  // Redraw only when Auto Search first begins.
  // Internal ELRS/Crossfire/FrSky scan changes will not
  // redraw the screen.
  // =====================================================
  usePageTransition = false;
  screenNeedsRedraw = true;
}


// =====================================================
// //des STOP AUTO PROTOCOL SEARCH
//
// Used when Auto Select is disabled.
//
// The currently selected protocol remains active and
// normal manual receiver power control is restored.
// =====================================================
void stopAutoProtocolSearch() {

  autoSearchState = AUTO_SEARCH_IDLE;
  autoSearchDisconnectStartTime = 0;

  // =====================================================
  // //des CANCEL ELRS AUTO-SEARCH REBOOT
  // =====================================================
  autoSearchElrsRebootActive = false;
  autoSearchElrsPowerOffTime = 0;
  autoSearchElrsRebootTimer = 0;

  // Keep only the current receiver powered.
  updateReceiverPower();
  startReceiverUART();

  // =====================================================
  // //des RESTORE NORMAL HOME SCREEN WITHOUT FADE
  // =====================================================
  usePageTransition = false;
  screenNeedsRedraw = true;
}


// =====================================================
// //des LOCK AUTO-DETECTED PROTOCOL
//
// Called when the current receiver produces a valid
// connected signal.
//
// The detected protocol becomes active and the other
// two receivers are powered off.
// =====================================================
void lockAutoProtocol(int protocol) {

  if (!autoSelectRadioMode) return;

  // =====================================================
  // //des STORE THE SUCCESSFULLY CONNECTED PROTOCOL
  // =====================================================
  activeProtocol = protocol;
  protocolMenuIndex = protocol;
  autoSearchProtocol = protocol;


  // =====================================================
  // //des KEEP VIEW MAPPING SYNCHRONIZED
  //
  // During Auto Search scanning, View Mapping may be used to
  // inspect ELRS, Crossfire or FrSky manually.
  //
  // Once a real receiver connects, View Mapping must
  // automatically follow that connected protocol.
  //
  // Example:
  //
  // User is viewing ELRS mapping
  // Crossfire connects
  // View Mapping immediately changes to Crossfire
  // =====================================================
  switchMappingViewProtocol =
    protocol;


  autoSearchState =
    AUTO_SEARCH_LOCKED;
  autoSearchDisconnectStartTime = 0;

  // =====================================================
  // //des STOP ELRS REBOOT AFTER PROTOCOL LOCK
  // =====================================================
  autoSearchElrsRebootActive = false;
  autoSearchElrsPowerOffTime = 0;
  autoSearchElrsRebootTimer = 0;

  // Turn off the two receivers that did not win.
  updateReceiverPower();

  // Make sure UART remains assigned to the winner.
  startReceiverUART();

  // Save the detected protocol so the UI and device info
  // retain the most recent successful receiver.
  saveSettings();

  // =====================================================
  // //des REDRAW ONCE AFTER AUTO SEARCH LOCKS
  //
  // Replace the Auto Search message with the normal Home
  // screen after a receiver has been detected.
  // No fade is needed because both are Home screen states.
  // =====================================================
  usePageTransition = false;
  screenNeedsRedraw = true;
}


// =====================================================
// //des UPDATE AUTO PROTOCOL SEARCH
//
// SCANNING:
// - Listen to the current protocol.
// - Lock it when a valid connection appears.
// - Otherwise rotate after 1.2 seconds.
//
// LOCKED:
// - Continue using the winning receiver.
// - If disconnected continuously for five seconds,
//   power all receivers and search again.
// =====================================================
void updateAutoProtocolSearch() {

  if (!autoSelectRadioMode) {

    if (autoSearchState != AUTO_SEARCH_IDLE) {
      stopAutoProtocolSearch();
    }

    return;
  }

  // Do not interfere with receiver binding.
  if (bindActive) return;

  // =====================================================
  // //des PAUSE AUTO PROTOCOL CHANGES DURING CHANNEL SETUP
  //
  // The wizard and Edit One Switch lock onto the protocol
  // that was active when setup began.
  //
  // Auto Search must not rotate to another receiver while
  // channel movement is being detected, because that could
  // read one protocol's channel data and save it into a
  // different protocol's mapping.
  //
  // Receiver data continues updating normally. Only the
  // automatic protocol switching process is paused.
  // =====================================================
  if (
    switchWizardActive || switchEditActive || currentPage == PAGE_SWITCH_WIZARD || currentPage == PAGE_SWITCH_EDIT_DETECT) {

    // Prevent an old disconnect timer from immediately
    // restarting Auto Search after setup finishes.
    autoSearchDisconnectStartTime = 0;

    return;
  }

  // =====================================================
  // //des HANDLE PERIODIC ELRS REBOOT DURING AUTO SEARCH
  // =====================================================
  updateAutoSearchElrsReboot();

  // =====================================================
  // AUTO MODE WAS ENABLED BUT SEARCH HAS NOT STARTED
  // =====================================================
  if (autoSearchState == AUTO_SEARCH_IDLE) {
    startAutoProtocolSearch();
    return;
  }

  // =====================================================
  // CURRENTLY SEARCHING
  // =====================================================
  if (autoSearchState == AUTO_SEARCH_SCANNING) {

    // Do not accept stale data immediately after changing
    // the UART input or scan target.
    if (millis() >= autoSearchIgnoreUntil) {

      if (receiverConnected) {
        lockAutoProtocol(activeProtocol);
        return;
      }
    }

    // Current protocol did not connect in time.
    if (millis() - autoSearchProtocolStartTime >= AUTO_SEARCH_PROTOCOL_TIME_MS) {

      int nextProtocol = autoSearchProtocol + 1;

      if (nextProtocol >= PROTOCOL_COUNT) {
        nextProtocol = RX_PROTOCOL_ELRS;
      }

      selectAutoSearchProtocol(nextProtocol);
    }

    return;
  }

  // =====================================================
  // AUTO MODE IS LOCKED TO A RECEIVER
  // =====================================================
  if (autoSearchState == AUTO_SEARCH_LOCKED) {

    if (receiverConnected) {

      // Signal recovered before the five-second limit.
      autoSearchDisconnectStartTime = 0;

    } else {

      // Start the continuous-disconnection timer.
      if (autoSearchDisconnectStartTime == 0) {
        autoSearchDisconnectStartTime = millis();
      }

      // Restart full search after five seconds.
      if (millis() - autoSearchDisconnectStartTime >= AUTO_SEARCH_DISCONNECT_TIME_MS) {

        startAutoProtocolSearch();
      }
    }
  }
}

// =====================================================
// DECODE FRSKY SBUS FRAME
// Converts SBUS 16CH data into existing crsfChannels[].
// This lets Stick Monitor, Channel Monitor and Gamepad
// reuse the same channel array.
// =====================================================
void decodeSbusFrame(uint8_t *sbus) {

  if (sbus[0] != 0x0F) return;
  sbusFailsafe = (sbus[23] & 0x08);
  sbusFrameLost = (sbus[23] & 0x04);

  uint16_t ch[16];

  ch[0] = ((sbus[1] | sbus[2] << 8) & 0x07FF);
  ch[1] = ((sbus[2] >> 3 | sbus[3] << 5) & 0x07FF);
  ch[2] = ((sbus[3] >> 6 | sbus[4] << 2 | sbus[5] << 10) & 0x07FF);
  ch[3] = ((sbus[5] >> 1 | sbus[6] << 7) & 0x07FF);
  ch[4] = ((sbus[6] >> 4 | sbus[7] << 4) & 0x07FF);
  ch[5] = ((sbus[7] >> 7 | sbus[8] << 1 | sbus[9] << 9) & 0x07FF);
  ch[6] = ((sbus[9] >> 2 | sbus[10] << 6) & 0x07FF);
  ch[7] = ((sbus[10] >> 5 | sbus[11] << 3) & 0x07FF);

  ch[8] = ((sbus[12] | sbus[13] << 8) & 0x07FF);
  ch[9] = ((sbus[13] >> 3 | sbus[14] << 5) & 0x07FF);
  ch[10] = ((sbus[14] >> 6 | sbus[15] << 2 | sbus[16] << 10) & 0x07FF);
  ch[11] = ((sbus[16] >> 1 | sbus[17] << 7) & 0x07FF);
  ch[12] = ((sbus[17] >> 4 | sbus[18] << 4) & 0x07FF);
  ch[13] = ((sbus[18] >> 7 | sbus[19] << 1 | sbus[20] << 9) & 0x07FF);
  ch[14] = ((sbus[20] >> 2 | sbus[21] << 6) & 0x07FF);
  ch[15] = ((sbus[21] >> 5 | sbus[22] << 3) & 0x07FF);

  // =====================================================
  // FRSKY SBUS CHANNEL REMAP
  // Convert FrSky SBUS order into AK SimLink standard:
  //
  // AK SimLink standard:
  // crsfChannels[0] = Roll
  // crsfChannels[1] = Pitch
  // crsfChannels[2] = Throttle
  // crsfChannels[3] = Yaw
  //
  // Your test result:
  // SBUS CH1 controls Throttle
  // SBUS CH3 controls Roll
  // =====================================================

  // First clamp all decoded SBUS channels
  for (int i = 0; i < 16; i++) {
    if (ch[i] < 172) ch[i] = 172;
    if (ch[i] > 1811) ch[i] = 1811;
  }

  // =====================================================
  // FRSKY MAIN STICK REMAP
  //
  // FrSky Output:
  // CH1 = Throttle
  // CH2 = Roll
  // CH3 = Pitch
  // CH4 = Yaw
  //
  // AK SimLink Standard:
  // CH0 = Roll
  // CH1 = Pitch
  // CH2 = Throttle
  // CH3 = Yaw
  // =====================================================
  crsfChannels[0] = ch[1];  // Roll      <- FrSky CH2
  crsfChannels[1] = ch[2];  // Pitch     <- FrSky CH3
  crsfChannels[2] = ch[0];  // Throttle  <- FrSky CH1
  crsfChannels[3] = ch[3];  // Yaw       <- FrSky CH4

  // Copy AUX channels normally for now
  for (int i = 4; i < 16; i++) {
    crsfChannels[i] = ch[i];
  }

  channelDataReady = true;

  // =====================================================
  // FRSKY CONNECTION DETECTION ENGINE
  //
  // Internal mode:
  // Connected while the SBUS failsafe flag is not active.
  //
  // CH16 Signal mode:
  // Connected when raw SBUS Channel 16 is above the
  // configured threshold.
  //
  // Important:
  // Use ch[15], not crsfChannels[15], because ch[15]
  // contains the raw decoded SBUS Channel 16 value.
  // =====================================================
  bool frskyLinkConnected = false;

  if (frskyLinkMode == FRSKY_LINK_CH16) {

    // =====================================================
    // CH16 SIGNAL CONNECTION DETECTION
    //
    // AC900 test:
    // Radio OFF produced CH16 around 193.
    // Values above 300 are treated as an active link.
    //
    // A short delay prevents one noisy packet from causing
    // the connection status to flicker.
    // =====================================================
    bool ch16SignalHigh =
      (ch[15] > FRSKY_CH16_LINK_THRESHOLD);

    if (ch16SignalHigh) {

      frskyCh16LowSince = 0;

      if (frskyCh16HighSince == 0) {
        frskyCh16HighSince = millis();
      }

      if (millis() - frskyCh16HighSince >= FRSKY_CH16_CONNECT_DELAY_MS) {
        frskyLinkConnected = true;
      } else {
        frskyLinkConnected = receiverConnected;
      }

    } else {

      frskyCh16HighSince = 0;

      if (frskyCh16LowSince == 0) {
        frskyCh16LowSince = millis();
      }

      if (millis() - frskyCh16LowSince >= FRSKY_CH16_DISCONNECT_DELAY_MS) {
        frskyLinkConnected = false;
      } else {
        frskyLinkConnected = receiverConnected;
      }
    }

  } else {

    // Reset CH16 filtering timers while Internal mode is used.
    frskyCh16HighSince = 0;
    frskyCh16LowSince = 0;

    // Genuine FrSky / normal SBUS receiver behaviour.
    // Frame-lost is not used as an immediate disconnect
    // because it can occur briefly during a normal weak link.
    frskyLinkConnected = !sbusFailsafe;
  }

  if (frskyLinkConnected) {
    receiverConnected = true;
    lastGoodFrame = millis();
  } else {
    receiverConnected = false;
  }

  packetCounter++;

  // =====================================================
  // SEND FRSKY SBUS TO USB HID GAMEPAD
  // Uses the same AK SimLink channel order:
  // CH0 = Roll
  // CH1 = Pitch
  // CH2 = Throttle
  // CH3 = Yaw
  // =====================================================
  if (receiverConnected && channelDataReady) {

    int8_t x = mapAxis(crsfChannels[0]);   // Roll
    int8_t y = mapAxis(crsfChannels[1]);   // Pitch
    int8_t z = mapAxis(crsfChannels[2]);   // Throttle
    int8_t rz = mapAxis(crsfChannels[3]);  // Yaw

    // =====================================================
    // //des NORMALIZED FRSKY SWITCH MAPPING
    //
    // FrSky uses its own profile/protocol mapping but outputs
    // the same fixed USB buttons as ELRS and Crossfire.
    // =====================================================
    uint32_t buttons =
      buildMappedHidButtons(
        crsfChannels,
        RX_PROTOCOL_FRSKY);

    Gamepad.send(
      x, y, z, rz,
      0, 0,
      8,
      buttons);
  }
}

// =====================================================
// READ FRSKY SBUS
// Only active when FrSky protocol is selected.
// Collects strict 25-byte SBUS frames from GPIO20.
// =====================================================
void readFrSkySbus() {

  // =====================================================
  // //des READ FRSKY DURING MANUAL OR AUTO SEARCH
  //
  // Manual Mode:
  // Read SBUS when activeProtocol is FrSky.
  //
  // Auto Mode:
  // activeProtocol is temporarily changed to the protocol
  // currently being scanned. Therefore this same condition
  // also allows SBUS while FrSky is the current scan target.
  // =====================================================
  if (activeProtocol != RX_PROTOCOL_FRSKY) return;

  while (SbusSerial.available()) {

    uint8_t b = SbusSerial.read();

    if (micros() - lastSbusFrameTime > 4000) {
      sbusIndex = 0;
    }

    lastSbusFrameTime = micros();

    if (sbusIndex == 0 && b != 0x0F) {
      continue;
    }

    sbusFrame[sbusIndex++] = b;

    if (sbusIndex == 25) {
      sbusIndex = 0;
      decodeSbusFrame(sbusFrame);
    }
  }
}

// =====================================================
// SETUP
// =====================================================
void setup() {

  Serial.begin(115200);

  // =====================================================
  // LOAD SAVED SETTINGS
  // Must happen before applying brightness.
  // =====================================================
  loadSettings();

  // =====================================================
  // //des LOAD SWITCH CHANNEL PROFILES
  //
  // Loads saved wizard assignments.
  //
  // If no saved mapping exists, CH5-CH16 retain their
  // original direct USB Button 1-12 behaviour.
  // =====================================================
  loadSwitchMappings();

  // =====================================================
  // TFT BACKLIGHT PWM SETUP
  // New ESP32 Arduino core LEDC syntax
  // =====================================================
  ledcAttach(TFT_BL, TFT_BL_PWM_FREQ, TFT_BL_PWM_RESOLUTION);
  ledcWrite(TFT_BL, 0);

  gfx->begin();

  // =====================================================
  // SHOW BOOT SCREEN
  // =====================================================
  // This runs once every time the device powers on.
  drawBootScreen();

  // =====================================================
  // APPLY USER BRIGHTNESS
  // Boot screen always fades to full brightness.
  // After the boot animation, switch to the user's setting.
  // =====================================================
  ledcWrite(TFT_BL, screenBrightness);

  // =====================================================
  // FIRST SCREEN DRAW
  // =====================================================
  // Start on the Home screen when the device powers on.
  currentPage = PAGE_HOME;
  screenNeedsRedraw = true;

  // =====================================================
  // INIT SCREEN TIMEOUT TIMER
  // Starts inactivity timer from boot completion.
  // =====================================================
  lastUserActivity = millis();


  // =====================================================

  Serial.println();
  Serial.println("AK FPV SimLink");
  Serial.print("VERSION:");
  Serial.println(FW_VERSION);

  setupUSBIdentity();

  // startReceiverUART();

  // =====================================================
  // START FRSKY SBUS UART
  // GPIO20 reads SBUS OUT from FrSky receiver.
  // SERIAL_8E2 = SBUS standard format.
  // true = inverted signal.
  // =====================================================
  SbusSerial.begin(
    100000,
    SERIAL_8E2,
    FRSKY_SBUS_RX_PIN,
    FRSKY_SBUS_TX_PIN,
    true);

  USB.begin();
  Gamepad.begin();

  pixel.begin();

  // =====================================================
  // BUTTON INPUT SETUP
  // =====================================================
  // INPUT_PULLUP means:
  // - Button not pressed = HIGH
  // - Button pressed     = LOW
  pinMode(BTN_BACK, INPUT_PULLUP);
  pinMode(BTN_ENTER, INPUT_PULLUP);
  pinMode(BTN_NEXT, INPUT_PULLUP);


  // =====================================================
  // RECEIVER POWER / BIND GPIO SETUP
  // =====================================================
  pinMode(RX_POWER_PIN, OUTPUT);

  pinMode(CROSSFIRE_POWER_PIN, OUTPUT);
  pinMode(FRSKY_POWER_PIN, OUTPUT);

  pinMode(CROSSFIRE_BIND_PIN, OUTPUT);
  pinMode(FRSKY_BIND_PIN, OUTPUT);

  // Default safe state
  // ELRS ON for current firmware.
  // Crossfire / FrSky OFF until selected later.
  // Bind MOSFETs OFF.
  digitalWrite(CROSSFIRE_BIND_PIN, LOW);
  digitalWrite(FRSKY_BIND_PIN, LOW);

  // =====================================================
  // //des APPLY RECEIVER MODE DURING DEVICE BOOT
  //
  // Auto Mode ON:
  // Power all receivers and begin protocol detection.
  //
  // Auto Mode OFF:
  // Preserve the existing manual receiver behavior.
  // =====================================================
  if (autoSelectRadioMode) {

    startAutoProtocolSearch();

  } else {

    autoSearchState = AUTO_SEARCH_IDLE;

    updateReceiverPower();
    startReceiverUART();
  }
  // =====================================================
  // //des INITIALIZE AUTO RETURN ACTIVITY TIMER
  //
  // Prevents the first menu opened after boot from using
  // an old timer value that began at zero.
  // =====================================================
  lastUiActivityTime = millis();
}


// =====================================================
// Vesion Command
// =====================================================
void handleSerialCommands() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();

    if (cmd == "VERSION?") {
      Serial.print("VERSION:");
      Serial.println(FW_VERSION);
    }
  }
}

// =====================================================
// //des AUTO RETURN TO HOME ENGINE
//
// Returns normal UI pages to Home after the selected
// period of button inactivity.
//
// It does not operate when:
//
// - Auto Return is OFF
// - The Home screen is already displayed
// - A receiver bind confirmation is displayed
// - A receiver bind operation is running
//
// The transition is performed without a brightness fade.
// =====================================================
void updateAutoReturnHome() {

  // =====================================================
  // //des DISABLE MENU AUTO-RETURN DURING SWITCH WIZARD
  //
  // A user may need more than the configured menu timeout
  // to identify and move a radio switch.
  //
  // Returning Home halfway through the wizard would leave
  // the setup incomplete and confusing.
  // =====================================================
  // =====================================================
  // //des DISABLE AUTO RETURN DURING CHANNEL SETUP
  //
  // Full Wizard and Edit One Switch may require time for
  // the user to identify and move a radio switch.
  // =====================================================
  if (
    switchWizardActive || switchEditActive || currentPage == PAGE_SWITCH_WIZARD || currentPage == PAGE_SWITCH_EDIT_DETECT || currentPage == PAGE_SWITCH_TEST) {

    lastUserActivity = millis();
    return;
  }

  // Index 0 means Auto Return is disabled.
  if (autoReturnIndex == 0) {
    return;
  }

  // Already on Home.
  if (currentPage == PAGE_HOME) {
    return;
  }

  // Do not interrupt receiver binding.
  if (currentPage == PAGE_BIND_CONFIRM || currentPage == PAGE_BIND_RUNNING || bindActive) {

    return;
  }

  // Protect against an invalid index.
  if (autoReturnIndex < 0 || autoReturnIndex >= sizeof(autoReturnValues) / sizeof(autoReturnValues[0])) {

    autoReturnIndex = 2;
  }

  unsigned long timeoutMs =
    (unsigned long)autoReturnValues[autoReturnIndex] * 1000UL;

  if (millis() - lastUiActivityTime < timeoutMs) {
    return;
  }

  // =====================================================
  // //des RETURN TO HOME WITHOUT PAGE FADE
  // =====================================================
  currentPage = PAGE_HOME;

  usePageTransition = false;
  screenNeedsRedraw = true;

  // Reset temporary page drawing states.
  stickPageDrawn = false;

  // Begin a fresh inactivity period.
  lastUiActivityTime = millis();
}


// =====================================================
// LOOP
// =====================================================
void loop() {

  // =====================================================
  // READ CRSF FIRST
  // Always process receiver data before UI drawing.
  // This prevents false disconnect when changing pages.
  // =====================================================
  while (CrsfSerial.available()) {
    processByte(CrsfSerial.read());
  }

  // =====================================================
  // READ FRSKY SBUS
  // Uses GPIO20 when FrSky protocol is selected.
  // =====================================================
  readFrSkySbus();

  // =====================================================
  // RECEIVER TIMEOUT
  // CRSF uses normal timeout.
  // SBUS uses longer timeout because frame sync may be slower.
  // =====================================================
  unsigned long timeoutMs = RX_SIGNAL_TIMEOUT_MS;

  if (activeProtocol == RX_PROTOCOL_FRSKY) {
    timeoutMs = SBUS_SIGNAL_TIMEOUT_MS;
  }

  if (millis() - lastGoodFrame > timeoutMs) {
    receiverConnected = false;
    channelDataReady = false;
    linkQuality = 0;
    displayLQ = 0;
  }

  // =====================================================
  // //des UPDATE AUTO PROTOCOL ENGINE
  //
  // Must run after receiver data and timeout handling,
  // because it uses receiverConnected to decide whether:
  //
  // - The current search protocol has connected.
  // - The locked receiver has been disconnected for 5 sec.
  // =====================================================
  updateAutoProtocolSearch();

  // =====================================================
  // READ UI BUTTONS
  // =====================================================
  // This updates backPressed, enterPressed, and nextPressed.
  // It must run early so the UI can react to button presses.
  readButtons();

  // =====================================================
  // WAKE SCREEN ON BUTTON PRESS
  // If the screen is sleeping, any button press wakes it.
  // Button action is ignored for that first wake press
  // so it will not accidentally change menu selection.
  // =====================================================
  if (screenSleeping && (backPressed || enterPressed || nextPressed)) {
    wakeScreen();

    backPressed = false;
    enterPressed = false;
    nextPressed = false;
  }

  // =====================================================
  // HANDLE UI BUTTONS
  // =====================================================
  // This checks if BACK / ENTER / NEXT was pressed
  // and changes page if needed.
  handleUiButtons();

  // =====================================================
  // //des UPDATE SWITCH CHANNEL WIZARD
  //
  // Non-blocking channel movement detection.
  //
  // Must run continuously while the wizard page is open.
  // =====================================================
  updateSwitchWizard();

  // =====================================================
  // //des UPDATE EDIT ONE SWITCH CHANNEL DETECTION
  //
  // Runs only while PAGE_SWITCH_EDIT_DETECT is active.
  // =====================================================
  updateSwitchEditDetection();

  // =====================================================
  // //des UPDATE AUTO RETURN TO HOME
  //
  // Must run after button handling so a button press resets
  // the timer before the timeout is checked.
  // =====================================================
  updateAutoReturnHome();

  // =====================================================
  // LIVE TOP STATUS DOT UPDATE
  // Updates status dot on all pages.
  // =====================================================
  if (millis() - lastTopStatusRefresh >= 500) {
    updateTopStatusDot();
    lastTopStatusRefresh = millis();
  }

  // =====================================================
  // REDRAW UI
  // Uses fade transition only for real page changes.
  // Menu cursor movement redraws instantly.
  // =====================================================
  if (screenNeedsRedraw) {

    if (usePageTransition) {
      pageTransitionFade();
    }

    drawCurrentPage();

    if (usePageTransition) {
      pageTransitionRestore();
    }

    screenNeedsRedraw = false;
    usePageTransition = true;  // reset default for next page change
  }


  // // =====================================================
  // // Print LQ
  // // =====================================================
  // if (linkQuality != lastLQ) {
  //   drawHomeScreen();
  //   lastLQ = linkQuality;
  // }

  // // =====================================================

  // =====================================================
  // Update displayed LQ every 2 seconds
  // =====================================================
  if (millis() - lastLQDisplayUpdate >= 2000) {
    lastLQDisplayUpdate = millis();
    displayLQ = linkQuality;
  }

  // =====================================================
  // Redraw screen only when displayed LQ changes
  // =====================================================
  // if (displayLQ != lastLQ || receiverConnected != lastReceiverConnected) {
  //   drawHomeScreen();
  //   lastLQ = displayLQ;
  //   lastReceiverConnected = receiverConnected;
  // }
  if (displayLQ != lastLQ || receiverConnected != lastReceiverConnected) {

    lastLQ = displayLQ;
    lastReceiverConnected = receiverConnected;

    // =====================================================
    // //des BLOCK LIVE HOME REDRAW DURING AUTO SEARCH
    //
    // During Auto Search, connection values change while
    // checking ELRS, Crossfire and FrSky.
    //
    // The Auto Search screen does not display live LQ or
    // individual protocol status, so these changes should
    // not redraw the full screen.
    // =====================================================
    bool autoSearchScreenActive =
      autoSelectRadioMode && autoSearchState == AUTO_SEARCH_SCANNING;

    if (currentPage == PAGE_HOME && !autoSearchScreenActive) {

      usePageTransition = false;
      screenNeedsRedraw = true;
    }
  }


  // =====================================================
  // //des UPDATE AUTO SEARCH DOT ANIMATION
  //
  // This updates only the small dot area.
  // It does not redraw the complete Home screen.
  // =====================================================
  updateAutoSearchDots();

  // =====================================================
  // FAST REFRESH ONLY FOR STICK BOXES
  // This does NOT redraw the whole screen.
  // This prevents receiver disconnect/reconnect.
  // =====================================================
  if (currentPage == PAGE_STICK_MONITOR && millis() - lastStickPageRefresh >= 50) {
    lastStickPageRefresh = millis();
    updateStickMonitorLive();
  }

  // =====================================================
  // LIVE BIND PAGE UPDATE
  // Refreshes only progress area, no full redraw.
  // =====================================================
  if (currentPage == PAGE_BIND_RUNNING) {

    unsigned long bindRefreshMs = 120;

    // FrSky bind phases are slow, so refresh slower to avoid flicker
    if (activeProtocol == RX_PROTOCOL_FRSKY) {
      bindRefreshMs = 350;
    }

    if (millis() - lastBindPageRefresh >= bindRefreshMs) {
      updateBindRunningLive();
      lastBindPageRefresh = millis();
    }
  }

  // =====================================================
  // FAST REFRESH ONLY FOR CHANNEL MONITOR BARS
  // This updates only CH1-CH16 bar rows.
  // No full screen redraw.
  // =====================================================
  if (currentPage == PAGE_CHANNEL_MONITOR && millis() - lastChannelPageRefresh >= 100) {
    lastChannelPageRefresh = millis();
    updateChannelMonitorLive();
  }

  // =====================================================
  // //des LIVE SWITCH TEST PAGE REFRESH
  //
  // Updates the logical ON/OFF states without redrawing the
  // full screen.
  //
  // Uses the same mapped button calculation as USB HID.
  // =====================================================
  if (
    currentPage == PAGE_SWITCH_TEST && millis() - lastSwitchTestRefresh >= SWITCH_TEST_REFRESH_MS) {

    lastSwitchTestRefresh = millis();

    updateSwitchTestLive();
  }

  // =====================================================
  // REFRESH RECEIVER INFO VALUES ONLY
  // Updates packet count, LQ, and receiver state.
  // No full screen redraw.
  // =====================================================
  if (currentPage == PAGE_RECEIVER_INFO && millis() - lastReceiverInfoRefresh >= 500) {
    lastReceiverInfoRefresh = millis();
    updateReceiverInfoLive();
  }

  handleSerialCommands();

  // =====================================================
  // AUTO SCREEN TIMEOUT CHECK
  // If timeout is not "Never" and there has been no
  // button activity for the selected time, fade to sleep.
  // =====================================================
  if (!screenSleeping && timeoutValues[timeoutIndex] > 0) {

    unsigned long timeoutMs = (unsigned long)timeoutValues[timeoutIndex] * 1000UL;

    if (millis() - lastUserActivity >= timeoutMs) {
      fadeScreenToSleep();
    }
  }


  // =====================================================
  // UPDATE RECEIVER BIND SEQUENCE
  // ELRS uses power cycle.
  // Crossfire / FrSky use bind button MOSFET.
  // =====================================================
  updateElrsBind();
  updateBindButtonMosfet();

  if (currentPage == PAGE_BIND_RUNNING) {

    // Update only bind progress area, no full screen redraw
    if (millis() - lastBindPageRefresh >= 200) {
      updateBindRunningLive();
      lastBindPageRefresh = millis();
    }

    // Return Home after done
    if (bindDone && millis() - bindDoneTime >= 1500) {
      bindDone = false;
      currentPage = PAGE_HOME;
      screenNeedsRedraw = true;
    }
  }

  // =====================================================
  // RECEIVER STATUS LED
  //
  // Disconnected:
  //   Red for every protocol.
  //
  // ELRS / Crossfire connected:
  //   Display Link Quality colour.
  //
  // FrSky connected:
  //   Solid green because SBUS does not provide CRSF LQ.
  // =====================================================
  if (!buttonOverrideLED) {

    // =====================================================
    // //des AUTO SEARCH USES PURPLE BREATHING LED
    //
    // This condition must be checked before receiverConnected.
    // During Auto Search, receiverConnected is normally false.
    // Without this higher-priority check, the normal disconnected
    // code below would continuously overwrite purple with red.
    // =====================================================
    if (
      autoSelectRadioMode
      && autoSearchState == AUTO_SEARCH_SCANNING) {

      updateAutoSearchPurpleBreathingLED();

    } else if (!receiverConnected) {

      // =====================================================
      // //des NORMAL DISCONNECTED LED
      //
      // Solid red is used only when the unit is not actively
      // running the automatic protocol search.
      // =====================================================
      pixel.setPixelColor(
        0,
        pixel.Color(255, 0, 0));

      pixel.show();

    } else if (
      activeProtocol == RX_PROTOCOL_FRSKY || activeProtocol == RX_PROTOCOL_CROSSFIRE) {
      // =====================================================
      // //des CROSSFIRE / FRSKY CONNECTED LED
      //
      // Crossfire connection is confirmed by its RC/failsafe
      // logic, but its Link Quality value may remain zero.
      // Use solid green whenever connected.
      // =====================================================
      pixel.setPixelColor(
        0,
        pixel.Color(0, 255, 0));

      pixel.show();

    } else {

      // =====================================================
      // //des ELRS CONNECTED LED USES LINK QUALITY COLOUR
      // =====================================================
      setLQColor(linkQuality);
    }
  }

  // // ---------------- BIND BUTTON ----------------
  // if (digitalRead(BUTTON_PIN) == LOW) {

  //   if (!buttonActive) {
  //     pressStart = millis();
  //     buttonActive = true;
  //     buttonOverrideLED = true;
  //   }

  //   int held = millis() - pressStart;

  //   if (held < 3000) {
  //     int brightness = map(held, 0, 3000, 0, 255);
  //     pixel.setPixelColor(0, pixel.Color(brightness, 0, brightness));
  //     pixel.show();
  //   }

  //   if (held >= 3000) {

  //     for (int i = 0; i < 3; i++) {
  //       pixel.setPixelColor(0, pixel.Color(255, 0, 255));
  //       pixel.show();
  //       delay(100);

  //       pixel.setPixelColor(0, pixel.Color(0, 0, 0));
  //       pixel.show();
  //       delay(100);
  //     }

  //     for (int i = 0; i < 4; i++) {
  //       digitalWrite(RX_POWER_PIN, LOW);
  //       delay(200);
  //       digitalWrite(RX_POWER_PIN, HIGH);
  //       delay(200);
  //     }

  //     buttonActive = false;
  //     buttonOverrideLED = false;

  //     while (digitalRead(BUTTON_PIN) == LOW) {
  //       delay(10);
  //     }
  //   }

  // } else {
  //   buttonActive = false;
  //   buttonOverrideLED = false;
  // }

  delay(5);
}