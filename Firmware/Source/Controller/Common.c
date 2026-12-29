// Header
#include "Common.h"

// Includes
#include "BCCIMHighLevel.h"
#include "DataTable.h"
#include "DeviceObjectDictionary.h"
#include "Controller.h"
#include "Oscilloscope.h"

// Forward functions
static void CMN_WaitNodesReadyX(Int64U TimeCounter, Int64U Timeout, volatile ExternalDeviceState *FullStateStorage,
		volatile LogicState *CurrentLogicState, Boolean NodesConfig, Int16U Fault, LogicState NewState, Boolean MuteFCROVU);

// Functions
//
Boolean CMN_UpdateNodeState(Int16U NodeIDReg, volatile DeviceStateEntity *DevEntity)
{
	if(!DevEntity->Emulate)
	{
		Int16U Register;
		if(BHL_ReadRegister(DataTable[NodeIDReg], COMM_REG_DEV_STATE, &Register))
			DevEntity->State = Register;
		else
			return FALSE;
	}

	return TRUE;
}
//-----------------------------

void CMN_ResetNodeFault(Int16U NodeIDReg, volatile DeviceStateEntity *DevEntity, volatile LogicState *CurrentLogicState,
		LogicState NextLogicState)
{
	if(!DevEntity->Emulate && DevEntity->State == CDS_Fault)
	{
		if(BHL_Call(DataTable[NodeIDReg], COMM_ACT_FAULT_CLEAR))
			*CurrentLogicState = NextLogicState;
	}
	else
		*CurrentLogicState = NextLogicState;
}
//-----------------------------

void CMN_NodePowerOn(Int16U NodeIDReg, volatile DeviceStateEntity *DevEntity,
		volatile LogicState *CurrentLogicState, Int16U FaultCode, LogicState NextLogicState)
{
	if(!DevEntity->Emulate)
	{
		switch(DevEntity->State)
		{
			case CDS_None:
				if(!CONTROL_IsSafetyEvent() && BHL_Call(DataTable[NodeIDReg], COMM_ACT_ENABLE_POWER))
					*CurrentLogicState = NextLogicState;
				break;

			case CDS_Ready:
				if(BHL_Call(DataTable[NodeIDReg], COMM_ACT_DISABLE_POWER))
					if(!CONTROL_IsSafetyEvent() && BHL_Call(DataTable[NodeIDReg], COMM_ACT_ENABLE_POWER))
						*CurrentLogicState = NextLogicState;
				break;

			case CDS_Fault:
				if(BHL_Call(DataTable[NodeIDReg], COMM_ACT_FAULT_CLEAR))
					if(!CONTROL_IsSafetyEvent() && BHL_Call(DataTable[NodeIDReg], COMM_ACT_ENABLE_POWER))
						*CurrentLogicState = NextLogicState;
				break;

			case CDS_Disabled:
				CONTROL_SwitchToFault(FaultCode);
				DataTable[REG_FAULT_REASON_EXT] = FAULTEX_PON_WRONG_STATE;
				*CurrentLogicState = LS_Error;
				break;
		}
	}
	else
		*CurrentLogicState = NextLogicState;
}
//-----------------------------

void CMN_NodePowerOff(Int16U NodeIDReg, volatile DeviceStateEntity *DevEntity,
		volatile LogicState *CurrentLogicState, Int16U FaultCode, LogicState NextLogicState)
{
	if(!DevEntity->Emulate)
	{
		switch(DevEntity->State)
		{
			case CDS_None:
				*CurrentLogicState = NextLogicState;
				break;

			case CDS_Ready:
				if(BHL_Call(DataTable[NodeIDReg], COMM_ACT_DISABLE_POWER))
					*CurrentLogicState = NextLogicState;
				break;

			default:
				CONTROL_SwitchToFault(FaultCode);
				DataTable[REG_FAULT_REASON_EXT] = FAULTEX_POFF_WRONG_STATE;
				*CurrentLogicState = LS_Error;
				break;
		}
	}
	else
		*CurrentLogicState = NextLogicState;
}
//-----------------------------

static Boolean CMN_WriteRCUCorrections(Int16U NodeID, const DRCUConfig *Config)
{
	return BHL_WriteRegister(NodeID, DRCU_REG_I_TO_V_INTPS_EXT_OFFSET, Config->V_Offset) &&
			BHL_WriteRegister(NodeID, DRCU_REG_I_TO_V_INTPS_EXT_K, Config->V_K) &&
			BHL_WriteRegister(NodeID, DRCU_REG_I_TO_V_INTPS_EXT_K2, Config->V_K2) &&
			BHL_WriteRegister(NodeID, DRCU_REG_CTRL_EXT_OFFSET, Config->I_Ctrl_Offset) &&
			BHL_WriteRegister(NodeID, DRCU_REG_CTRL_EXT_K, Config->I_Ctrl_K);
}
// ----------------------------------------

void CMN_ConfigDRCU(Int16U NodeIDReg, volatile DeviceStateEntity *DevEntity, pDRCUConfig Config,
		volatile LogicState *CurrentLogicState, LogicState NextLogicState,
		Int64U TimeCounter, Int64U Timeout, Int16U Fault)
{
	if(!DevEntity->Emulate)
	{
		switch(DevEntity->State)
		{
			case DRCU_DS_ConfigReady:
				*CurrentLogicState = NextLogicState;
				break;

			case CDS_Ready:
				if(BHL_WriteRegister(DataTable[NodeIDReg], DRCU_REG_I_MAX_VALUE, Config->Current) &&
						BHL_WriteRegister(DataTable[NodeIDReg], DRCU_REG_I_RATE_INDEX, Config->CurrentRateNum) &&
						(NodeIDReg != REG_RCU_NODE_ID || CMN_WriteRCUCorrections(DataTable[NodeIDReg], Config)) &&
						BHL_Call(DataTable[NodeIDReg], DRCU_ACT_CONFIG))
					*CurrentLogicState = NextLogicState;
				break;

			default:
				if(TimeCounter >= Timeout)
				{
					CONTROL_SwitchToFault(Fault);
					DataTable[REG_FAULT_REASON_EXT] = FAULTEX_CFG_TIMEOUT;
					*CurrentLogicState = LS_Error;
				}
				break;
		}
	}
	else
		*CurrentLogicState = NextLogicState;
}
//-----------------------------

void CMN_WaitNodesReadyPowerOn(Int64U TimeCounter, Int64U Timeout, volatile ExternalDeviceState *FullStateStorage,
		volatile LogicState *CurrentLogicState)
{
	CMN_WaitNodesReadyX(TimeCounter, Timeout, FullStateStorage, CurrentLogicState, FALSE, FAULTEX_PON_TIMEOUT, LS_None, FALSE);
}
//-----------------------------

void CMN_WaitNodesReadyPreConfig(Int64U TimeCounter, Int64U Timeout, volatile ExternalDeviceState *FullStateStorage,
		volatile LogicState *CurrentLogicState, LogicState NewState)
{
	CMN_WaitNodesReadyX(TimeCounter, Timeout, FullStateStorage, CurrentLogicState, FALSE, FAULTEX_PRECFG_TIMEOUT, NewState, FALSE);
}
//-----------------------------

void CMN_WaitNodesReadyConfig(Int64U TimeCounter, Int64U Timeout, volatile ExternalDeviceState *FullStateStorage,
		volatile LogicState *CurrentLogicState, Boolean MuteFCROVU)
{
	CMN_WaitNodesReadyX(TimeCounter, Timeout, FullStateStorage, CurrentLogicState, TRUE, FAULTEX_CFG_TIMEOUT, LS_None, MuteFCROVU);
}
//-----------------------------

static void CMN_WaitNodesReadyX(Int64U TimeCounter, Int64U Timeout, volatile ExternalDeviceState *FullStateStorage,
		volatile LogicState *CurrentLogicState, Boolean NodesConfig, Int16U Fault, LogicState NewState, Boolean MuteFCROVU)
{
	Int16U DRCUWaitState, ScopeWaitState, FCROVUWaitState;

	if(NodesConfig)
	{
		FCROVUWaitState = MuteFCROVU ? CDS_Ready : CDS_ConfigReady;
		DRCUWaitState = DRCU_DS_ConfigReady;
		ScopeWaitState = CDS_InProcess;
	}
	else
	{
		FCROVUWaitState = CDS_Ready;
		DRCUWaitState = CDS_Ready;
		ScopeWaitState = CDS_None;
	}

	Boolean ReadyCROVU	= FullStateStorage->CROVU.Emulate || (FullStateStorage->CROVU.State == CDS_Ready);
	Boolean ReadyFCROVU	= FullStateStorage->FCROVU.Emulate || (FullStateStorage->FCROVU.State == FCROVUWaitState);
	Boolean ReadyDCU	= FullStateStorage->DCU.Emulate || (FullStateStorage->DCU.State == DRCUWaitState);
	Boolean ReadyRCU	= FullStateStorage->RCU.Emulate || (FullStateStorage->RCU.State == DRCUWaitState);
	Boolean ReadySCOPE	= FullStateStorage->SCOPE.Emulate || (FullStateStorage->SCOPE.State == ScopeWaitState);

	if(*CurrentLogicState == NewState || *CurrentLogicState == LS_Error)
		return;

	if(TimeCounter < Timeout)
	{
		if(ReadyCROVU && ReadyFCROVU && ReadyDCU && ReadyRCU && ReadySCOPE)
			*CurrentLogicState = NewState;
		return;
	}

	if(!FullStateStorage->SCOPE.Emulate)
		OSC_Call(ACT_SCOPE_STOP_TEST, TRUE);

	if(!ReadyCROVU)
		CONTROL_SwitchToFault(FAULT_LOGIC_CROVU);
	else if(!ReadyFCROVU)
		CONTROL_SwitchToFault(FAULT_LOGIC_FCROVU);
	else if(!ReadyDCU)
		CONTROL_SwitchToFault(FAULT_LOGIC_DCU);
	else if(!ReadyRCU)
		CONTROL_SwitchToFault(FAULT_LOGIC_RCU);
	else if(!ReadySCOPE)
		CONTROL_SwitchToFault(FAULT_LOGIC_SCOPE);
	else
		CONTROL_SwitchToFault(FAULT_LOGIC_GENERAL);

	DataTable[REG_FAULT_REASON_EXT] = Fault;
	*CurrentLogicState = LS_Error;
}
//-----------------------------
