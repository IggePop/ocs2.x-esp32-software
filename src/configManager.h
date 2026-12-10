#pragma once

#include <Arduino.h>
#include <steppercontrol.h>
#include <versionManager.h>

#define APP_NAME "OCS2 Configuration"   // Define application name
#define INI_FILE "/OCS2Config.ini"      // Define SPIFFS storage file

typedef struct {
    String ssid;
    String pass;
    String hostname;
} WIFI_CONFIG;

typedef struct {
    String hotspotPass;   // WPA2 password of the hotspot, empty = open
    String webUser;       // Login of the webinterface
    String webPass;       // Empty = no login
    bool recoveryMode;    // Function button pressed while switching on and released: no passwords in this session
} SECURITY_CONFIG;

// Recovery: the function button has to be released within this time after switching on. A pin that stays LOW
// (e.g. ESP32_D34 without pull-up when the board is only powered via USB) never activates the recovery mode.
#define RECOVERY_RELEASE_TIMEOUT_MS 10000

// Station mode: start the fallback hotspot if there is no connection for this time
#define WIFI_STATION_CONNECT_TIMEOUT_MS 20000
// While the fallback hotspot is active, try to connect to the router again in this interval...
#define WIFI_STATION_RETRY_INTERVAL_MS 60000
// ...for at most this time
#define WIFI_STATION_RETRY_DURATION_MS 15000

typedef struct {
    VERSION_INFO versionInfo;
    bool controlHandWheelFunctions;           // ESP_HANDWHEEL
    bool controlDriverEnable;                 // ESP_SET_ENA
    bool reverseEnableState;                  // REVERSE_ENA_STATE
    bool outputsInverted;                     // OUTPUTS_INVERTED
    uint8_t macAddressCustomByte;             // CONTROLLER_MAC_ADDRESS
    bool debugSerialOutput;                   // OCS_DEBUG
    bool resetFeedrateAndRotationOnTimeout;   // RESET_FEEDRATE_AND_ROTATION_SPEED_ON_CONNCTION_LOSS
    bool fluidNCJogging;                      // FLUIDNC_JOGGING
    int fluidNCMinJoggingSpeed;               // MIN_JOGGING_SPEED
    int autosquareButtonPressTime;            // AUTOSQUARE_BUTTON_PRESS_TIME_MS
    int stepperAcceleration;                  // STEPPER_ACCELERATION
    AUTOSQUARE_CONFIG autosquareConfig[3];
    bool enableWebInterface;                  // ENABLE_WEB_INTERFACE
    WIFI_CONFIG wifiConfig;
    SECURITY_CONFIG security;   // Copied at startup, changes are active after a restart
} OCS2_CONFIG;

extern OCS2_CONFIG mainConfig;

class CONFIGMANAGER {
  public:
    // This is used to start the config hotspot, if there is no config is not saved in the memory
    static bool startConfigHotspot;

    void setup();
    void loop();
    void printMainConfig();

    void startWiFi();
    // Security state for the /diag page (no passwords)
    static String securityDiagText();

  private:
    void handleRoot();
    void handleNotFound();
    void setupWiFiAP();
    void setupWiFiConnect();
    void handleWiFi();
    static void setupArduinoOTA();
    static bool checkWebAuth(bool sendChallenge);
    static String validateConfigValue(const String &key, const String &val);
    static bool isRecoveryButtonPressed();
    void handleRecoveryButton();
    bool recoveryPending = false;   // Button was pressed at startup, recovery starts when it is released
    static String sanitizeHostname(const String &name);
    static void applyHostname(const String &name);

    bool stationMode           = false;   // A router is configured, handleWiFi() supervises the connection
    bool fallbackHotspotActive = false;
    bool retryRunning          = false;
    bool mdnsStarted           = false;
    uint32_t lastConnected_MS  = 0;
    uint32_t lastRetry_MS      = 0;
    uint32_t retryStart_MS     = 0;
    // Set as soon as the WiFi setup task has been created, prevents starting it twice
    bool wifiStartRequested = false;
};

extern CONFIGMANAGER configManager;
