#ifndef __LOWLEVEL_H
#define __LOWLEVEL_H

// Include
#include "stdinc.h"

// Functions
//
void LL_ToggleBoardLED();
void LL_ResetOutputs();
bool LL_StartPreciseEvent(Int16U Delay, bool TimeX10);
void LL_StopPreciseEvent();
void LL_SyncScope(bool State);
void LL_ExtIndication(bool State);
void LL_ExtIndicationToggle();
bool LL_GetSafetyState();
bool LL_DCUReady();
bool LL_CSU_ITrig();

#endif // __LOWLEVEL_H
