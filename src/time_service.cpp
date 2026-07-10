#include "time_service.h"
#include <M5Dial.h>
#include <WiFi.h>
#include <Preferences.h>
#include <ctime>
#include <sys/time.h>

namespace {

constexpr time_t PLAUSIBLE = 1600000000;  // Sep 2020 -- alles davor ist "nie gestellt"
bool valid = false;
time_t nextRtcWrite = 0;

time_t rtcToUnix() {
    auto dt = M5Dial.Rtc.getDateTime();
    struct tm t = {};
    t.tm_year = dt.date.year - 1900;
    t.tm_mon  = dt.date.month - 1;
    t.tm_mday = dt.date.date;
    t.tm_hour = dt.time.hours;
    t.tm_min  = dt.time.minutes;
    t.tm_sec  = dt.time.seconds;
    return mktime(&t);  // TZ=UTC0 -> mktime rechnet in UTC
}

void unixToRtc(time_t ts) {
    struct tm* g = gmtime(&ts);
    m5::rtc_datetime_t dt;
    dt.date.year    = g->tm_year + 1900;
    dt.date.month   = g->tm_mon + 1;
    dt.date.date    = g->tm_mday;
    dt.time.hours   = g->tm_hour;
    dt.time.minutes = g->tm_min;
    dt.time.seconds = g->tm_sec;
    M5Dial.Rtc.setDateTime(dt);
}

}  // namespace

void timeInit() {
    setenv("TZ", "UTC0", 1);
    tzset();
    time_t fromRtc = rtcToUnix();
    if (fromRtc > PLAUSIBLE) {
        struct timeval tv = {fromRtc, 0};
        settimeofday(&tv, nullptr);
        valid = true;
    }
    Preferences p;
    p.begin("2fadial", true);
    String ssid = p.getString("ssid", "");
    String pass = p.getString("pass", "");
    p.end();
    if (ssid.length()) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(ssid.c_str(), pass.c_str());
        configTime(0, 0, "pool.ntp.org");  // SNTP synct danach selbststaendig nach
    }
}

void timeLoop() {
    time_t now = time(nullptr);
    if (now < PLAUSIBLE) return;
    if (!valid || now >= nextRtcWrite) {
        unixToRtc(now);
        valid = true;
        nextRtcWrite = now + 24 * 3600;  // taeglich in die RTC sichern
    }
}

bool timeValid() { return valid; }
