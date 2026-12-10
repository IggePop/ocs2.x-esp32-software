#include <includes.h>

#include <configPMEM.h>
#include <esp_netif.h>
#ifdef ENABLE_ARDUINO_OTA
    #include <ArduinoOTA.h>
#endif

CONFIGMANAGER configManager;

WebServer server(80);
ConfigAssist conf(INI_FILE, VARIABLES_DEF_YAML);
std::map<std::string, BOARD_TYPE> boardTypeMap = {{"OCS2", BOARD_TYPE::OCS2}, {"OCS2_Mini", BOARD_TYPE::OCS2_Mini}, {"undefined", BOARD_TYPE::undefined}};
std::map<std::string, AXIS> axisMap = {{"X", AXIS::x}, {"Y", AXIS::y}, {"Z", AXIS::z}, {"A", AXIS::a}, {"B", AXIS::b}, {"C", AXIS::c}};

OCS2_CONFIG mainConfig = {{BOARD_TYPE::undefined, 0, 0},   // VersionInfo
                          false,                           // ESP_HANDWHEEL
                          false,                           // ESP_SET_ENA
                          false,                           // REVERSE_ENA_STATE
                          true,                            // OUTPUTS_INVERTED
                          0x5E,                            // CONTROLLER_MAC_ADDRESS
                          true,                            // OCS_DEBUG
                          false,                           // RESET_FEEDRATE_AND_ROTATION_SPEED_ON_CONNCTION_LOSS
                          false,                           // FLUIDNC_JOGGING
                          100,                             // MIN_JOGGING_SPEED
                          1500,                            // AUTOSQUARE_BUTTON_PRESS_TIME_MS
                          20000,                           // STEPPER_ACCELERATION
                          {
                              {false, AXIS::x, 1, true, AS_STATES::none, 10, AXIS::a, 2, true, AS_STATES::none, 10, 1600, 32, 20, false},   // 1.
                              {false, AXIS::y, 3, true, AS_STATES::none, 10, AXIS::b, 4, true, AS_STATES::none, 10, 1600, 32, 20, false},   // 2.
                              {false, AXIS::z, 5, true, AS_STATES::none, 10, AXIS::c, 6, true, AS_STATES::none, 10, 1600, 32, 20, false}    // 3.
                          },
                          true,                            // ENABLE_WEB_INTERFACE
                          { "", "", "OCS2"}
                          };

bool CONFIGMANAGER::startConfigHotspot = false;

uint16_t lastOutputUpdate = 0;

void CONFIGMANAGER::setup() {

    conf.setDisplayType(ConfigAssistDisplayType::AllOpen);
    conf.setRemotUpdateCallback([](String key) { Serial.println("Key: " + key + " changed"); });

    if (!conf.valid()) {
        DPRINTLN("ConfigManager: No valid config file found, using default values");
        conf.loadDict(VARIABLES_DEF_YAML, true);
        conf.saveConfigFile();
        delay(100);
    }

    mainConfig.versionInfo.boardType = boardTypeMap.find(conf["PCB_Type"].c_str())->second;
    mainConfig.versionInfo.major = conf["PCB_Version"].substring(0, conf["PCB_Version"].indexOf('.')).toInt();
    mainConfig.versionInfo.minor = conf["PCB_Version"].substring(conf["PCB_Version"].indexOf('.') + 1).toInt();
    mainConfig.enableWebInterface = conf["enable_WiFi"].toInt();
    mainConfig.controlHandWheelFunctions = conf["control_handwheel_functions"].toInt();
    mainConfig.controlDriverEnable = conf["control_driver_enable"].toInt();
    mainConfig.reverseEnableState = conf["reverse_driver_enable"].toInt();
    mainConfig.outputsInverted = conf["outputs_inverted"].toInt();
    mainConfig.macAddressCustomByte = conf["Wireless_ID"].toInt();
    mainConfig.debugSerialOutput = 1;   // unused at the moment
    mainConfig.resetFeedrateAndRotationOnTimeout = conf["reset_on_connection_loss"].toInt();
    mainConfig.fluidNCJogging = conf["fluidNC_jogging"].toInt();
    mainConfig.fluidNCMinJoggingSpeed = conf["jogging_min_speed"].toInt();
    mainConfig.autosquareButtonPressTime = conf["autosquare_button_time"].toInt();
    mainConfig.stepperAcceleration = conf["stepper_acceleration"].toInt();
    mainConfig.autosquareConfig[0].active = conf["axis_1_active"].toInt();
    mainConfig.autosquareConfig[0].motor1 = axisMap.find(conf["axis_1_motor_1"].c_str())->second;
    mainConfig.autosquareConfig[0].motor1EndstopInput = conf["axis_1_motor_1_endstop_input"].toInt();
    mainConfig.autosquareConfig[0].motor1EndstopInverted = conf["axis_1_motor_1_endstop_inverted"].toInt();
    mainConfig.autosquareConfig[0].motor1DriveBackDistance_mm = conf["axis_1_motor_1_back_distance"].toFloat();
    mainConfig.autosquareConfig[0].motor2 = axisMap.find(conf["axis_1_motor_2"].c_str())->second;
    mainConfig.autosquareConfig[0].motor2EndstopInput = conf["axis_1_motor_2_endstop_input"].toInt();
    mainConfig.autosquareConfig[0].motor2EndstopInverted = conf["axis_1_motor_2_endstop_inverted"].toInt();
    mainConfig.autosquareConfig[0].motor2DriveBackDistance_mm = conf["axis_1_motor_2_back_distance"].toFloat();
    mainConfig.autosquareConfig[0].stepsPerRevolution = conf["axis_1_steps_per_revolution"].toInt();
    mainConfig.autosquareConfig[0].mmPerRevolution = conf["axis_1_mm_per_revolution"].toInt();
    mainConfig.autosquareConfig[0].asSpeed_mm_s = conf["axis_1_as_speed"].toInt();
    mainConfig.autosquareConfig[0].reverseMotorDirection = conf["axis_1_reverse_motor_direction"].toInt();
    mainConfig.autosquareConfig[1].active = conf["axis_2_active"].toInt();
    mainConfig.autosquareConfig[1].motor1 = axisMap.find(conf["axis_2_motor_1"].c_str())->second;
    mainConfig.autosquareConfig[1].motor1EndstopInput = conf["axis_2_motor_1_endstop_input"].toInt();
    mainConfig.autosquareConfig[1].motor1EndstopInverted = conf["axis_2_motor_1_endstop_inverted"].toInt();
    mainConfig.autosquareConfig[1].motor1DriveBackDistance_mm = conf["axis_2_motor_1_back_distance"].toFloat();
    mainConfig.autosquareConfig[1].motor2 = axisMap.find(conf["axis_2_motor_2"].c_str())->second;
    mainConfig.autosquareConfig[1].motor2EndstopInput = conf["axis_2_motor_2_endstop_input"].toInt();
    mainConfig.autosquareConfig[1].motor2EndstopInverted = conf["axis_2_motor_2_endstop_inverted"].toInt();
    mainConfig.autosquareConfig[1].motor2DriveBackDistance_mm = conf["axis_2_motor_2_back_distance"].toFloat();
    mainConfig.autosquareConfig[1].stepsPerRevolution = conf["axis_2_steps_per_revolution"].toInt();
    mainConfig.autosquareConfig[1].mmPerRevolution = conf["axis_2_mm_per_revolution"].toInt();
    mainConfig.autosquareConfig[1].asSpeed_mm_s = conf["axis_2_as_speed"].toInt();
    mainConfig.autosquareConfig[1].reverseMotorDirection = conf["axis_2_reverse_motor_direction"].toInt();
    mainConfig.autosquareConfig[2].active = conf["axis_3_active"].toInt();
    mainConfig.autosquareConfig[2].motor1 = axisMap.find(conf["axis_3_motor_1"].c_str())->second;
    mainConfig.autosquareConfig[2].motor1EndstopInput = conf["axis_3_motor_1_endstop_input"].toInt();
    mainConfig.autosquareConfig[2].motor1EndstopInverted = conf["axis_3_motor_1_endstop_inverted"].toInt();
    mainConfig.autosquareConfig[2].motor1DriveBackDistance_mm = conf["axis_3_motor_1_back_distance"].toFloat();
    mainConfig.autosquareConfig[2].motor2 = axisMap.find(conf["axis_3_motor_2"].c_str())->second;
    mainConfig.autosquareConfig[2].motor2EndstopInput = conf["axis_3_motor_2_endstop_input"].toInt();
    mainConfig.autosquareConfig[2].motor2EndstopInverted = conf["axis_3_motor_2_endstop_inverted"].toInt();
    mainConfig.autosquareConfig[2].motor2DriveBackDistance_mm = conf["axis_3_motor_2_back_distance"].toFloat();
    mainConfig.autosquareConfig[2].stepsPerRevolution = conf["axis_3_steps_per_revolution"].toInt();
    mainConfig.autosquareConfig[2].mmPerRevolution = conf["axis_3_mm_per_revolution"].toInt();
    mainConfig.autosquareConfig[2].asSpeed_mm_s = conf["axis_3_as_speed"].toInt();
    mainConfig.autosquareConfig[2].reverseMotorDirection = conf["axis_3_reverse_motor_direction"].toInt();
    mainConfig.wifiConfig.ssid = conf["WiFi_SSID"];
    mainConfig.wifiConfig.pass = conf["WiFi_Pass"];
    
    if (!conf["WiFi_Hostname"].isEmpty()) {
        mainConfig.wifiConfig.hostname = sanitizeHostname(conf["WiFi_Hostname"]);
    }

    printMainConfig();
    if (!mainConfig.enableWebInterface) {
        return;
    }
    this->startWiFi();
    delay(100);
}

void CONFIGMANAGER::loop() {
    if (functionButtonPressedFlag) {
        functionButtonPressedFlag = false;
        if (this->wifiStartRequested) {
            DPRINTLN("ConfigManager: function button pressed, WiFi is already started");
        } else {
            DPRINTLN("ConfigManager: function button pressed, starting WiFi");
            this->startWiFi();
        }
    }
    if (GLOBAL.configManagerWiFiInitialized) {
        this->handleWiFi();
        server.handleClient();
#ifdef ENABLE_ARDUINO_OTA
        ArduinoOTA.handle();
#endif
        // Restart after a firmware upload in the webinterface, delayed so the response page is still sent
        if (conf.otaSuccessMs && millis() - conf.otaSuccessMs > 1500) {
            DPRINTLN("ConfigManager: firmware update finished, restarting");
            delay(100);
            ESP.restart();
        }
    }
    delay(2);
}

// Supervises the station mode: starts a fallback hotspot if the router can not be reached (e.g. wrong password)
// and switches back as soon as the router is reachable again.
void CONFIGMANAGER::handleWiFi() {
    if (!this->stationMode) {
        return;
    }
    uint32_t now = millis();

    if (WiFi.status() == WL_CONNECTED) {
        this->lastConnected_MS = now;
        if (!this->mdnsStarted) {
            this->mdnsStarted = true;
            if (MDNS.begin(mainConfig.wifiConfig.hostname.c_str())) {
                MDNS.addService("http", "tcp", 80);
#ifdef ENABLE_ARDUINO_OTA
                MDNS.enableArduino(3232, false);   // Announce ArduinoOTA for the PlatformIO upload over WiFi
#endif
                DPRINTLN("ConfigManager: mDNS responder started: http://" + mainConfig.wifiConfig.hostname + ".local");
            }
            DPRINTLN("ConfigManager: connected to " + mainConfig.wifiConfig.ssid + ", IP: " + WiFi.localIP().toString());
        }
        if (this->fallbackHotspotActive) {
            DPRINTLN("ConfigManager: connected to the router again, stopping the fallback hotspot");
            WiFi.softAPdisconnect(true);
            WiFi.mode(WIFI_STA);
            WiFi.setAutoReconnect(true);
            this->fallbackHotspotActive = false;
            this->retryRunning          = false;
        }
        return;
    }

    if (!this->fallbackHotspotActive) {
        if (now - this->lastConnected_MS > WIFI_STATION_CONNECT_TIMEOUT_MS) {
            DPRINTLN("ConfigManager: no connection to " + mainConfig.wifiConfig.ssid + " for " + String(WIFI_STATION_CONNECT_TIMEOUT_MS / 1000) +
                     " s, starting the fallback hotspot");
            // Stop the permanent reconnects: with a wrong password the radio would keep scanning all channels and
            // the hotspot would change the channel with it, so its clients lose the connection
            WiFi.setAutoReconnect(false);
            WiFi.disconnect();
            this->setupWiFiAP();
            this->fallbackHotspotActive = true;
            this->retryRunning          = false;
            this->lastRetry_MS          = now;
        }
        return;
    }

    // Fallback hotspot is active: try the router once in a while, but only if nobody uses the hotspot
    if (this->retryRunning) {
        if (WiFi.softAPgetStationNum() > 0 || now - this->retryStart_MS > WIFI_STATION_RETRY_DURATION_MS) {
            DPRINTLN("ConfigManager: connecting to " + mainConfig.wifiConfig.ssid + " failed, retrying in " + String(WIFI_STATION_RETRY_INTERVAL_MS / 1000) + " s");
            WiFi.disconnect();
            this->retryRunning = false;
            this->lastRetry_MS = now;
        }
    } else if (now - this->lastRetry_MS > WIFI_STATION_RETRY_INTERVAL_MS && WiFi.softAPgetStationNum() == 0) {
        DPRINTLN("ConfigManager: trying to connect to " + mainConfig.wifiConfig.ssid + " again");
        WiFi.begin(mainConfig.wifiConfig.ssid.c_str(), mainConfig.wifiConfig.pass.c_str());
        this->retryRunning  = true;
        this->retryStart_MS = now;
    }
}

// Firmware upload from PlatformIO over WiFi (env OCS2-ESP32-OTA, espota). mDNS is started by handleWiFi().
// Only in developer builds (ENABLE_ARDUINO_OTA): ArduinoOTA has no login, the released firmware only offers
// the upload page /ota of the webinterface.
void CONFIGMANAGER::setupArduinoOTA() {
#ifdef ENABLE_ARDUINO_OTA
    ArduinoOTA.setHostname(mainConfig.wifiConfig.hostname.c_str());
    ArduinoOTA.setMdnsEnabled(false);
    ArduinoOTA.onStart([]() { DPRINTLN("ArduinoOTA: update started"); });
    ArduinoOTA.onEnd([]() { DPRINTLN("ArduinoOTA: update finished, restarting"); });
    ArduinoOTA.onError([](ota_error_t error) { DPRINTLN("ArduinoOTA: error " + String(error)); });
    ArduinoOTA.begin();
    DPRINTLN("ConfigManager: ArduinoOTA enabled (developer build)");
#endif
}

// Only letters, digits and '-' are allowed in host names
String CONFIGMANAGER::sanitizeHostname(const String &name) {
    String result;
    for (size_t i = 0; i < name.length() && result.length() < 32; i++) {
        char c = name[i];
        result += isalnum((unsigned char) c) || c == '-' ? c : '-';
    }
    return result.isEmpty() ? String("OCS2") : result;
}

// WiFi.setHostname() only takes effect when the interface is started. ESP-NOW starts it earlier,
// so the name is also set directly on the network interface.
void CONFIGMANAGER::applyHostname(const String &name) {
    WiFi.setHostname(name.c_str());
    esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (sta) {
        esp_netif_set_hostname(sta, name.c_str());
    }
}

void CONFIGMANAGER::startWiFi() {
    if (this->wifiStartRequested) {
        return;
    }
    this->wifiStartRequested = true;
    xTaskCreatePinnedToCore(
        [](void *parameter) {
        CONFIGMANAGER *configManager = static_cast<CONFIGMANAGER *>(parameter);
        for (;;) {
            xSemaphoreTake(PROTOCOL::radioMutex, portMAX_DELAY);
            if (mainConfig.wifiConfig.ssid.isEmpty()) {
                configManager->setupWiFiAP();
            } else {
                configManager->setupWiFiConnect();
            }
            xSemaphoreGive(PROTOCOL::radioMutex);

            server.on("/", [configManager]() {
                server.sendHeader("Location", "/cfg", true);
                server.send(302, "text/plain", "");
            });
            server.on("/d", []() {   // Append dump handler
                conf.dump(&server);
            });
            // Plain text diagnostics, reachable without login, shows no passwords
            server.on("/diag", HTTP_GET, []() { server.send(200, "text/plain", wifiDiag.statusText()); });
            server.onNotFound([configManager]() { configManager->handleNotFound(); });
            conf.setup(server, false);
            server.begin();
            setupArduinoOTA();
            WIFIDIAG::memMark("web server started");
            DPRINTLN("ConfigManager: HTTP server started");

            vTaskDelay(100);
            GLOBAL.configManagerWiFiInitialized = true;

            vTaskDelete(NULL);   // Delete the task after setup
        }
    },
        "ConfigManager Wifi setup", 4096, this, DEFAULT_TASK_PRIORITY, NULL, DEFAULT_TASK_CPU);
}

void CONFIGMANAGER::setupWiFiAP() {
    if (WiFi.getMode() != WIFI_AP_STA) {
        WiFi.mode(WIFI_AP_STA);
    }
    PROTOCOL::applyCustomMacAddress();

    applyHostname(mainConfig.wifiConfig.hostname);
    Serial.println("Creating hotspot");
    delay(100);
    IPAddress apIP(192, 168, 4, 1);
    WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
    uint32_t chipId = 0;
    for (int i = 0; i < 17; i = i + 8) {
        chipId |= ((ESP.getEfuseMac() >> (40 - i)) & 0xff) << i;
    }
    char ssid[30];
    snprintf(ssid, sizeof(ssid), "OCS2-%06X", chipId);
    WiFi.softAP(ssid, NULL, 1);

    DPRINTLN("Use your phone or computer to connect to the Wi-Fi network " + String(ssid));
    DPRINTLN("Then open http://" + WiFi.softAPIP().toString() + " in your browser");
    DPRINTLN("Adjust the configuration to your needs and reboot the ESP32 afterwards.");
    DPRINTLN("----------------------------------------");
}

// Starts the connection to the router without waiting for it, handleWiFi() supervises it
void CONFIGMANAGER::setupWiFiConnect() {
    WiFi.mode(WIFI_STA);
    // The clients send ESP-NOW messages to the custom MAC address. It has to be set before connecting,
    // changing it later disconnects the station.
    PROTOCOL::applyCustomMacAddress();
    WiFi.setSleep(false);   // Power save delays ESP-NOW messages
    applyHostname(mainConfig.wifiConfig.hostname);
    WiFi.setAutoReconnect(true);
    WiFi.begin(mainConfig.wifiConfig.ssid.c_str(), mainConfig.wifiConfig.pass.c_str());
    DPRINTLN("ConfigManager: connecting to " + mainConfig.wifiConfig.ssid + " as " + mainConfig.wifiConfig.hostname);

    this->lastConnected_MS = millis();
    this->stationMode      = true;
}

// Handler function for Home page
void CONFIGMANAGER::handleRoot() {

    String out("<h2>Hello and welcome to configure your OPEN-CNC-Shield 2</h2>");
    out += "<a href='/cfg'>Edit config</a>";

    server.send(200, "text/html", out);
}

// Handler for page not found
void CONFIGMANAGER::handleNotFound() {
    String message = "File Not Found\n\n";
    message += "URI: ";
    message += server.uri();
    message += "\nMethod: ";
    message += (server.method() == HTTP_GET) ? "GET" : "POST";
    message += "\nArguments: ";
    message += server.args();
    message += "\n";
    for (uint8_t i = 0; i < server.args(); i++) {
        message += " " + server.argName(i) + ": " + server.arg(i) + "\n";
    }
    server.send(404, "text/plain", message);
}

void CONFIGMANAGER::printMainConfig() {
    String boardTypes[] = {"OCS2", "OCS2_Mini", "undefinded"};
    String axisMapping[] = {"X", "Y", "Z", "A", "B", "C"};
    DPRINTLN("OCS2 configuration: ");
    DPRINTLN("Board Type: \t\t\t" + boardTypes[mainConfig.versionInfo.boardType]);
    DPRINTLN("Version: \t\t\t" + String(mainConfig.versionInfo.major) + "." + String(mainConfig.versionInfo.minor));
    DPRINTLN("Enable Web Interface: \t\t" + String(mainConfig.enableWebInterface));
    DPRINTLN("Control Handwheel Functions: \t" + String(mainConfig.controlHandWheelFunctions));
    DPRINTLN("Control Driver Enable: \t\t" + String(mainConfig.controlDriverEnable));
    DPRINTLN("Reverse Enable State: \t\t" + String(mainConfig.reverseEnableState));
    DPRINTLN("Outputs Inverted: \t\t" + String(mainConfig.outputsInverted));
    DPRINTLN("MAC Address Custom Byte: \t" + String(mainConfig.macAddressCustomByte));
    DPRINTLN("Debug Serial Output: \t\t" + String(mainConfig.debugSerialOutput));
    DPRINTLN("Reset on Connection Loss: \t" + String(mainConfig.resetFeedrateAndRotationOnTimeout));
    DPRINTLN("FluidNC Jogging: \t\t" + String(mainConfig.fluidNCJogging));
    DPRINTLN("Min Jogging Speed: \t\t" + String(mainConfig.fluidNCMinJoggingSpeed));
    DPRINTLN("Autosquare Button Press Time: \t" + String(mainConfig.autosquareButtonPressTime));
    DPRINTLN("Stepper Acceleration: \t\t" + String(mainConfig.stepperAcceleration));
    DPRINTLN("------------------------------------");
    DPRINTLN("Axis 1 Configuration: ");
    DPRINTLN("Active: \t\t\t" + String(mainConfig.autosquareConfig[0].active));
    DPRINTLN("Motor 1: \t\t\t" + axisMapping[mainConfig.autosquareConfig[0].motor1]);
    DPRINTLN("Motor 1 Endstop Input: \t\t" + String(mainConfig.autosquareConfig[0].motor1EndstopInput));
    DPRINTLN("Motor 1 Endstop Inverted: \t" + String(mainConfig.autosquareConfig[0].motor1EndstopInverted));
    DPRINTLN("Motor 1 Drive Back Distance: \t" + String(mainConfig.autosquareConfig[0].motor1DriveBackDistance_mm));
    DPRINTLN("Motor 2: \t\t\t" + axisMapping[mainConfig.autosquareConfig[0].motor2]);
    DPRINTLN("Motor 2 Endstop Input: \t\t" + String(mainConfig.autosquareConfig[0].motor2EndstopInput));
    DPRINTLN("Motor 2 Endstop Inverted: \t" + String(mainConfig.autosquareConfig[0].motor2EndstopInverted));
    DPRINTLN("Motor 2 Drive Back Distance: \t" + String(mainConfig.autosquareConfig[0].motor2DriveBackDistance_mm));
    DPRINTLN("Steps per Revolution: \t\t" + String(mainConfig.autosquareConfig[0].stepsPerRevolution));
    DPRINTLN("mm per Revolution: \t\t" + String(mainConfig.autosquareConfig[0].mmPerRevolution));
    DPRINTLN("AS Speed: \t\t\t" + String(mainConfig.autosquareConfig[0].asSpeed_mm_s));
    DPRINTLN("Reverse Motor Direction: \t" + String(mainConfig.autosquareConfig[0].reverseMotorDirection));
    DPRINTLN("------------------------------------");
    DPRINTLN("Axis 2 Configuration: ");
    DPRINTLN("Active: \t\t\t" + String(mainConfig.autosquareConfig[1].active));
    DPRINTLN("Motor 1: \t\t\t" + axisMapping[mainConfig.autosquareConfig[1].motor1]);
    DPRINTLN("Motor 1 Endstop Input: \t\t" + String(mainConfig.autosquareConfig[1].motor1EndstopInput));
    DPRINTLN("Motor 1 Endstop Inverted: \t" + String(mainConfig.autosquareConfig[1].motor1EndstopInverted));
    DPRINTLN("Motor 1 Drive Back Distance: \t" + String(mainConfig.autosquareConfig[1].motor1DriveBackDistance_mm));
    DPRINTLN("Motor 2: \t\t\t" + axisMapping[mainConfig.autosquareConfig[1].motor2]);
    DPRINTLN("Motor 2 Endstop Input: \t\t" + String(mainConfig.autosquareConfig[1].motor2EndstopInput));
    DPRINTLN("Motor 2 Endstop Inverted: \t" + String(mainConfig.autosquareConfig[1].motor2EndstopInverted));
    DPRINTLN("Motor 2 Drive Back Distance: \t" + String(mainConfig.autosquareConfig[1].motor2DriveBackDistance_mm));
    DPRINTLN("Steps per Revolution: \t\t" + String(mainConfig.autosquareConfig[1].stepsPerRevolution));
    DPRINTLN("mm per Revolution: \t\t" + String(mainConfig.autosquareConfig[1].mmPerRevolution));
    DPRINTLN("AS Speed: \t\t\t" + String(mainConfig.autosquareConfig[1].asSpeed_mm_s));
    DPRINTLN("Reverse Motor Direction: \t" + String(mainConfig.autosquareConfig[1].reverseMotorDirection));
    DPRINTLN("------------------------------------");
    DPRINTLN("Axis 3 Configuration: ");
    DPRINTLN("Active: \t\t\t" + String(mainConfig.autosquareConfig[2].active));
    DPRINTLN("Motor 1: \t\t\t" + axisMapping[mainConfig.autosquareConfig[2].motor1]);
    DPRINTLN("Motor 1 Endstop Input: \t\t" + String(mainConfig.autosquareConfig[2].motor1EndstopInput));
    DPRINTLN("Motor 1 Endstop Inverted: \t" + String(mainConfig.autosquareConfig[2].motor1EndstopInverted));
    DPRINTLN("Motor 1 Drive Back Distance: \t" + String(mainConfig.autosquareConfig[2].motor1DriveBackDistance_mm));
    DPRINTLN("Motor 2: \t\t\t" + axisMapping[mainConfig.autosquareConfig[2].motor2]);
    DPRINTLN("Motor 2 Endstop Input: \t\t" + String(mainConfig.autosquareConfig[2].motor2EndstopInput));
    DPRINTLN("Motor 2 Endstop Inverted: \t" + String(mainConfig.autosquareConfig[2].motor2EndstopInverted));
    DPRINTLN("Motor 2 Drive Back Distance: \t" + String(mainConfig.autosquareConfig[2].motor2DriveBackDistance_mm));
    DPRINTLN("Steps per Revolution: \t\t" + String(mainConfig.autosquareConfig[2].stepsPerRevolution));
    DPRINTLN("mm per Revolution: \t\t" + String(mainConfig.autosquareConfig[2].mmPerRevolution));
    DPRINTLN("AS Speed: \t\t\t" + String(mainConfig.autosquareConfig[2].asSpeed_mm_s));
    DPRINTLN("Reverse Motor Direction: \t" + String(mainConfig.autosquareConfig[2].reverseMotorDirection));
    DPRINTLN("------------------------------------");
    DPRINTLN("WiFi Configuration: ");
    DPRINTLN("SSID: \t\t\t" + mainConfig.wifiConfig.ssid);
    DPRINTLN(String("Password: \t\t\t") + (mainConfig.wifiConfig.pass.isEmpty() ? "(empty)" : "***"));
    DPRINTLN("Hostname: \t\t\t" + mainConfig.wifiConfig.hostname);
}
