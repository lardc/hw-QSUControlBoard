#ifndef __OSCILLOSCOPE_H
#define __OSCILLOSCOPE_H

#include "stdinc.h"

typedef struct __ScopeResult
{
	Int16U OpResult;
	Int16U Problem;
	Int16U Irr;
	Int16U Trr;
	Int32U Qrr;
	Int16U ZeroI;
	Int16U ZeroV;
	Int16U Idc;
	Int16U dIdt;
	Int16U Vd;
	Int16U Ts;
	Int16U Tf;
	Int16U EPTimeFract;
	Int16U EPTimeFractCnt;
	Int16U DeviceTriggered;
	Int16S Vr_min;
} ScopeResult;

Boolean OSC_ReadState(pInt16U State, Boolean IgnoreError);
Boolean OSC_Call(Int16U Action, Boolean IgnoreError);
Boolean OSC_Configure(Int16U Mode, Int16U CurrentScale, Int16U SamplingTime);
Boolean OSC_ReadResults(ScopeResult *Result);
Boolean OSC_ReadPlot(Int16U Endpoint, pInt16U Data, Int16U Size, pInt16U Count);

#endif // __OSCILLOSCOPE_H
