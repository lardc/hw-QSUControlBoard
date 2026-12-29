#ifndef __LOGIC_H
#define __LOGIC_H

// Include
//
#include "stdinc.h"
#include "Oscilloscope.h"

// Definitions
//
typedef enum __LogicState
{
	LS_None				= 0,
	LS_Error			= 1,
	LS_WaitCommutation,
	//
	LS_CLR_CROVU		= 100,
	LS_CLR_FCROVU,
	LS_CLR_DCU,
	LS_CLR_RCU			= 105,
	LS_CLR_SCOPE		= 108,
	//
	LS_PON_CROVU		= 200,
	LS_PON_FCROVU,
	LS_PON_DCU,
	LS_PON_RCU			= 205,
	LS_PON_SCOPE		= 209,
	LS_PON_WaitStates,
	//
	LS_CFG_WaitReady	= 300,
	LS_CFG_CROVU,
	LS_CFG_FCROVU,
	LS_CFG_DCU,
	LS_CFG_RCU			= 306,
	LS_CFG_SCOPE		= 309,
	LS_CFG_WaitStates,
	//
	LS_POFF_CROVU		= 400,
	LS_POFF_FCROVU,
	LS_POFF_DCU,
	LS_POFF_RCU			= 405,
	LS_POFF_SCOPE		= 409,
	//
	LS_READ_CROVU		= 500,
	LS_READ_FCROVU,
	LS_READ_DCU,
	LS_READ_RCU,
	LS_READ_SCOPE		= 505
} LogicState;

typedef enum __DeviceSubState
{
	LSRT_None					= 0,
	LSRT_WaitForConfig			= 1,
	LSRT_DirectPulseStart		= 2,
	LSRT_DirectPulseReady		= 3,
	LSRT_ReversePulseStart		= 4,
	LSRT_ReadDataPause			= 5,
	LSRT_GateDelay,
	LSRT_WaitFCROVU,
	LSRT_ReadDataReady,
	LSRT_DvDtSync,
	LSRT_DvDtResultPause
} DeviceSubState;

typedef struct __DeviceStateEntity
{
	Int16U State;
	Boolean Emulate;
} DeviceStateEntity;
//
typedef struct __ExternalDeviceState
{
	DeviceStateEntity CROVU;
	DeviceStateEntity FCROVU;
	DeviceStateEntity DCU;
	DeviceStateEntity RCU;
	DeviceStateEntity SCOPE;
} ExternalDeviceState;

extern volatile ExternalDeviceState LOGIC_ExtDeviceState;
extern ScopeResult LOGIC_ScopeResult;
extern volatile DeviceSubState LOGIC_StateRealTime;
extern volatile Int32U LOGIC_RealTimeCounter;

LogicState LOGIC_GetState(void);
void LOGIC_ResetState();
void LOGIC_FaultResetPrepare();
void LOGIC_PowerOnPrepare();
Boolean LOGIC_StartQrr(Boolean SinglePulse);
Boolean LOGIC_StartQrrTq(Boolean SinglePulse);
Boolean LOGIC_StartMeasurement(Int16U PulseCount, Int16U TrigTime, Boolean TimeX10);
void LOGIC_PowerOffPrepare();
void LOGIC_Process();
void LOGIC_RealTime();
bool LOGIC_GenerateSyncSequence(Int16U TrigTime, bool TimeX10);
void LOGIC_PreciseEvent();
void LOGIC_StopPulse();
void LOGIC_SafetyProblem();

#endif // __LOGIC_H
