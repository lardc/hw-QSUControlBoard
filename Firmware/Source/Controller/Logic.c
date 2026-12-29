#include "Logic.h"
#include "Common.h"
#include "Controller.h"
#include "DataTable.h"
#include "DeviceProfile.h"
#include "BCCIMHighLevel.h"
#include "Global.h"

volatile ExternalDeviceState LOGIC_ExtDeviceState;
volatile DeviceSubState LOGIC_StateRealTime = LSRT_None;
volatile Int32U LOGIC_RealTimeCounter = 0;
static volatile LogicState LOGIC_State = LS_None;
static Int64U Timeout, TimerNewTry;
static DRCUConfig DRCUSettings;
static Int16U MeasurementMode, CROVU_Voltage, CROVU_VoltageRate, FCROVU_IShortCircuit;
static Boolean CROVU_StartConfig;

LogicState LOGIC_GetState(void)
{
	return LOGIC_State;
}
// ----------------------------------------

void LOGIC_RealTime()
{
	if(LOGIC_StateRealTime != LSRT_None && LOGIC_StateRealTime != LSRT_WaitForConfig)
		++LOGIC_RealTimeCounter;
}
// ----------------------------------------

void LOGIC_ResetState()
{
	LOGIC_StateRealTime = LSRT_None;
	LOGIC_RealTimeCounter = 0;
	LOGIC_State = LS_None;
}
// ----------------------------------------

static void LOGIC_CacheVariables()
{
	LOGIC_ExtDeviceState.CROVU.Emulate	= DataTable[REG_EMULATE_CROVU];
	LOGIC_ExtDeviceState.FCROVU.Emulate	= DataTable[REG_EMULATE_FCROVU];
	LOGIC_ExtDeviceState.DCU.Emulate	= DataTable[REG_EMULATE_DCU];
	LOGIC_ExtDeviceState.RCU.Emulate	= DataTable[REG_EMULATE_RCU];
	LOGIC_ExtDeviceState.SCOPE.Emulate	= DataTable[REG_EMULATE_SCOPE];
}
// ----------------------------------------

void LOGIC_FaultResetPrepare()
{
	LOGIC_CacheVariables();
	BHL_ResetError();
	LOGIC_State = LS_CLR_CROVU;
}
// ----------------------------------------

void LOGIC_PowerOnPrepare()
{
	LOGIC_CacheVariables();
	TimerNewTry = 0;
	LOGIC_State = LS_PON_CROVU;
}
// ----------------------------------------

void LOGIC_ConfigurePrepare()
{
	LOGIC_CacheVariables();
	MeasurementMode = DataTable[REG_MODE];
	CROVU_Voltage = DataTable[REG_OFF_STATE_VOLTAGE];
	CROVU_VoltageRate = DataTable[REG_OSV_RATE] * 10;
	CROVU_StartConfig = TRUE;

	DRCUSettings.Current = DataTable[REG_DIRECT_CURRENT];
	DRCUSettings.CurrentRateNum = DataTable[REG_CURRENT_FALL_RATE];
	// Нейтральные поправки RCU. Коэффициент усиления тока в тысячных долях.
	DRCUSettings.V_Offset = 0;
	DRCUSettings.V_K = 0;
	DRCUSettings.V_K2 = 0;
	DRCUSettings.I_Ctrl_Offset = 0;
	DRCUSettings.I_Ctrl_K = 1000;

	FCROVU_IShortCircuit = DataTable[REG_FCROVU_I_SHORT];
	if(!FCROVU_IShortCircuit)
		FCROVU_IShortCircuit = DRCUSettings.Current / 2;

	Timeout = CONTROL_TimeCounter + TIMEOUT_HL_PRE_CONF_LOGIC;
	LOGIC_State = LS_CFG_WaitReady;
}
// ----------------------------------------

void LOGIC_PowerOffPrepare()
{
	LOGIC_CacheVariables();
	LOGIC_State = LS_POFF_CROVU;
}
// ----------------------------------------

static Boolean LOGIC_UpdateDeviceState(Boolean PowerOn)
{
	if(!CMN_UpdateNodeState(REG_CROVU_NODE_ID, &LOGIC_ExtDeviceState.CROVU))
		return FALSE;

	if(!CMN_UpdateNodeState(REG_FCROVU_NODE_ID, &LOGIC_ExtDeviceState.FCROVU))
		return FALSE;

	if(!CMN_UpdateNodeState(REG_DCU_NODE_ID, &LOGIC_ExtDeviceState.DCU))
		return FALSE;

	if(!CMN_UpdateNodeState(REG_RCU_NODE_ID, &LOGIC_ExtDeviceState.RCU))
		return FALSE;

	if(LOGIC_ExtDeviceState.SCOPE.Emulate || (PowerOn && CONTROL_TimeCounter < TimerNewTry))
		return TRUE;

	Int16U State;
	Int16U Error = SCCIM_Read16(&DEVICE_RS232_Master_Interface, NODEID_SCCI_SCOPE, COMM_REG_DEV_STATE, &State);
	if(Error == ERR_NO_ERROR)
	{
		LOGIC_ExtDeviceState.SCOPE.State = State;
		TimerNewTry = 0;
	}
	else if(PowerOn)
	{
		// При включении осциллограф может ещё загружаться.
		LOGIC_ExtDeviceState.SCOPE.State = DS_SCOPE_DUMMY;
		TimerNewTry = CONTROL_TimeCounter + TIMEOUT_HL_LOGIC;
	}
	else
	{
		CONTROL_SwitchToFault(FAULT_PROTOCOL);
		DataTable[REG_SLAVE_ERR] = Error;
		DataTable[REG_SLAVE_DEVICE] = NODEID_SCCI_SCOPE;
		DataTable[REG_SLAVE_FUNC] = FUNCTION_READ;
		DataTable[REG_SLAVE_EXTDATA] = COMM_REG_DEV_STATE;
		LOGIC_State = LS_Error;
		return FALSE;
	}
	return TRUE;
}
// ----------------------------------------

static Boolean LOGIC_ScopeCall(Int16U Action)
{
	Int16U Error = SCCIM_Call(&DEVICE_RS232_Master_Interface, NODEID_SCCI_SCOPE, Action);
	if(Error == ERR_NO_ERROR)
		return TRUE;

	CONTROL_SwitchToFault(FAULT_PROTOCOL);
	DataTable[REG_SLAVE_ERR] = Error;
	DataTable[REG_SLAVE_DEVICE] = NODEID_SCCI_SCOPE;
	DataTable[REG_SLAVE_FUNC] = FUNCTION_CALL;
	DataTable[REG_SLAVE_EXTDATA] = Action;
	LOGIC_State = LS_Error;
	return FALSE;
}
// ----------------------------------------

void LOGIC_Process()
{
	if(LOGIC_State == LS_None || LOGIC_State == LS_Error || LOGIC_State == LS_WaitCommutation)
		return;

	// Настройка реального осциллографа в LS_CFG_SCOPE пока не перенесена.
	if(LOGIC_State == LS_CFG_SCOPE && !LOGIC_ExtDeviceState.SCOPE.Emulate)
		return;

	Boolean PowerOn = LOGIC_State >= LS_PON_CROVU && LOGIC_State <= LS_PON_WaitStates;
	BHL_ResetError();
	if(!LOGIC_UpdateDeviceState(PowerOn))
	{
		if(LOGIC_State != LS_Error)
		{
			CONTROL_SwitchToFault(FAULT_PROTOCOL);
			LOGIC_State = LS_Error;
		}
		return;
	}

	switch(LOGIC_State)
	{
		case LS_CLR_CROVU:
			CMN_ResetNodeFault(REG_CROVU_NODE_ID, &LOGIC_ExtDeviceState.CROVU, &LOGIC_State, LS_CLR_FCROVU);
			break;

		case LS_CLR_FCROVU:
			CMN_ResetNodeFault(REG_FCROVU_NODE_ID, &LOGIC_ExtDeviceState.FCROVU, &LOGIC_State, LS_CLR_DCU);
			break;

		case LS_CLR_DCU:
			CMN_ResetNodeFault(REG_DCU_NODE_ID, &LOGIC_ExtDeviceState.DCU, &LOGIC_State, LS_CLR_RCU);
			break;

		case LS_CLR_RCU:
			CMN_ResetNodeFault(REG_RCU_NODE_ID, &LOGIC_ExtDeviceState.RCU, &LOGIC_State, LS_CLR_SCOPE);
			break;

		case LS_CLR_SCOPE:
			if(LOGIC_ExtDeviceState.SCOPE.Emulate || LOGIC_ExtDeviceState.SCOPE.State != CDS_Fault ||
					LOGIC_ScopeCall(COMM_ACT_FAULT_CLEAR))
				LOGIC_State = LS_None;
			break;

		case LS_PON_CROVU:
			CMN_NodePowerOn(REG_CROVU_NODE_ID, &LOGIC_ExtDeviceState.CROVU, &LOGIC_State,
					FAULT_LOGIC_CROVU, LS_PON_FCROVU);
			break;

		case LS_PON_FCROVU:
			CMN_NodePowerOn(REG_FCROVU_NODE_ID, &LOGIC_ExtDeviceState.FCROVU, &LOGIC_State,
					FAULT_LOGIC_FCROVU, LS_PON_DCU);
			break;

		case LS_PON_DCU:
			CMN_NodePowerOn(REG_DCU_NODE_ID, &LOGIC_ExtDeviceState.DCU, &LOGIC_State,
					FAULT_LOGIC_DCU, LS_PON_RCU);
			break;

		case LS_PON_RCU:
			CMN_NodePowerOn(REG_RCU_NODE_ID, &LOGIC_ExtDeviceState.RCU, &LOGIC_State,
					FAULT_LOGIC_RCU, LS_PON_SCOPE);
			break;

		case LS_PON_SCOPE:
			if(!LOGIC_ExtDeviceState.SCOPE.Emulate)
			{
				switch(LOGIC_ExtDeviceState.SCOPE.State)
				{
					case CDS_Fault:
						if(!LOGIC_ScopeCall(COMM_ACT_FAULT_CLEAR))
							return;
						break;
					case CDS_Disabled:
						CONTROL_SwitchToFault(FAULT_LOGIC_SCOPE);
						DataTable[REG_FAULT_REASON_EXT] = FAULTEX_PON_WRONG_STATE;
						LOGIC_State = LS_Error;
						return;
					case CDS_InProcess:
						if(!LOGIC_ScopeCall(ACT_SCOPE_STOP_TEST))
							return;
						break;
				}
			}
			Timeout = CONTROL_TimeCounter + TIMEOUT_HL_LOGIC_POWER_ON;
			LOGIC_State = LS_PON_WaitStates;
			break;

		case LS_PON_WaitStates:
			CMN_WaitNodesReadyPowerOn(CONTROL_TimeCounter, Timeout, &LOGIC_ExtDeviceState, &LOGIC_State);
			break;

		case LS_CFG_WaitReady:
			CMN_WaitNodesReadyPreConfig(CONTROL_TimeCounter, Timeout, &LOGIC_ExtDeviceState, &LOGIC_State, LS_CFG_CROVU);
			break;

		case LS_CFG_CROVU:
		{
			if(LOGIC_ExtDeviceState.CROVU.Emulate || MeasurementMode == MODE_QRR_ONLY)
				LOGIC_State = LS_CFG_FCROVU;
			else
			{
				Int16U Node = DataTable[REG_CROVU_NODE_ID];
				if(CROVU_StartConfig)
				{
					if(BHL_WriteRegister(Node, REG_CROVU_DESIRED_VOLTAGE, CROVU_Voltage) &&
							BHL_WriteRegister(Node, REG_CROVU_VOLTAGE_RATE, CROVU_VoltageRate) &&
							BHL_WriteRegister(Node, REG_CROVU_CSU_VOLTAGE, 0) &&
							BHL_Call(Node, ACT_CROVU_APPLY_SETTINGS))
						CROVU_StartConfig = FALSE;
				}
				else if(LOGIC_ExtDeviceState.CROVU.State == CDS_Ready && BHL_Call(Node, ACT_CROVU_ENABLE_EXT_SYNC))
					LOGIC_State = MeasurementMode == MODE_DVDT_ONLY ? LS_None : LS_CFG_FCROVU;
			}
			break;
		}

		case LS_CFG_FCROVU:
		{
			if(!LOGIC_ExtDeviceState.FCROVU.Emulate && MeasurementMode != MODE_QRR_ONLY)
			{
				Int16U Node = DataTable[REG_FCROVU_NODE_ID];
				if(!BHL_WriteRegister(Node, REG_FCROVU_V_RATE_VALUE, CROVU_VoltageRate) ||
						!BHL_WriteRegister(Node, REG_FCROVU_I_SHORT_CIRCUIT, FCROVU_IShortCircuit) ||
						!BHL_Call(Node, ACT_FCROVU_CONFIG))
					break;
			}
			Timeout = CONTROL_TimeCounter + TIMEOUT_HL_LOGIC;
			LOGIC_State = LS_CFG_DCU;
			break;
		}

		case LS_CFG_DCU:
			CMN_ConfigDRCU(REG_DCU_NODE_ID, &LOGIC_ExtDeviceState.DCU, &DRCUSettings, &LOGIC_State, LS_CFG_RCU,
					CONTROL_TimeCounter, Timeout, FAULT_LOGIC_DCU);
			break;

		case LS_CFG_RCU:
			CMN_ConfigDRCU(REG_RCU_NODE_ID, &LOGIC_ExtDeviceState.RCU, &DRCUSettings, &LOGIC_State, LS_CFG_SCOPE,
					CONTROL_TimeCounter, Timeout, FAULT_LOGIC_RCU);
			break;

		case LS_CFG_SCOPE:
			Timeout = CONTROL_TimeCounter + TIMEOUT_HL_LOGIC;
			LOGIC_State = LS_CFG_WaitStates;
			break;

		case LS_CFG_WaitStates:
			CMN_WaitNodesReadyConfig(CONTROL_TimeCounter, Timeout, &LOGIC_ExtDeviceState, &LOGIC_State,
					MeasurementMode == MODE_QRR_ONLY);
			break;

		case LS_POFF_CROVU:
			CMN_NodePowerOff(REG_CROVU_NODE_ID, &LOGIC_ExtDeviceState.CROVU, &LOGIC_State,
					FAULT_LOGIC_CROVU, LS_POFF_FCROVU);
			break;

		case LS_POFF_FCROVU:
			CMN_NodePowerOff(REG_FCROVU_NODE_ID, &LOGIC_ExtDeviceState.FCROVU, &LOGIC_State,
					FAULT_LOGIC_FCROVU, LS_POFF_DCU);
			break;

		case LS_POFF_DCU:
			CMN_NodePowerOff(REG_DCU_NODE_ID, &LOGIC_ExtDeviceState.DCU, &LOGIC_State,
					FAULT_LOGIC_DCU, LS_POFF_RCU);
			break;

		case LS_POFF_RCU:
			CMN_NodePowerOff(REG_RCU_NODE_ID, &LOGIC_ExtDeviceState.RCU, &LOGIC_State,
					FAULT_LOGIC_RCU, LS_POFF_SCOPE);
			break;

		case LS_POFF_SCOPE:
			if(LOGIC_ExtDeviceState.SCOPE.Emulate || LOGIC_ExtDeviceState.SCOPE.State != CDS_InProcess ||
					LOGIC_ScopeCall(ACT_SCOPE_STOP_TEST))
				LOGIC_State = LS_None;
			break;

		default:
			break;
	}

	if(BHL_GetError().ErrorCode != ERR_NO_ERROR)
	{
		CONTROL_SwitchToFault(FAULT_PROTOCOL);
		LOGIC_State = LS_Error;
	}
}
// ----------------------------------------
