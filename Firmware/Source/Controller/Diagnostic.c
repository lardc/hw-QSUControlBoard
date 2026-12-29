#include "Diagnostic.h"

#include "Board.h"
#include "BCCIxParams.h"
#include "Controller.h"
#include "DataTable.h"
#include "Delay.h"
#include "DeviceProfile.h"
#include "Global.h"
#include "Logic.h"
#include "LowLevel.h"
#include "MemBuffers.h"

// Приёмные и передающий ящики, настроенные штатным BCCIM_Init.
#define DIAG_CAN_ERROR_RX			6
#define DIAG_CAN_ARRAY_TX			7
#define DIAG_CAN_ARRAY_RX			8

static Int16U DIAG_ReadCanArray(Int16U Node, Int16U Endpoint, pInt16U Count);
static Boolean DIAG_Pulse(GPIO_PortPinSetting Pin, Int16U Duration, Boolean SyncCROVU);

// ----------------------------------------
Boolean DIAG_DispatchAction(Int16U ActionID, pInt16U UserError)
{
	if(ActionID == ACT_DIAG_SFTY_READ)
	{
		DataTable[REG_DBG] = LL_GetSafetyState();
		return TRUE;
	}

	switch(ActionID)
	{
		case ACT_DIAG_READ_REG:
		case ACT_DIAG_WRITE_REG:
		case ACT_DIAG_CALL:
		case ACT_DIAG_READ_EP:
		case ACT_DIAG_FILL_RESULTS:
		case ACT_DIAG_PULSE_DUT:
		case ACT_DIAG_PULSE_SW_DUT:
		case ACT_DIAG_PULSE_DC_SYNC:
		case ACT_DIAG_PULSE_RC_SYNC:
		case ACT_DIAG_PULSE_SCOPE:
		case ACT_DIAG_PULSE_FCROVU:
		case ACT_DIAG_PULSE_CROVU:
		case ACT_DIAG_QRR_PULSE:
		case ACT_DIAG_QRR_DCU_PULSE:
			break;
		default:
			return FALSE;
	}

	LogicState State = LOGIC_GetState();
	if(CONTROL_State == DS_InProcess || CONTROL_State == DS_PowerOn || (State != LS_None && State != LS_Error))
	{
		*UserError = ERR_OPERATION_BLOCKED;
		return TRUE;
	}

	switch(ActionID)
	{
		case ACT_DIAG_READ_REG:
		case ACT_DIAG_WRITE_REG:
		case ACT_DIAG_CALL:
		case ACT_DIAG_READ_EP:
		{
			float Address = DataTable[REG_DIAG_NID];
			float Argument = DataTable[REG_DIAG_IN_1];
			float Value = DataTable[REG_DIAG_IN_2];
			if(!(Address >= 0 && Address <= (CAN_SLAVE_NID_MASK >> CAN_SLAVE_NID_MPY) && Address == (Int16U)Address) ||
					!(Argument >= 0 && Argument <= INT16U_MAX && Argument == (Int16U)Argument) ||
					(ActionID == ACT_DIAG_WRITE_REG && !(Value >= 0 && Value <= INT16U_MAX && Value == (Int16U)Value)))
			{
				*UserError = ERR_OPERATION_BLOCKED;
				break;
			}

			Int16U Node = (Int16U)Address;
			Int16U Index = (Int16U)Argument;
			Int16U Error = ERR_NO_ERROR, Data = 0;
			DataTable[REG_DIAG_OUT_2] = 0;
			if((ActionID == ACT_DIAG_WRITE_REG || ActionID == ACT_DIAG_CALL) && CONTROL_IsSafetyEvent())
			{
				*UserError = ERR_OPERATION_BLOCKED;
				break;
			}

			switch(ActionID)
			{
				case ACT_DIAG_READ_REG:
					Error = Node ? BCCIM_Read16(&MASTER_DEVICE_CAN_Interface, Node, Index, &Data) :
							SCCIM_Read16(&DEVICE_RS232_Master_Interface, NODEID_SCCI_SCOPE, Index, &Data);
					if(!Error)
						DataTable[REG_DIAG_OUT_2] = Data;
					break;

				case ACT_DIAG_WRITE_REG:
					Error = Node ? BCCIM_Write16(&MASTER_DEVICE_CAN_Interface, Node, Index, (Int16U)Value) :
							SCCIM_Write16(&DEVICE_RS232_Master_Interface, NODEID_SCCI_SCOPE, Index, (Int16U)Value);
					break;

				case ACT_DIAG_CALL:
					Error = Node ? BCCIM_Call(&MASTER_DEVICE_CAN_Interface, Node, Index) :
							SCCIM_Call(&DEVICE_RS232_Master_Interface, NODEID_SCCI_SCOPE, Index);
					break;

				case ACT_DIAG_READ_EP:
					if(!Node && Index > 255)
					{
						*UserError = ERR_OPERATION_BLOCKED;
						return TRUE;
					}
					DEVPROFILE_ResetEPReadState();
					CONTROL_Values_Slave_Counter = 0;
					Error = Node ? DIAG_ReadCanArray(Node, Index, &Data) :
							SCCIM_ReadArray16(&DEVICE_RS232_Master_Interface, NODEID_SCCI_SCOPE, Index,
									SCOPE_VALUES_SIZE, CONTROL_Values_Slave, &Data);
					if(!Error)
					{
						CONTROL_Values_Slave_Counter = Data;
						DataTable[REG_DIAG_OUT_2] = Data;
					}
					break;
			}
			DataTable[REG_DIAG_OUT_1] = Error;
			break;
		}

		case ACT_DIAG_FILL_RESULTS:
			DEVPROFILE_ResetEPReadState();
			DEVPROFILE_ResetScopes(0);
			for(Int16U i = 0; i < UNIT_MAX_NUM_OF_PULSES; ++i)
			{
				CONTROL_ValDiag[0][i] = i % 2;
				CONTROL_ValDiag[1][i] = (i + 10) * 10;
				CONTROL_ValDiag[2][i] = i + 20;
				CONTROL_ValDiag[3][i] = i + 30;
				CONTROL_ValDiag[4][i] = i + 40;
				CONTROL_ValDiag[5][i] = i + 50;
				CONTROL_ValDiag[6][i] = i + 60;
				CONTROL_ValDiag[7][i] = i + 70;
				CONTROL_ValDiag[8][i] = 0;
			}
			CONTROL_ValDiag_Counter = UNIT_MAX_NUM_OF_PULSES;
			break;

		case ACT_DIAG_PULSE_SW_DUT:
		{
			Boolean Enable = DataTable[REG_DBG] != 0;
			Int32U Mask = __get_PRIMASK();
			__disable_irq();
			if(Enable && CONTROL_IsSafetyEvent())
				*UserError = ERR_OPERATION_BLOCKED;
			else
				GPIO_SetState(GPIO_DUT_SW, Enable);
			__set_PRIMASK(Mask);
			break;
		}

		case ACT_DIAG_PULSE_DUT:
		case ACT_DIAG_PULSE_DC_SYNC:
		case ACT_DIAG_PULSE_RC_SYNC:
		case ACT_DIAG_PULSE_SCOPE:
		case ACT_DIAG_PULSE_FCROVU:
		case ACT_DIAG_PULSE_CROVU:
		{
			GPIO_PortPinSetting Pin = GPIO_DUT_CTRL;
			float Duration = 1000;
			switch(ActionID)
			{
				case ACT_DIAG_PULSE_DC_SYNC:
					Pin = GPIO_SDC_SYNC;
					Duration = DataTable[REG_DBG];
					break;
				case ACT_DIAG_PULSE_RC_SYNC:
					Pin = GPIO_SRC1_SYNC;
					Duration = DataTable[REG_DBG2];
					break;
				case ACT_DIAG_PULSE_SCOPE:
					Pin = GPIO_SCOPE_SYNC;
					break;
				case ACT_DIAG_PULSE_FCROVU:
					Pin = GPIO_FCROVU_SYNC;
					Duration = 100;
					break;
				case ACT_DIAG_PULSE_CROVU:
					Pin = GPIO_CROVU_SYNC;
					Duration = 100;
					break;
			}

			if(!(Duration >= 0 && Duration <= INT16U_MAX && Duration == (Int16U)Duration) ||
					!DIAG_Pulse(Pin, (Int16U)Duration, ActionID == ACT_DIAG_PULSE_FCROVU))
				*UserError = ERR_OPERATION_BLOCKED;
			break;
		}

		case ACT_DIAG_QRR_PULSE:
		case ACT_DIAG_QRR_DCU_PULSE:
			// Старые значения задержек заданы итерациями пустых циклов TMS.
			*UserError = ERR_OPERATION_BLOCKED;
			break;
	}
	return TRUE;
}
// ----------------------------------------

static Int16U DIAG_ReadCanArray(Int16U Node, Int16U Endpoint, pInt16U Count)
{
	pBCCIM_Interface Master = &MASTER_DEVICE_CAN_Interface;
	pBCCI_IOConfig IO = Master->IOConfig;
	CANMessage Request = {0};
	Request.MsgID.all = (Int32U)Node << CAN_SLAVE_NID_MPY;
	Request.HIGH.WORD.WORD_0 = Endpoint;

	IO->IO_GetMessage(DIAG_CAN_ERROR_RX, NULL);
	IO->IO_GetMessage(DIAG_CAN_ARRAY_RX, NULL);
	Int64U Timeout = CONTROL_TimeCounter + Master->TimeoutValueTicks;

	// Не используем 20 КБ общего буфера BCCIM. Копируем отсчёты в EP12 по мере приёма.
	for(;;)
	{
		IO->IO_SendMessageEx(DIAG_CAN_ARRAY_TX, &Request, TRUE, FALSE);

		CANMessage Reply;
		for(;;)
		{
			if(IO->IO_IsMessageReceived(DIAG_CAN_ERROR_RX, NULL))
			{
				IO->IO_GetMessage(DIAG_CAN_ERROR_RX, &Reply);
				if((Reply.MsgID.all & CAN_SLAVE_NID_MASK) == Request.MsgID.all)
					return Reply.DLC >= 2 ? Reply.HIGH.WORD.WORD_0 : ERR_ILLEGAL_SIZE;
			}
			if(IO->IO_IsMessageReceived(DIAG_CAN_ARRAY_RX, NULL))
				break;
			if(CONTROL_TimeCounter >= Timeout)
				return ERR_TIMEOUT;
			IWDG_Refresh();
		}
		if(CONTROL_TimeCounter >= Timeout)
			return ERR_TIMEOUT;

		IO->IO_GetMessage(DIAG_CAN_ARRAY_RX, &Reply);
		if((Reply.MsgID.all & CAN_SLAVE_NID_MASK) != Request.MsgID.all)
			return ERR_PROTOCOL_MISMATCH;
		if(Reply.DLC == 0)
			return ERR_NO_ERROR;
		if(Reply.DLC > 8 || (Reply.DLC & 1))
			return ERR_ILLEGAL_SIZE;

		const Int16U Values[] = {Reply.HIGH.WORD.WORD_0, Reply.HIGH.WORD.WORD_1,
				Reply.LOW.WORD.WORD_2, Reply.LOW.WORD.WORD_3};
		for(Int16U i = 0; i < Reply.DLC / 2 && *Count < SCOPE_VALUES_SIZE; ++i)
			CONTROL_Values_Slave[(*Count)++] = Values[i];
	}
}
// ----------------------------------------

static Boolean DIAG_Pulse(GPIO_PortPinSetting Pin, Int16U Duration, Boolean SyncCROVU)
{
	Int32U Mask = __get_PRIMASK();
	__disable_irq();
	if(CONTROL_IsSafetyEvent())
	{
		__set_PRIMASK(Mask);
		return FALSE;
	}

	// Для нулевой длительности выход остаётся снятым.
	if(SyncCROVU)
		LL_CROVU_Sync(Duration != 0);
	GPIO_SetState(Pin, Duration != 0);
	__set_PRIMASK(Mask);
	if(Duration)
		DELAY_US(Duration);
	GPIO_SetState(Pin, false);
	if(SyncCROVU)
		LL_CROVU_Sync(false);
	return !CONTROL_IsSafetyEvent();
}
// ----------------------------------------
