#pragma once
#include <cstdint>
// Short human labels for ESP-IDF Wi-Fi disconnect reason codes
// (wifi_err_reason_t), for the connect log. Pure logic: host-testable.
// Only the codes plausible during a connect attempt are named; the log
// always prints the raw code too, so "unknown" loses nothing.

inline const char *wifiReasonLabel(uint8_t reason) {
    switch (reason) {
        case 2:   return "auth expired";
        case 3:   return "deauth by AP";
        case 4:   return "assoc expired";
        case 8:   return "left network";
        case 15:  return "4-way handshake timeout";
        case 23:  return "802.1X auth failed";
        case 39:  return "timeout";
        case 200: return "beacon timeout";
        case 201: return "network not found";
        case 202: return "auth failed (password?)";
        case 203: return "association refused";
        case 204: return "handshake timeout (password?)";
        case 205: return "connection failed";
        case 209: return "SA query timeout (PMF)";
        default:  return "unknown";
    }
}
