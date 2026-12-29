#ifndef __MEM_BUFFERS_H
#define __MEM_BUFFERS_H

#include "stdinc.h"
#include "Global.h"

// Variables
//

extern Int16U CONTROL_Values_1[SCOPE_VALUES_SIZE];
extern Int16U CONTROL_Values_2[SCOPE_VALUES_SIZE];
extern Int16U CONTROL_ValDiag[9][UNIT_MAX_NUM_OF_PULSES];
extern Int16U CONTROL_Values_Slave[SCOPE_VALUES_SIZE];
extern Int16U CONTROL_Values_Slave_Counter;
extern Int16U CONTROL_Values_1_Counter, CONTROL_Values_2_Counter, CONTROL_ValDiag_Counter;

extern volatile float CONTROL_ExtInfoData[VALUES_EXT_INFO_SIZE];

#endif // __MEM_BUFFERS_H
