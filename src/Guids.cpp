// Guids.cpp
//
// Exactly one translation unit must instantiate storage for the GUIDs
// declared in sdk/Abi.h. `initguid.h` redefines the DEFINE_GUID macro to
// emit an actual definition (instead of an `extern` declaration) for any
// DEFINE_GUID(...) invocation that follows it -- so this file must include
// it before pulling in Abi.h, and no other file may define INITGUID.

#define INITGUID
#include <initguid.h>
#include "sdk/Abi.h"
