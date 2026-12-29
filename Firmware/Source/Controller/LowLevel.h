#ifndef __LOWLEVEL_H
#define __LOWLEVEL_H

// Include
#include "stdinc.h"

// Functions
//
void LL_ToggleBoardLED();
void LL_ResetOutputs();
void LL_SyncScope(bool State);
void LL_ExtIndication(bool State);
void LL_ExtIndicationToggle();
bool LL_GetSafetyState();
bool LL_DCUReady();
bool LL_CSU_ITrig();

#endif // __LOWLEVEL_H
