// Header
#include "MemBuffers.h"

// Variables
//

Int16U CONTROL_Values_1[SCOPE_VALUES_SIZE];
Int16U CONTROL_Values_2[SCOPE_VALUES_SIZE];
Int16U CONTROL_ValDiag[9][UNIT_MAX_NUM_OF_PULSES];
Int16U CONTROL_Values_Slave[SCOPE_VALUES_SIZE];
Int16U CONTROL_Values_Slave_Counter;
Int16U CONTROL_Values_1_Counter, CONTROL_Values_2_Counter, CONTROL_ValDiag_Counter;

volatile float CONTROL_ExtInfoData[VALUES_EXT_INFO_SIZE] = {0};
