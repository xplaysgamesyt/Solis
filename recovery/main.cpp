#include <3ds.h>
#include "boot.hpp"
int main(){gfxInitDefault();gfxSet3D(false);gfxSetWide(false);ultra::recoveryConsole("Independent recovery application");gfxExit();return 0;}
