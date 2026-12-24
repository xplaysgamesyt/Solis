#pragma once
#include <3ds.h>
namespace ultra {
void drawBootSplash();
bool startBootLog();
void bootLog(const char* stage);
void bootPending(const char* stage); // log ordinary operations only
void bootGuard(const char* stage); // mark risky render initialization
void bootComplete(const char* stage);
bool serviceAvailable(const char* name);
void recoveryConsole(const char* reason);
}
