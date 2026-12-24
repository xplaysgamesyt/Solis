#pragma once
#include <atomic>
#include <string>
namespace ultra {
enum class NetworkState { Unknown, Disconnected, Connected };
struct NetworkReport {
    NetworkState state=NetworkState::Unknown;
    std::string ssid;
    std::string detail="Checking Wi-Fi...";
};
// Ordinary ac:u only. No credentials, config writes or radio overrides.
void readNetwork(NetworkReport&,const std::atomic<bool>&);
void connectSavedNetwork(NetworkReport&,const std::atomic<bool>&);
}
