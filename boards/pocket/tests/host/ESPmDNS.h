#pragma once
#include "Arduino.h"
#include "WiFi.h"
struct { bool begin(const char*) { return false; } void end() {} int queryService(const char*,const char*) { return 0; }
    String hostname(int) { return ""; } String instanceName(int) { return ""; } Address address(int) { return {}; } int port(int) { return 0; } } inline MDNS;
