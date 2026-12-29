#pragma once
// Why joining a network failed, in words. The numbers are the radio's own
// disconnect reasons (wifi_err_reason_t), kept as numbers so that this also
// compiles for the tests on a PC.
#include <cstdio>
#include <cstdint>

namespace joining {
constexpr int Left=8;                     // this side hung up
enum class Kind { Silent, Missing, FiveOnly, Password, Security, Refused, Weak, Stuck, Address };
// linked: the network accepted the login. only5: the last survey heard this name
// on 5 GHz alone. asked: the radio took the request.
constexpr Kind kind(int reason,bool linked,bool only5,bool asked=true) {
    if (linked) return Kind::Address;
    switch (reason) {
    case 0: return !asked?Kind::Stuck:only5?Kind::FiveOnly:Kind::Silent;
    case 201: return only5?Kind::FiveOnly:Kind::Missing;
    case 14: case 15: case 202: case 204: return Kind::Password;
    case 210: case 211: return Kind::Security;
    case 5: case 203: case 208: return Kind::Refused;
    default: return Kind::Weak;
    }
}
// Two lines of at most 46 characters.
inline const char *what(Kind k) {
    switch (k) {
    case Kind::Missing: return "Network not found on 2.4 GHz.";
    case Kind::FiveOnly: return "This network was only heard on 5 GHz.";
    case Kind::Password: return "The router did not accept the password.";
    case Kind::Security: return "The network's security type does not fit.";
    case Kind::Refused: return "The router refused this device.";
    case Kind::Weak: return "The connection kept breaking off.";
    case Kind::Stuck: return "The radio did not start the login.";
    case Kind::Address: return "Login worked, but no IP address came.";
    default: return "No answer from the network.";
    }
}
inline const char *advice(Kind k) {
    switch (k) {
    case Kind::Missing: return "Check capitals and spaces in the name.";
    case Kind::FiveOnly: return "HEXDECK joins 2.4 GHz. Turn that on.";
    case Kind::Password: 
#ifdef HEXDECK_POCKET
        return "Check its capitals, then try again.";
#else
        return "Tap the password line to see what you type.";
#endif
    case Kind::Security: return "Set the router to WPA2 or WPA2/WPA3.";
    case Kind::Refused: return "Check its device limit or MAC filter.";
    case Kind::Weak: return "Move closer to the router and try again.";
    case Kind::Stuck: return "Switch the power off and on, then try again.";
    case Kind::Address: return "Check DHCP on the router, or restart it.";
    default: return "Try again, closer to the router.";
    }
}
}
