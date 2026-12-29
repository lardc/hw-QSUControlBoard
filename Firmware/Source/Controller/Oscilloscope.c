#include "Oscilloscope.h"

#include "CommonDictionary.h"
#include "Controller.h"
#include "DataTable.h"
#include "DeviceProfile.h"
#include "Global.h"

static Boolean PlotTransferCancelled;

static void OSC_ReportError(Int16U Error, Int16U Function, Int16U Address, Int16U Reason)
{
	CONTROL_SwitchToFault(Reason);
	DataTable[REG_SLAVE_ERR] = Error;
	DataTable[REG_SLAVE_DEVICE] = NODEID_SCCI_SCOPE;
	DataTable[REG_SLAVE_FUNC] = Function;
	DataTable[REG_SLAVE_EXTDATA] = Address;
	if(Reason == FAULT_LOGIC_SCOPE)
		DataTable[REG_FAULT_REASON_EXT] = FAULTEX_READ_TIMEOUT;
}
// ----------------------------------------

Boolean OSC_ReadState(pInt16U State, Boolean IgnoreError)
{
	Int16U Error = SCCIM_Read16(&DEVICE_RS232_Master_Interface, NODEID_SCCI_SCOPE, COMM_REG_DEV_STATE, State);
	if(Error && !IgnoreError)
		OSC_ReportError(Error, FUNCTION_READ, COMM_REG_DEV_STATE, FAULT_PROTOCOL);
	return Error == ERR_NO_ERROR;
}
// ----------------------------------------

Boolean OSC_Call(Int16U Action, Boolean IgnoreError)
{
	Int16U Error = SCCIM_Call(&DEVICE_RS232_Master_Interface, NODEID_SCCI_SCOPE, Action);
	if(Error && !IgnoreError)
		OSC_ReportError(Error, FUNCTION_CALL, Action, FAULT_PROTOCOL);
	return Error == ERR_NO_ERROR;
}
// ----------------------------------------

Boolean OSC_Configure(Int16U Mode, Int16U CurrentScale, Int16U SamplingTime)
{
	const struct
	{
		Int16U Address;
		Int16U Value;
	} Settings[] =
	{
		{REG_SCOPE_CURRENT_AMPL, CurrentScale},
		{REG_SCOPE_MEASURE_MODE, Mode},
		{REG_SCOPE_TR_050_METHOD, DataTable[REG_TRR_DETECTION_MODE]},
		{REG_SCOPE_VOLTAGE_AMPL, DataTable[REG_OFF_STATE_VOLTAGE]},
		{REG_SCOPE_DC_FALL_TIME, SamplingTime}
	};

	for(Int16U i = 0; i < sizeof(Settings) / sizeof(Settings[0]); ++i)
	{
		Int16U Error = SCCIM_Write16(&DEVICE_RS232_Master_Interface, NODEID_SCCI_SCOPE,
				Settings[i].Address, Settings[i].Value);
		if(Error)
		{
			OSC_ReportError(Error, FUNCTION_WRITE, Settings[i].Address, FAULT_PROTOCOL);
			return FALSE;
		}
	}
	if(CONTROL_IsSafetyEvent())
		return FALSE;

	return OSC_Call(ACT_SCOPE_START_TEST, FALSE);
}
// ----------------------------------------

Boolean OSC_ReadResults(ScopeResult *Result)
{
	ScopeResult Data = {0};
	Int16U QrrLow = 0, QrrHigh = 0, ReverseVoltage = 0;
	const struct
	{
		Int16U Address;
		pInt16U Value;
	} Registers[] =
	{
		{COMM_REG_OP_RESULT, &Data.OpResult},
		{COMM_REG_PROBLEM, &Data.Problem},
		{REG_SCOPE_RESULT_IRR, &Data.Irr},
		{REG_SCOPE_RESULT_TRR, &Data.Trr},
		{REG_SCOPE_RESULT_QRR, &QrrLow},
		{REG_SCOPE_RESULT_QRR_32B, &QrrHigh},
		{REG_SCOPE_RESULT_ZERO_I, &Data.ZeroI},
		{REG_SCOPE_RESULT_ZERO_V, &Data.ZeroV},
		{REG_SCOPE_RESULT_IDC, &Data.Idc},
		{REG_SCOPE_RESULT_DIDT, &Data.dIdt},
		{REG_SCOPE_RESULT_VD, &Data.Vd},
		{REG_SCOPE_RESULT_TS, &Data.Ts},
		{REG_SCOPE_RESULT_TF, &Data.Tf},
		{REG_SCOPE_EP_ELEMENT_FRACT, &Data.EPTimeFract},
		{REG_SCOPE_EP_STEP_FRACT_CNT, &Data.EPTimeFractCnt},
		{REG_SCOPE_RESULT_DUT_TRIG, &Data.DeviceTriggered},
		{REG_SCOPE_RESULT_VR_MIN, &ReverseVoltage}
	};

	for(Int16U i = 0; i < sizeof(Registers) / sizeof(Registers[0]); ++i)
	{
		// При ошибке расчёта Irr исходный алгоритм может использовать Idc и dIdt.
		Int16U Address = Registers[i].Address;
		if(Data.Problem && (Data.Problem != PROBLEM_CALC_IRR - PROBLEM_CALC_NONE ||
				(Address != REG_SCOPE_RESULT_IDC && Address != REG_SCOPE_RESULT_DIDT)))
			continue;

		Int16U Error = SCCIM_Read16(&DEVICE_RS232_Master_Interface, NODEID_SCCI_SCOPE, Address, Registers[i].Value);
		if(Error)
		{
			OSC_ReportError(Error, FUNCTION_READ, Address, FAULT_LOGIC_SCOPE);
			return FALSE;
		}
	}

	if(!Data.Problem)
	{
		Data.Qrr = ((Int32U)QrrHigh << 16) | QrrLow;
		Data.Vr_min = (Int16S)ReverseVoltage;
	}
	*Result = Data;
	return TRUE;
}
// ----------------------------------------

static Boolean OSC_ServicePlotTransfer()
{
	DEVPROFILE_ProcessRequestsBCCI();
	PlotTransferCancelled = CONTROL_State != DS_InProcess || CONTROL_IsSafetyEvent();
	return !PlotTransferCancelled;
}
// ----------------------------------------

Boolean OSC_ReadPlot(Int16U Endpoint, pInt16U Data, Int16U Size, pInt16U Count)
{
	PlotTransferCancelled = FALSE;
	Int16U Error = SCCIM_ReadArray16Callback(&DEVICE_RS232_Master_Interface, NODEID_SCCI_SCOPE,
			Endpoint, Size, Data, Count, &OSC_ServicePlotTransfer);
	if(Error && !PlotTransferCancelled && CONTROL_State == DS_InProcess && !CONTROL_IsSafetyEvent())
		OSC_ReportError(Error, FUNCTION_READ_BLOCK, Endpoint, FAULT_PROTOCOL);
	return Error == ERR_NO_ERROR;
}
// ----------------------------------------
