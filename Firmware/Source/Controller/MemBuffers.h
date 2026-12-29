#ifndef __MEM_BUFFERS_H
#define __MEM_BUFFERS_H

#include "stdinc.h"
#include "Global.h"

// Variables
//
extern float MEMBUF_EP_Ut[VALUES_x_SIZE];
extern float MEMBUF_EP_Ut_Ch2[VALUES_x_SIZE];
extern float MEMBUF_EP_It[VALUES_x_SIZE];
extern float MEMBUF_EP_Ug[VALUES_x_SIZE];
extern float MEMBUF_EP_UgErr[VALUES_x_SIZE];
extern float MEMBUF_EP_Ig[VALUES_x_SIZE];

extern Int16U CONTROL_Values_1[SCOPE_VALUES_SIZE];
extern Int16U CONTROL_Values_2[SCOPE_VALUES_SIZE];
extern Int16U CONTROL_ValDiag[9][UNIT_MAX_NUM_OF_PULSES];
extern Int16U CONTROL_Values_1_Counter, CONTROL_Values_2_Counter, CONTROL_ValDiag_Counter;

extern volatile float CONTROL_ExtInfoData[VALUES_EXT_INFO_SIZE];

extern float MEMBUF_DMA_Ut[VALUES_POWER_DMA_SIZE];
extern float MEMBUF_DMA_It[VALUES_POWER_DMA_SIZE];
extern float MEMBUF_DMA_Ut2_UgIg[VALUES_POWER_DMA_SIZE];
extern float MEMBUF_DMA_IGBT_UgIg[2];

#endif // __MEM_BUFFERS_H
