#include <includes.h>

WIFIDIAG wifiDiag;

// Interval of the periodic status line in the serial log
#define WIFI_DIAG_STATUS_INTERVAL_MS 10000
// Number of remembered events for the /diag page
#define WIFI_DIAG_HISTORY 20

static volatile uint32_t staConnects        = 0;
static volatile uint32_t staDisconnects     = 0;
static volatile uint32_t staGotIp           = 0;
static volatile uint32_t staLostIp          = 0;
static volatile uint32_t apClientJoins      = 0;
static volatile uint32_t apClientLeaves     = 0;
static volatile uint8_t lastReason          = 0;
static volatile int8_t lastDisconnectRssi   = 0;

struct MemMark {
    const char *label;
    uint32_t freeHeap;
    uint32_t maxBlock;
    uint32_t tasks;
};
static MemMark memMarks[24];
static uint8_t memMarkCount = 0;
static portMUX_TYPE memMarkMux = portMUX_INITIALIZER_UNLOCKED;

void WIFIDIAG::memMark(const char *label) {
    MemMark mark = {label, ESP.getFreeHeap(), ESP.getMaxAllocHeap(), (uint32_t) uxTaskGetNumberOfTasks()};
    portENTER_CRITICAL(&memMarkMux);
    if (memMarkCount < sizeof(memMarks) / sizeof(memMarks[0])) {
        memMarks[memMarkCount++] = mark;
    }
    portEXIT_CRITICAL(&memMarkMux);
}

static String eventHistory[WIFI_DIAG_HISTORY];
static uint8_t eventHistoryNext       = 0;
static SemaphoreHandle_t historyMutex = NULL;

static const char *resetReasonName(esp_reset_reason_t reason) {
    switch (reason) {
        case ESP_RST_POWERON: return "power on";
        case ESP_RST_EXT: return "external pin";
        case ESP_RST_SW: return "software restart";
        case ESP_RST_PANIC: return "CRASH (exception/panic)";
        case ESP_RST_INT_WDT: return "CRASH (interrupt watchdog)";
        case ESP_RST_TASK_WDT: return "CRASH (task watchdog)";
        case ESP_RST_WDT: return "CRASH (other watchdog)";
        case ESP_RST_DEEPSLEEP: return "deep sleep";
        case ESP_RST_BROWNOUT: return "BROWNOUT (power supply too weak)";
        case ESP_RST_SDIO: return "SDIO";
        default: return "unknown";
    }
}

// See wifi_err_reason_t in esp_wifi_types.h
static const char *disconnectReasonName(uint8_t reason) {
    switch (reason) {
        case 1: return "unspecified";
        case 2: return "auth expired";
        case 3: return "auth leave (router kicked us)";
        case 4: return "assoc expired (inactivity)";
        case 5: return "too many clients on router";
        case 6: return "not authenticated";
        case 7: return "not associated";
        case 8: return "assoc leave (disconnected by the mainboard itself)";
        case 15: return "4-way handshake timeout (wrong password?)";
        case 16: return "group key update timeout";
        case 23: return "802.1X auth failed";
        case 200: return "beacon timeout (signal lost)";
        case 201: return "network not found";
        case 202: return "auth failed (wrong password?)";
        case 203: return "assoc failed";
        case 204: return "handshake timeout (wrong password?)";
        case 205: return "connection failed";
        default: return "other";
    }
}

static const char *wifiStatusName(wl_status_t status) {
    switch (status) {
        case WL_IDLE_STATUS: return "idle";
        case WL_NO_SSID_AVAIL: return "network not found";
        case WL_SCAN_COMPLETED: return "scan completed";
        case WL_CONNECTED: return "connected";
        case WL_CONNECT_FAILED: return "connect failed";
        case WL_CONNECTION_LOST: return "connection lost";
        case WL_DISCONNECTED: return "disconnected";
        default: return "off";
    }
}

static String uptimeString() {
    uint32_t s = millis() / 1000;
    char buf[16];
    snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu", (unsigned long) (s / 3600), (unsigned long) ((s / 60) % 60), (unsigned long) (s % 60));
    return String(buf);
}

static void logEvent(const String &text) {
    String line = "[" + uptimeString() + "] " + text;
    Serial.println("WiFiDiag: " + line);
    if (historyMutex && xSemaphoreTake(historyMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        eventHistory[eventHistoryNext] = line;
        eventHistoryNext               = (eventHistoryNext + 1) % WIFI_DIAG_HISTORY;
        xSemaphoreGive(historyMutex);
    }
}

static String macToString(const uint8_t *mac) {
    char buf[18];
    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return String(buf);
}

static void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
    switch (event) {
        case ARDUINO_EVENT_WIFI_STA_CONNECTED:
            staConnects++;
            logEvent("STA connected, channel " + String(info.wifi_sta_connected.channel));
            break;
        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
            staDisconnects++;
            lastReason         = info.wifi_sta_disconnected.reason;
            lastDisconnectRssi = WiFi.RSSI();
            logEvent("STA disconnected, reason " + String(lastReason) + " = " + disconnectReasonName(lastReason));
            break;
        case ARDUINO_EVENT_WIFI_STA_GOT_IP:
            staGotIp++;
            logEvent("STA got IP " + WiFi.localIP().toString() + ", RSSI " + String(WiFi.RSSI()) + " dBm");
            break;
        case ARDUINO_EVENT_WIFI_STA_LOST_IP:
            staLostIp++;
            logEvent("STA lost IP");
            break;
        case ARDUINO_EVENT_WIFI_AP_START:
            logEvent("Hotspot started");
            break;
        case ARDUINO_EVENT_WIFI_AP_STOP:
            logEvent("Hotspot stopped");
            break;
        case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
            apClientJoins++;
            logEvent("Hotspot client connected " + macToString(info.wifi_ap_staconnected.mac));
            break;
        case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
            apClientLeaves++;
            logEvent("Hotspot client disconnected " + macToString(info.wifi_ap_stadisconnected.mac));
            break;
        default:
            break;
    }
}

void WIFIDIAG::setup() {
    historyMutex              = xSemaphoreCreateMutex();
    esp_reset_reason_t reason = esp_reset_reason();
    logEvent("Boot, firmware " + String(FIRMWARE_VERSION) + ", reset reason: " + resetReasonName(reason));
    WiFi.onEvent(onWiFiEvent);
}

void WIFIDIAG::loop() {
    if (millis() - lastStatusLog_MS < WIFI_DIAG_STATUS_INTERVAL_MS) {
        return;
    }
    lastStatusLog_MS = millis();
    String line      = "status: " + String(wifiStatusName(WiFi.status()));
    if (WiFi.status() == WL_CONNECTED) {
        line += ", RSSI " + String(WiFi.RSSI()) + " dBm, channel " + String(WiFi.channel());
    }
    line += ", hotspot clients " + String(WiFi.softAPgetStationNum());
    line += ", heap " + String(ESP.getFreeHeap()) + " (min " + String(ESP.getMinFreeHeap()) + ")";
    line += ", disconnects " + String(staDisconnects);
    Serial.println("WiFiDiag: [" + uptimeString() + "] " + line);
}

String WIFIDIAG::statusText() {
    String t;
    t += "Firmware:      " + String(FIRMWARE_VERSION) + "\n";
    t += "Uptime:        " + uptimeString() + "\n";
    t += "Reset reason:  " + String(resetReasonName(esp_reset_reason())) + "\n";
    t += "Free heap:     " + String(ESP.getFreeHeap()) + " (min " + String(ESP.getMinFreeHeap()) + ")\n";
    t += "WiFi mode:     " + String(WiFi.getMode()) + " (1=STA, 2=AP, 3=AP+STA)\n";
    t += "STA status:    " + String(wifiStatusName(WiFi.status())) + "\n";
    if (WiFi.status() == WL_CONNECTED) {
        t += "SSID:          " + WiFi.SSID() + "\n";
        t += "IP:            " + WiFi.localIP().toString() + "\n";
        t += "Hostname:      " + String(WiFi.getHostname()) + "\n";
        t += "RSSI:          " + String(WiFi.RSSI()) + " dBm\n";
        t += "Channel:       " + String(WiFi.channel()) + "\n";
    }
    t += "STA connects:  " + String(staConnects) + ", got IP " + String(staGotIp) + ", lost IP " + String(staLostIp) + "\n";
    t += "STA disconnects: " + String(staDisconnects);
    if (staDisconnects) {
        t += ", last reason " + String(lastReason) + " = " + disconnectReasonName(lastReason) + " (RSSI " + String(lastDisconnectRssi) + " dBm)";
    }
    t += "\n";
    t += "Hotspot clients: " + String(WiFi.softAPgetStationNum()) + " now, joins " + String(apClientJoins) + ", leaves " + String(apClientLeaves) + "\n";
    t += CONFIGMANAGER::securityDiagText();
    t += "\n" + PROTOCOL::diagText();
    t += "\nMemory during startup (free heap / largest block / tasks, change to previous step):\n";
    portENTER_CRITICAL(&memMarkMux);
    uint8_t markCount = memMarkCount;
    portEXIT_CRITICAL(&memMarkMux);
    for (uint8_t i = 0; i < markCount; i++) {
        char line[120];
        long diff = i ? (long) memMarks[i].freeHeap - (long) memMarks[i - 1].freeHeap : 0;
        snprintf(line, sizeof(line), "  %-32s %7lu / %6lu / %2lu  %+7ld\n", memMarks[i].label, (unsigned long) memMarks[i].freeHeap,
                 (unsigned long) memMarks[i].maxBlock, (unsigned long) memMarks[i].tasks, diff);
        t += line;
    }
    t += "  now                              " + String(ESP.getFreeHeap()) + " / " + String(ESP.getMaxAllocHeap()) + " / " +
         String(uxTaskGetNumberOfTasks()) + "\n";
    t += "\nLast events:\n";
    if (historyMutex && xSemaphoreTake(historyMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        for (uint8_t i = 0; i < WIFI_DIAG_HISTORY; i++) {
            const String &e = eventHistory[(eventHistoryNext + i) % WIFI_DIAG_HISTORY];
            if (e.length()) {
                t += e + "\n";
            }
        }
        xSemaphoreGive(historyMutex);
    }
    return t;
}
