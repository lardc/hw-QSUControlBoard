#ifndef __LOGIC_H
#define __LOGIC_H

// Include
//
#include "stdinc.h"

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
	LS_POFF_SCOPE		= 409
} LogicState;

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

LogicState LOGIC_GetState(void);
void LOGIC_ResetState(void);
void LOGIC_FaultResetPrepare(void);
void LOGIC_PowerOnPrepare(void);
void LOGIC_ConfigurePrepare(void);
void LOGIC_PowerOffPrepare(void);
void LOGIC_Process(void);

#endif // __LOGIC_H
