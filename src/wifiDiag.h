#pragma once

#include <Arduino.h>

// Diagnostics: logs reset reason, WiFi events (with disconnect reasons) and a periodic status line
// to the serial port. The same information is available at http://<mainboard>/diag
class WIFIDIAG {
  public:
    // Call as early as possible in setup(), before the WiFi is started
    void setup();
    // Call periodically
    void loop();
    // Plain text status report, e.g. for the /diag page
    String statusText();
    // Records free heap at a point of the startup, shown in the /diag page. Can be called from any task.
    static void memMark(const char *label);

  private:
    uint32_t lastStatusLog_MS = 0;
};

extern WIFIDIAG wifiDiag;
