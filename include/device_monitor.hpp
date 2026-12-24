#pragma once
#include <3ds.h>
namespace ultra {
// Read-only, asynchronous HID volume and optional CFGU model queries.
// No extra service initialization or worker starts during initial rendering.
class DeviceMonitor {
    struct State;
    State* state_=nullptr;
    Thread thread_=nullptr;
    bool attempted_=false;
    static void worker(void* data);
public:
    DeviceMonitor()=default;
    DeviceMonitor(const DeviceMonitor&)=delete;
    DeviceMonitor& operator=(const DeviceMonitor&)=delete;
    ~DeviceMonitor(){shutdown();}
    bool start();
    void setVolumeActive(bool active);
    void requestModel();
    unsigned revision()const;
    int rawVolume()const; // -1 when unavailable
    int model()const; // -2 pending/unrequested, -1 unavailable, 0..5 known
    bool shutdown();
};
}
