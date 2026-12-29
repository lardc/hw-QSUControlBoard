// -----------------------------------------
// SCCI-Master communication interface
// ----------------------------------------

// Header
#include "SCCIMaster.h"
//
// Includes
#include "CRC16.h"
#include "ZwIWDG.h"

// Forward functions
//
static void SCCIM_SendFrame(pSCCIM_Interface Interface, Int16U Node, Int16U Function, Int16U SubFunction, Int16U DataSize);
static Int16U SCCIM_ReceiveFrame(pSCCIM_Interface Interface, Int16U Node, Int16U Function, Int16U SubFunction, Int16U DataSize);

// Functions
//
void SCCIM_Init(pSCCIM_Interface Interface, pSCCI_IOConfig IOConfig, Int32U MessageTimeoutTicks, volatile Int64U *pTimer)
{
	Int16U i;

	for(i = 0; i < xCCI_BUFFER_SIZE; ++i)
		Interface->MessageBuffer[i] = 0;

	// Save parameters
	Interface->IOConfig = IOConfig;
	Interface->TimeoutValueTicks = MessageTimeoutTicks;
	Interface->pTimerCounter = pTimer;
}
// ----------------------------------------

Int16U SCCIM_Write16(pSCCIM_Interface Interface, Int16U NodeID, Int16U Address, Int16U Value)
{
	Int16U i, err = ERR_NO_ERROR;

	for(i = 0; i < SCCI_MASTER_RETRANSMISSION_COUNT; ++i)
	{
		Interface->MessageBuffer[2] = Address;
		Interface->MessageBuffer[3] = Value;

		SCCIM_SendFrame(Interface, NodeID, FUNCTION_WRITE, SFUNC_16, 2);

		if((err = SCCIM_ReceiveFrame(Interface, NodeID, FUNCTION_WRITE, SFUNC_16, 1)) == ERR_NO_ERROR)
			break;
	}

	return err;
}
// ----------------------------------------

Int16U SCCIM_Read16(pSCCIM_Interface Interface, Int16U NodeID, Int16U Address, pInt16U Value)
{
	Int16U i, err = ERR_NO_ERROR;

	for(i = 0; i < SCCI_MASTER_RETRANSMISSION_COUNT; ++i)
	{
		Interface->MessageBuffer[2] = Address;

		SCCIM_SendFrame(Interface, NodeID, FUNCTION_READ, SFUNC_16, 1);
		err = SCCIM_ReceiveFrame(Interface, NodeID, FUNCTION_READ, SFUNC_16, 2);

		if(err == ERR_NO_ERROR)
		{
			*Value = Interface->MessageBuffer[3];
			break;
		}
	}

	return err;
}
// ----------------------------------------

Int16U SCCIM_ReadArray16(pSCCIM_Interface Interface, Int16U NodeID, Int16U Endpoint, Int16U MaxCount, pInt16U Out,
		pInt16U OutCounter)
{
	return SCCIM_ReadArray16Callback(Interface, NodeID, Endpoint, MaxCount, Out, OutCounter, NULL);
}
// ----------------------------------------

Int16U SCCIM_ReadArray16Callback(pSCCIM_Interface Interface, Int16U NodeID, Int16U Endpoint, Int16U MaxCount,
		pInt16U Out, pInt16U OutCounter, Boolean (*Callback)(void))
{
	Int16U result;
	Int16U i = 0, j;
	Int16U dataCount = 1;

	*OutCounter = 0;
	while((i < MaxCount) && (dataCount > 0))
	{
		Interface->MessageBuffer[2] = Endpoint << 8;

		SCCIM_SendFrame(Interface, NodeID, FUNCTION_READ_BLOCK, SFUNC_16, 1);
		result = SCCIM_ReceiveFrame(Interface, NodeID, FUNCTION_READ_BLOCK, SFUNC_16, SCCI_BLOCK_MAX_VAL_16_R + 1);

		if(result != ERR_NO_ERROR)
			return result;

		dataCount = Interface->MessageBuffer[2] & 0x00FF;
		if((Interface->MessageBuffer[2] >> 8) != Endpoint || dataCount > SCCI_BLOCK_MAX_VAL_16_R)
			return ERR_PROTOCOL_MISMATCH;

		if(dataCount > MaxCount - i)
			dataCount = MaxCount - i;

		for(j = 0; j < dataCount; ++j)
			Out[i++] = Interface->MessageBuffer[3 + j];

		if(Callback && !Callback())
			return ERR_BLOCKED;
	}

	*OutCounter = i;
	return ERR_NO_ERROR;
}
// ----------------------------------------

Int16U SCCIM_Call(pSCCIM_Interface Interface, Int16U NodeID, Int16U Action)
{
	Int16U i, err = ERR_NO_ERROR;

	for(i = 0; i < SCCI_MASTER_RETRANSMISSION_COUNT; ++i)
	{
		Interface->MessageBuffer[2] = Action;

		SCCIM_SendFrame(Interface, NodeID, FUNCTION_CALL, SFUNC_NONE, 1);

		if((err = SCCIM_ReceiveFrame(Interface, NodeID, FUNCTION_CALL, SFUNC_NONE, 1)) == ERR_NO_ERROR)
			break;
	}

	return err;
}
// ----------------------------------------

static void SCCIM_SendFrame(pSCCIM_Interface Interface, Int16U Node, Int16U Function, Int16U SubFunction, Int16U DataSize)
{
	// Удалить остаток предыдущего ответа перед отправкой запроса.
	for(Int16U i = Interface->IOConfig->IO_GetBytesToReceive(); i > 0; --i)
		Interface->IOConfig->IO_ReceiveByte();

	Interface->MessageBuffer[0] = (START_BYTE << 8) | Node;
	Interface->MessageBuffer[1] = ((Function << 3) | SubFunction) << 8;
	Interface->MessageBuffer[DataSize + 2] = CRC16_ComputeCRC(Interface->MessageBuffer, DataSize + 2);

	Interface->IOConfig->IO_SendArray16(Interface->MessageBuffer, DataSize + 3);
}
// ----------------------------------------

static Int16U SCCIM_ReceiveFrame(pSCCIM_Interface Interface, Int16U Node, Int16U Function, Int16U SubFunction, Int16U DataSize)
{
	Int64U start = *Interface->pTimerCounter;
	pSCCI_IOConfig io = Interface->IOConfig;
	pInt16U frame = Interface->MessageBuffer;
	Int16U request = frame[2];

	while(*Interface->pTimerCounter - start < Interface->TimeoutValueTicks)
	{
		IWDG_Refresh();
		if(io->IO_GetBytesToReceive() < 4 || io->IO_ReceiveByte() != START_BYTE)
			continue;

		frame[0] = (START_BYTE << 8) | io->IO_ReceiveByte();
		io->IO_ReceiveArray16(frame + 1, 1);
		Int16U code = frame[1] >> 8;
		Int16U func = (code & FUNCTION_CODE_MASK) >> 3;
		if((frame[0] & 0xFF) != Node)
			return ERR_WRONG_NODE_ID;
		if(!(code & RESPONSE_MASK))
			return ERR_PROTOCOL_MISMATCH;
		if(func == FUNCTION_ERROR)
			DataSize = 2;
		else if(func != Function || (code & FUNCTION_SCODE_MASK) != SubFunction)
			return ERR_PROTOCOL_MISMATCH;

		while(io->IO_GetBytesToReceive() < (DataSize + 1) * 2)
		{
			if(*Interface->pTimerCounter - start >= Interface->TimeoutValueTicks)
				return ERR_TIMEOUT;
			IWDG_Refresh();
		}

		io->IO_ReceiveArray16(frame + 2, DataSize + 1);
		if(frame[DataSize + 2] != CRC16_ComputeCRC(frame, DataSize + 2))
			return ERR_CRC;
		if(func == FUNCTION_ERROR)
			return frame[2];
		if(Function != FUNCTION_READ_BLOCK && frame[2] != request)
			return ERR_PROTOCOL_MISMATCH;
		return ERR_NO_ERROR;
	}
	return ERR_TIMEOUT;
}
// ----------------------------------------
