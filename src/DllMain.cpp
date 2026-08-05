// DllMain.cpp -- no per-thread/per-process state to set up.

#include "sdk/Abi.h"

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) {
    return TRUE;
}
