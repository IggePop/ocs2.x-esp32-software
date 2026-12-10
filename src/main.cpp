
#include <includes.h>

GLOBAL_VARS GLOBAL;

uint32_t cpu0Counter = 0;
uint32_t cpu1Counter = 0;
uint32_t cpu0LastMessage = 0;
uint32_t cpu1LastMessage = 0;

void setup() {
    GLOBAL.IOControlInitialized = false;
    GLOBAL.protocolInitialized = false;
    GLOBAL.grblJoggingInitialized = false;
    GLOBAL.uiHandlerInitialized = false;
    GLOBAL.configManagerWiFiInitialized = false;

    Serial.begin(115200);
    Serial.print("OCS2 ESP32 Firmware version: ");
    Serial.println(FIRMWARE_VERSION);

    wifiDiag.setup();
    WIFIDIAG::memMark("boot");

    // start config manager first - this loads all configuration
    configManager.setup();
    WIFIDIAG::memMark("configManager.setup");
    versionManager.setup();
    WIFIDIAG::memMark("versionManager.setup");
    ioControl.setup();
    WIFIDIAG::memMark("ioControl.setup");
    protocol.setup();
    WIFIDIAG::memMark("protocol.setup");

    grblJogging.setup();
    WIFIDIAG::memMark("grblJogging.setup");
    stepperControl.setup();
    WIFIDIAG::memMark("stepperControl.setup");

    // DPRINT("Packagesize DATA_TO_CONTROL in bytes: ");
    // DPRINTLN(sizeof(DATA_TO_CONTROL));
    // DPRINT("Packagesize DATA_TO_CLIENT in bytes: ");
    // DPRINTLN(sizeof(DATA_TO_CLIENT));
}

void loop() {
    configManager.loop();
    wifiDiag.loop();
}
