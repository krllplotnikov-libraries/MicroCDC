#include "MicroCDC.h"

//-----Configuration checks-----
#if (MICROCDC_ENDPOINT0_SIZE != 8) && (MICROCDC_ENDPOINT0_SIZE != 16) && (MICROCDC_ENDPOINT0_SIZE != 32) && (MICROCDC_ENDPOINT0_SIZE != 64)
#error "MICROCDC_ENDPOINT0_SIZE must be 8, 16, 32 or 64"
#endif

#if (MICROCDC_DATA_ENDPOINT_SIZE != 8) && (MICROCDC_DATA_ENDPOINT_SIZE != 16) && (MICROCDC_DATA_ENDPOINT_SIZE != 32) && (MICROCDC_DATA_ENDPOINT_SIZE != 64)
#error "MICROCDC_DATA_ENDPOINT_SIZE must be 8, 16, 32 or 64"
#endif

#if (MICROCDC_NOTIFICATION_ENDPOINT_SIZE < 10) || (MICROCDC_NOTIFICATION_ENDPOINT_SIZE > 64)
#error "MICROCDC_NOTIFICATION_ENDPOINT_SIZE must be in range 10..64"
#endif

#if (MICROCDC_NOTIFICATION_INTERVAL_MS < 1) || (MICROCDC_NOTIFICATION_INTERVAL_MS > 255)
#error "MICROCDC_NOTIFICATION_INTERVAL_MS must be in range 1..255"
#endif

#if (MICROCDC_RX_BUFFER_SIZE < MICROCDC_DATA_ENDPOINT_SIZE) || (MICROCDC_RX_BUFFER_SIZE > 32768)
#error "MICROCDC_RX_BUFFER_SIZE must be in range MICROCDC_DATA_ENDPOINT_SIZE..32768"
#endif

#if (MICROCDC_TX_BUFFER_SIZE < 1) || (MICROCDC_TX_BUFFER_SIZE > 32768)
#error "MICROCDC_TX_BUFFER_SIZE must be in range 1..32768"
#endif

#if (MICROCDC_CONTROL_BUFFER_SIZE < 67)
#error "MICROCDC_CONTROL_BUFFER_SIZE must be at least 67 bytes (configuration descriptor)"
#endif

#if (MICROCDC_EVENT_QUEUE_SIZE < 2) || (MICROCDC_EVENT_QUEUE_SIZE > 255)
#error "MICROCDC_EVENT_QUEUE_SIZE must be in range 2..255"
#endif
//-----Configuration checks-----



//-----USB-----
#define MICROCDC_SETUP_TYPE_MASK                  0x60
#define MICROCDC_SETUP_TYPE_STANDARD              0x00
#define MICROCDC_SETUP_TYPE_CLASS                 0x20
#define MICROCDC_SETUP_RECIPIENT_MASK             0x1F
#define MICROCDC_SETUP_RECIPIENT_DEVICE           0x00
#define MICROCDC_SETUP_RECIPIENT_INTERFACE        0x01
#define MICROCDC_SETUP_RECIPIENT_ENDPOINT         0x02

#define MICROCDC_REQUEST_GET_STATUS               0x00
#define MICROCDC_REQUEST_CLEAR_FEATURE            0x01
#define MICROCDC_REQUEST_SET_FEATURE              0x03
#define MICROCDC_REQUEST_SET_ADDRESS              0x05
#define MICROCDC_REQUEST_GET_DESCRIPTOR           0x06
#define MICROCDC_REQUEST_GET_CONFIGURATION        0x08
#define MICROCDC_REQUEST_SET_CONFIGURATION        0x09
#define MICROCDC_REQUEST_GET_INTERFACE            0x0A
#define MICROCDC_REQUEST_SET_INTERFACE            0x0B

#define MICROCDC_REQUEST_SET_LINE_CODING          0x20
#define MICROCDC_REQUEST_GET_LINE_CODING          0x21
#define MICROCDC_REQUEST_SET_CONTROL_LINE_STATE   0x22
#define MICROCDC_REQUEST_SEND_BREAK               0x23

#define MICROCDC_NOTIFICATION_REQUEST_TYPE        0xA1
#define MICROCDC_NOTIFICATION_SERIAL_STATE        0x20
#define MICROCDC_NOTIFICATION_SERIAL_STATE_SIZE   10

#define MICROCDC_FEATURE_ENDPOINT_HALT            0x00

#define MICROCDC_DESCRIPTOR_TYPE_DEVICE           0x01
#define MICROCDC_DESCRIPTOR_TYPE_CONFIGURATION    0x02
#define MICROCDC_DESCRIPTOR_TYPE_STRING           0x03
#define MICROCDC_DESCRIPTOR_TYPE_INTERFACE        0x04
#define MICROCDC_DESCRIPTOR_TYPE_ENDPOINT         0x05
#define MICROCDC_DESCRIPTOR_TYPE_CS_INTERFACE     0x24

#define MICROCDC_DESCRIPTOR_SUBTYPE_HEADER        0x00
#define MICROCDC_DESCRIPTOR_SUBTYPE_CALL          0x01
#define MICROCDC_DESCRIPTOR_SUBTYPE_ACM           0x02
#define MICROCDC_DESCRIPTOR_SUBTYPE_UNION         0x06

#define MICROCDC_DEVICE_DESCRIPTOR_SIZE           18
#define MICROCDC_CONFIGURATION_HEADER_SIZE        9
#define MICROCDC_INTERFACE_DESCRIPTOR_SIZE        9
#define MICROCDC_ENDPOINT_DESCRIPTOR_SIZE         7
#define MICROCDC_HEADER_DESCRIPTOR_SIZE           5
#define MICROCDC_CALL_DESCRIPTOR_SIZE             5
#define MICROCDC_ACM_DESCRIPTOR_SIZE              4
#define MICROCDC_UNION_DESCRIPTOR_SIZE            5

#define MICROCDC_USB_VERSION_BCD                  0x0200
#define MICROCDC_CDC_VERSION_BCD                  0x0110
#define MICROCDC_LANGUAGE_ID_ENGLISH_US           0x0409
#define MICROCDC_CLASS_COMMUNICATION              0x02
#define MICROCDC_CLASS_DATA                       0x0A
#define MICROCDC_SUBCLASS_ACM                     0x02
#define MICROCDC_PROTOCOL_NONE                    0x00
#define MICROCDC_ACM_CAPABILITIES                 0x06
#define MICROCDC_INTERFACE_COMMUNICATION          0
#define MICROCDC_INTERFACE_DATA                   1
#define MICROCDC_INTERFACE_COUNT                  2
#define MICROCDC_CONFIGURATION_VALUE              1
#define MICROCDC_CONFIGURATION_ATTRIBUTES         0x80
#define MICROCDC_CONFIGURATION_SELF_POWERED       0x40
#define MICROCDC_STATUS_SELF_POWERED              0x01
#define MICROCDC_STATUS_ENDPOINT_HALT             0x01
#define MICROCDC_MAX_POWER_MA                     500
#define MICROCDC_ADDRESS_MAX                      127

#define MICROCDC_STRING_INDEX_LANGUAGE            0
#define MICROCDC_STRING_INDEX_MANUFACTURER        1
#define MICROCDC_STRING_INDEX_PRODUCT             2
#define MICROCDC_STRING_INDEX_SERIAL_NUMBER       3
#define MICROCDC_STRING_LENGTH_MAX                126

#define MICROCDC_ENDPOINT_NUMBER_MASK             0x0F
#define MICROCDC_ENDPOINT0_OUT                    0x00
#define MICROCDC_ENDPOINT0_IN                     0x80
#define MICROCDC_ENDPOINT_NOTIFICATION_NUMBER     (MICROCDC_ENDPOINT_NOTIFICATION & MICROCDC_ENDPOINT_NUMBER_MASK)
#define MICROCDC_ENDPOINT_DATA_NUMBER             (MICROCDC_ENDPOINT_DATA_IN & MICROCDC_ENDPOINT_NUMBER_MASK)

#define MICROCDC_LINE_CODING_SIZE                 7
#define MICROCDC_DEFAULT_BAUD_RATE                115200
#define MICROCDC_DEFAULT_DATA_BITS                8
//-----USB-----

static void               processHardwareEvents(MicroCDC_st* _microCdc);
static void               processHardwareEvent(MicroCDC_st* _microCdc, const MicroCDC_HardwareEventEntry_st* _entry);
static void               processReset(MicroCDC_st* _microCdc);
static void               processSetup(MicroCDC_st* _microCdc, const uint8_t* _setup);
static void               processControlIn(MicroCDC_st* _microCdc);
static void               processControlOut(MicroCDC_st* _microCdc);
static void               processDataIn(MicroCDC_st* _microCdc, uint8_t _endpointNumber);
static void               processDataOut(MicroCDC_st* _microCdc, uint8_t _endpointNumber);
static void               processSuspend(MicroCDC_st* _microCdc);
static void               processResume(MicroCDC_st* _microCdc);
static void               processEventDrop(MicroCDC_st* _microCdc);

static bool               standardDeviceRequest(MicroCDC_st* _microCdc);
static bool               standardInterfaceRequest(MicroCDC_st* _microCdc);
static bool               standardEndpointRequest(MicroCDC_st* _microCdc);
static bool               classInterfaceRequest(MicroCDC_st* _microCdc);
static bool               getDescriptorRequest(MicroCDC_st* _microCdc);
static bool               setConfigurationRequest(MicroCDC_st* _microCdc);
static bool               completeControlOut(MicroCDC_st* _microCdc);

static void               controlSendData(MicroCDC_st* _microCdc, const uint8_t* _data, uint16_t _size);
static void               controlSendNextPacket(MicroCDC_st* _microCdc);
static void               controlReceiveData(MicroCDC_st* _microCdc);
static void               controlReceiveNextPacket(MicroCDC_st* _microCdc);
static void               controlSendStatus(MicroCDC_st* _microCdc);
static void               controlReceiveStatus(MicroCDC_st* _microCdc);
static void               controlStall(MicroCDC_st* _microCdc);

static void               storeRxPacket(MicroCDC_st* _microCdc);
static void               armRx(MicroCDC_st* _microCdc);
static void               startTx(MicroCDC_st* _microCdc);

static bool               openDataEndpoints(MicroCDC_st* _microCdc);
static void               closeDataEndpoints(MicroCDC_st* _microCdc);
static void               resetData(MicroCDC_st* _microCdc);
static void               resetControl(MicroCDC_st* _microCdc);
static void               resetLineCoding(MicroCDC_st* _microCdc);
static bool*              getEndpointHalted(MicroCDC_st* _microCdc, uint8_t _endpointAddress);

static uint16_t           buildDeviceDescriptor(MicroCDC_st* _microCdc, uint8_t* _buffer);
static uint16_t           buildConfigurationDescriptor(MicroCDC_st* _microCdc, uint8_t* _buffer);
static uint16_t           buildInterfaceDescriptor(uint8_t* _buffer, uint8_t _number, uint8_t _endpointCount, uint8_t _class, uint8_t _subclass);
static uint16_t           buildEndpointDescriptor(uint8_t* _buffer, uint8_t _endpointAddress, MicroCDC_EndpointType_et _type, uint16_t _maxPacketSize, uint8_t _interval);
static uint16_t           buildStringDescriptor(const char* _string, uint8_t* _buffer, uint16_t _bufferSize);
static const char*        getString(MicroCDC_st* _microCdc, uint8_t _index);
static MicroCDC_Result_et validateConfig(const MicroCDC_Config_st* _config);
static bool               parseLineCoding(const uint8_t* _buffer, MicroCDC_LineCoding_st* _lineCoding);
static void               writeLineCoding(const MicroCDC_LineCoding_st* _lineCoding, uint8_t* _buffer);

static void               ringReset(MicroCDC_RingBuffer_st* _ring);
static uint16_t           ringWrite(MicroCDC_RingBuffer_st* _ring, uint8_t* _storage, uint16_t _capacity, const uint8_t* _data, uint16_t _size);
static uint16_t           ringPeek(const MicroCDC_RingBuffer_st* _ring, const uint8_t* _storage, uint16_t _capacity, uint8_t* _data, uint16_t _size);
static void               ringDrop(MicroCDC_RingBuffer_st* _ring, uint16_t _capacity, uint16_t _size);

static void               pushHardwareEvent(MicroCDC_st* _microCdc, MicroCDC_HardwareEvent_et _type, uint8_t _endpointNumber, const uint8_t* _setup);
static void               checkHardwareResult(MicroCDC_st* _microCdc, MicroCDC_Result_et _result);
static void               sendEvent(MicroCDC_st* _microCdc, MicroCDC_Event_et _event);
static void               sendError(MicroCDC_st* _microCdc, MicroCDC_Result_et _result);
static void               writeUint16(uint8_t* _buffer, uint16_t _value);
static uint16_t           readUint16(const uint8_t* _buffer);
static uint16_t           minUint16(uint16_t _a, uint16_t _b);

void MicroCDC_Init(MicroCDC_st* _microCdc, MicroCDC_Descriptor_st* _descriptor){
	_microCdc->descriptor = *_descriptor;

	_microCdc->config                = NULL;
	_microCdc->state                 = MICROCDC_STATE_STOPPED;
	_microCdc->suspended             = false;
	_microCdc->eventQueueHead        = 0;
	_microCdc->eventQueueTail        = 0;
	_microCdc->eventDropCount        = 0;
	_microCdc->eventDropCountHandled = 0;

	for(uint16_t i = 0; i < MICROCDC_CONTROL_BUFFER_SIZE; i++){
		_microCdc->controlBuffer[i] = 0;
	}

	for(uint16_t i = 0; i < MICROCDC_RX_BUFFER_SIZE; i++){
		_microCdc->rxBuffer[i] = 0;
	}

	for(uint16_t i = 0; i < MICROCDC_TX_BUFFER_SIZE; i++){
		_microCdc->txBuffer[i] = 0;
	}

	for(uint16_t i = 0; i < MICROCDC_DATA_ENDPOINT_SIZE; i++){
		_microCdc->rxPacket[i] = 0;
		_microCdc->txPacket[i] = 0;
	}

	for(uint16_t i = 0; i < MICROCDC_NOTIFICATION_ENDPOINT_SIZE; i++){
		_microCdc->notificationPacket[i] = 0;
	}

	for(uint8_t i = 0; i < MICROCDC_EVENT_QUEUE_SIZE; i++){
		_microCdc->eventQueue[i].type           = MICROCDC_HARDWARE_EVENT_RESET;
		_microCdc->eventQueue[i].endpointNumber = 0;
		for(uint8_t j = 0; j < MICROCDC_SETUP_PACKET_SIZE; j++){
			_microCdc->eventQueue[i].setup[j] = 0;
		}
	}

	resetControl(_microCdc);
	resetData(_microCdc);
	resetLineCoding(_microCdc);
}

void MicroCDC_Run(MicroCDC_st* _microCdc){
	processHardwareEvents(_microCdc);
	storeRxPacket(_microCdc);
	startTx(_microCdc);
	processEventDrop(_microCdc);
}

MicroCDC_Result_et MicroCDC_Start(MicroCDC_st* _microCdc, const MicroCDC_Config_st* _config){
	if(_microCdc->state != MICROCDC_STATE_STOPPED){
		return MICROCDC_RESULT_BUSY;
	}

	MicroCDC_Result_et result = validateConfig(_config);
	if(result != MICROCDC_RESULT_OK){
		return result;
	}

	_microCdc->config         = _config;
	_microCdc->suspended      = false;
	_microCdc->eventQueueTail = _microCdc->eventQueueHead;
	resetControl(_microCdc);
	resetData(_microCdc);
	resetLineCoding(_microCdc);

	result = _microCdc->descriptor.setConnection(_microCdc, true);
	if(result != MICROCDC_RESULT_OK){
		_microCdc->config = NULL;
		return result;
	}

	_microCdc->state = MICROCDC_STATE_POWERED;

	return MICROCDC_RESULT_OK;
}

void MicroCDC_Stop(MicroCDC_st* _microCdc){
	if(_microCdc->state == MICROCDC_STATE_STOPPED){
		return;
	}

	bool wasConfigured = (_microCdc->state == MICROCDC_STATE_CONFIGURED);

	(void)_microCdc->descriptor.setConnection(_microCdc, false);
	if(wasConfigured){
		closeDataEndpoints(_microCdc);
	}
	_microCdc->descriptor.closeEndpoint(_microCdc, MICROCDC_ENDPOINT0_OUT);
	_microCdc->descriptor.closeEndpoint(_microCdc, MICROCDC_ENDPOINT0_IN);

	_microCdc->eventQueueTail = _microCdc->eventQueueHead;
	_microCdc->config         = NULL;
	_microCdc->suspended      = false;
	resetControl(_microCdc);
	resetData(_microCdc);

	_microCdc->state = MICROCDC_STATE_STOPPED;

	if(wasConfigured){
		sendEvent(_microCdc, MICROCDC_EVENT_UNCONFIGURED);
	}
}

void MicroCDC_SetEventCallback(MicroCDC_st* _microCdc, MicroCDC_EventCallback _callback, void* _context){
	_microCdc->descriptor.eventCallback = _callback;
	_microCdc->descriptor.context       = _context;
}

void MicroCDC_SetErrorCallback(MicroCDC_st* _microCdc, MicroCDC_ErrorCallback _callback, void* _context){
	_microCdc->descriptor.errorCallback = _callback;
	_microCdc->descriptor.context       = _context;
}

bool MicroCDC_IsConfigured(MicroCDC_st* _microCdc){
	return _microCdc->state == MICROCDC_STATE_CONFIGURED;
}

bool MicroCDC_IsSuspended(MicroCDC_st* _microCdc){
	return _microCdc->suspended;
}

bool MicroCDC_IsConnected(MicroCDC_st* _microCdc){
	if((_microCdc->state != MICROCDC_STATE_CONFIGURED) || _microCdc->suspended){
		return false;
	}

	return (_microCdc->controlLineState & MICROCDC_CONTROL_LINE_DTR) != 0;
}

MicroCDC_LineCoding_st MicroCDC_GetLineCoding(MicroCDC_st* _microCdc){
	return _microCdc->lineCoding;
}

uint8_t MicroCDC_GetControlLineState(MicroCDC_st* _microCdc){
	return _microCdc->controlLineState;
}

uint16_t MicroCDC_GetBreakDuration(MicroCDC_st* _microCdc){
	return _microCdc->breakDurationMs;
}

MicroCDC_Result_et MicroCDC_Write(MicroCDC_st* _microCdc, const uint8_t* _data, uint16_t _size, uint16_t* _written){
	if(_written != NULL){
		*_written = 0;
	}

	if((_data == NULL) && (_size != 0)){
		return MICROCDC_RESULT_ERROR_INVALID_ARGUMENT;
	}

	if(_microCdc->state != MICROCDC_STATE_CONFIGURED){
		return MICROCDC_RESULT_ERROR_NOT_READY;
	}

	if(_size == 0){
		return MICROCDC_RESULT_OK;
	}

	uint16_t written = ringWrite(&_microCdc->tx, _microCdc->txBuffer, MICROCDC_TX_BUFFER_SIZE, _data, _size);
	if(written == 0){
		return MICROCDC_RESULT_BUSY;
	}

	if(_written != NULL){
		*_written = written;
	}

	startTx(_microCdc);

	return MICROCDC_RESULT_OK;
}

MicroCDC_Result_et MicroCDC_WriteString(MicroCDC_st* _microCdc, const char* _string, uint16_t* _written){
	uint16_t length = 0;

	if(_string == NULL){
		if(_written != NULL){
			*_written = 0;
		}
		return MICROCDC_RESULT_ERROR_INVALID_ARGUMENT;
	}

	while((_string[length] != '\0') && (length < UINT16_MAX)){
		length++;
	}

	return MicroCDC_Write(_microCdc, (const uint8_t*)_string, length, _written);
}

MicroCDC_Result_et MicroCDC_Read(MicroCDC_st* _microCdc, uint8_t* _buffer, uint16_t _size, uint16_t* _read){
	if(_read != NULL){
		*_read = 0;
	}

	if((_buffer == NULL) && (_size != 0)){
		return MICROCDC_RESULT_ERROR_INVALID_ARGUMENT;
	}

	uint16_t read = ringPeek(&_microCdc->rx, _microCdc->rxBuffer, MICROCDC_RX_BUFFER_SIZE, _buffer, _size);
	ringDrop(&_microCdc->rx, MICROCDC_RX_BUFFER_SIZE, read);

	if(_read != NULL){
		*_read = read;
	}

	return MICROCDC_RESULT_OK;
}

uint16_t MicroCDC_GetRxCount(MicroCDC_st* _microCdc){
	return _microCdc->rx.count;
}

uint16_t MicroCDC_GetTxFree(MicroCDC_st* _microCdc){
	return (uint16_t)(MICROCDC_TX_BUFFER_SIZE - _microCdc->tx.count);
}

bool MicroCDC_IsTxEmpty(MicroCDC_st* _microCdc){
	return (_microCdc->tx.count == 0) && !_microCdc->txBusy;
}

void MicroCDC_ClearRx(MicroCDC_st* _microCdc){
	ringReset(&_microCdc->rx);
}

void MicroCDC_ClearTx(MicroCDC_st* _microCdc){
	ringReset(&_microCdc->tx);
}

MicroCDC_Result_et MicroCDC_SendSerialState(MicroCDC_st* _microCdc, uint16_t _serialState){
	if((_microCdc->state != MICROCDC_STATE_CONFIGURED) || _microCdc->suspended){
		return MICROCDC_RESULT_ERROR_NOT_READY;
	}

	if(_microCdc->notificationBusy || _microCdc->notificationHalted){
		return MICROCDC_RESULT_BUSY;
	}

	uint8_t* packet = _microCdc->notificationPacket;

	packet[0] = MICROCDC_NOTIFICATION_REQUEST_TYPE;
	packet[1] = MICROCDC_NOTIFICATION_SERIAL_STATE;
	writeUint16(&packet[2], 0);
	writeUint16(&packet[4], MICROCDC_INTERFACE_COMMUNICATION);
	writeUint16(&packet[6], 2);
	writeUint16(&packet[8], _serialState);

	MicroCDC_Result_et result = _microCdc->descriptor.transmit(_microCdc, MICROCDC_ENDPOINT_NOTIFICATION, packet, MICROCDC_NOTIFICATION_SERIAL_STATE_SIZE);
	if(result != MICROCDC_RESULT_OK){
		return result;
	}

	_microCdc->notificationBusy = true;

	return MICROCDC_RESULT_OK;
}

void MicroCDC_ResetFromISR(MicroCDC_st* _microCdc){
	pushHardwareEvent(_microCdc, MICROCDC_HARDWARE_EVENT_RESET, 0, NULL);
}

void MicroCDC_SetupFromISR(MicroCDC_st* _microCdc, const uint8_t* _setup){
	pushHardwareEvent(_microCdc, MICROCDC_HARDWARE_EVENT_SETUP, 0, _setup);
}

void MicroCDC_DataInFromISR(MicroCDC_st* _microCdc, uint8_t _endpointNumber){
	pushHardwareEvent(_microCdc, MICROCDC_HARDWARE_EVENT_DATA_IN, _endpointNumber, NULL);
}

void MicroCDC_DataOutFromISR(MicroCDC_st* _microCdc, uint8_t _endpointNumber){
	pushHardwareEvent(_microCdc, MICROCDC_HARDWARE_EVENT_DATA_OUT, _endpointNumber, NULL);
}

void MicroCDC_SuspendFromISR(MicroCDC_st* _microCdc){
	pushHardwareEvent(_microCdc, MICROCDC_HARDWARE_EVENT_SUSPEND, 0, NULL);
}

void MicroCDC_ResumeFromISR(MicroCDC_st* _microCdc){
	pushHardwareEvent(_microCdc, MICROCDC_HARDWARE_EVENT_RESUME, 0, NULL);
}

//-----Hardware events-----
static void processHardwareEvents(MicroCDC_st* _microCdc){
	while(_microCdc->eventQueueTail != _microCdc->eventQueueHead){
		uint8_t                        tail = _microCdc->eventQueueTail;
		MicroCDC_HardwareEventEntry_st entry;

		entry.type           = _microCdc->eventQueue[tail].type;
		entry.endpointNumber = _microCdc->eventQueue[tail].endpointNumber;
		for(uint8_t i = 0; i < MICROCDC_SETUP_PACKET_SIZE; i++){
			entry.setup[i] = _microCdc->eventQueue[tail].setup[i];
		}

		_microCdc->eventQueueTail = (uint8_t)((tail + 1) % MICROCDC_EVENT_QUEUE_SIZE);

		if(_microCdc->state != MICROCDC_STATE_STOPPED){
			processHardwareEvent(_microCdc, &entry);
		}
	}
}

static void processHardwareEvent(MicroCDC_st* _microCdc, const MicroCDC_HardwareEventEntry_st* _entry){
	switch(_entry->type){
	case MICROCDC_HARDWARE_EVENT_RESET:{
		processReset(_microCdc);
		break;
	}

	case MICROCDC_HARDWARE_EVENT_SETUP:{
		processSetup(_microCdc, _entry->setup);
		break;
	}

	case MICROCDC_HARDWARE_EVENT_DATA_IN:{
		if(_entry->endpointNumber == 0){
			processControlIn(_microCdc);
		}
		else{
			processDataIn(_microCdc, _entry->endpointNumber);
		}
		break;
	}

	case MICROCDC_HARDWARE_EVENT_DATA_OUT:{
		if(_entry->endpointNumber == 0){
			processControlOut(_microCdc);
		}
		else{
			processDataOut(_microCdc, _entry->endpointNumber);
		}
		break;
	}

	case MICROCDC_HARDWARE_EVENT_SUSPEND:{
		processSuspend(_microCdc);
		break;
	}

	case MICROCDC_HARDWARE_EVENT_RESUME:{
		processResume(_microCdc);
		break;
	}

	default: break;
	}
}

static void processReset(MicroCDC_st* _microCdc){
	bool wasConfigured = (_microCdc->state == MICROCDC_STATE_CONFIGURED);

	if(wasConfigured){
		closeDataEndpoints(_microCdc);
	}
	resetControl(_microCdc);
	resetData(_microCdc);
	_microCdc->suspended = false;

	checkHardwareResult(_microCdc, _microCdc->descriptor.openEndpoint(_microCdc, MICROCDC_ENDPOINT0_OUT, MICROCDC_ENDPOINT_TYPE_CONTROL, MICROCDC_ENDPOINT0_SIZE));
	checkHardwareResult(_microCdc, _microCdc->descriptor.openEndpoint(_microCdc, MICROCDC_ENDPOINT0_IN, MICROCDC_ENDPOINT_TYPE_CONTROL, MICROCDC_ENDPOINT0_SIZE));

	_microCdc->state = MICROCDC_STATE_DEFAULT;

	if(wasConfigured){
		sendEvent(_microCdc, MICROCDC_EVENT_UNCONFIGURED);
	}
	sendEvent(_microCdc, MICROCDC_EVENT_RESET);
}

static void processSetup(MicroCDC_st* _microCdc, const uint8_t* _setup){
	MicroCDC_SetupPacket_st* setup   = &_microCdc->control.setup;
	bool                     handled = false;

	resetControl(_microCdc);
	setup->requestType = _setup[0];
	setup->request     = _setup[1];
	setup->value       = readUint16(&_setup[2]);
	setup->index       = readUint16(&_setup[4]);
	setup->length      = readUint16(&_setup[6]);

	uint8_t type      = setup->requestType & MICROCDC_SETUP_TYPE_MASK;
	uint8_t recipient = setup->requestType & MICROCDC_SETUP_RECIPIENT_MASK;

	if(type == MICROCDC_SETUP_TYPE_STANDARD){
		switch(recipient){
		case MICROCDC_SETUP_RECIPIENT_DEVICE:{
			handled = standardDeviceRequest(_microCdc);
			break;
		}

		case MICROCDC_SETUP_RECIPIENT_INTERFACE:{
			handled = standardInterfaceRequest(_microCdc);
			break;
		}

		case MICROCDC_SETUP_RECIPIENT_ENDPOINT:{
			handled = standardEndpointRequest(_microCdc);
			break;
		}

		default: break;
		}
	}
	else if((type == MICROCDC_SETUP_TYPE_CLASS) && (recipient == MICROCDC_SETUP_RECIPIENT_INTERFACE)){
		handled = classInterfaceRequest(_microCdc);
	}

	if(!handled){
		controlStall(_microCdc);
	}
}

static void processControlIn(MicroCDC_st* _microCdc){
	MicroCDC_Control_st* control = &_microCdc->control;

	switch(control->stage){
	case MICROCDC_CONTROL_STAGE_DATA_IN:{
		if((control->remaining > 0) || control->zeroLengthPacket){
			controlSendNextPacket(_microCdc);
		}
		else{
			controlReceiveStatus(_microCdc);
		}
		break;
	}

	case MICROCDC_CONTROL_STAGE_STATUS_IN:{
		control->stage = MICROCDC_CONTROL_STAGE_IDLE;
		break;
	}

	default: break;
	}
}

static void processControlOut(MicroCDC_st* _microCdc){
	MicroCDC_Control_st* control = &_microCdc->control;

	switch(control->stage){
	case MICROCDC_CONTROL_STAGE_DATA_OUT:{
		uint16_t size = minUint16(_microCdc->descriptor.getReceivedSize(_microCdc, MICROCDC_ENDPOINT0_OUT), control->remaining);

		control->transferred = (uint16_t)(control->transferred + size);
		control->remaining   = (uint16_t)(control->remaining - size);

		if((control->remaining > 0) && (size == MICROCDC_ENDPOINT0_SIZE)){
			controlReceiveNextPacket(_microCdc);
		}
		else if(completeControlOut(_microCdc)){
			controlSendStatus(_microCdc);
		}
		else{
			controlStall(_microCdc);
		}
		break;
	}

	case MICROCDC_CONTROL_STAGE_STATUS_OUT:{
		control->stage = MICROCDC_CONTROL_STAGE_IDLE;
		break;
	}

	default: break;
	}
}

static void processDataIn(MicroCDC_st* _microCdc, uint8_t _endpointNumber){
	if(_microCdc->state != MICROCDC_STATE_CONFIGURED){
		return;
	}

	switch(_endpointNumber){
	case MICROCDC_ENDPOINT_NOTIFICATION_NUMBER:{
		_microCdc->notificationBusy = false;
		break;
	}

	case MICROCDC_ENDPOINT_DATA_NUMBER:{
		if(!_microCdc->txBusy){
			break;
		}

		_microCdc->txBusy = false;
		startTx(_microCdc);

		if(!_microCdc->txBusy){
			sendEvent(_microCdc, MICROCDC_EVENT_DATA_SENT);
		}
		break;
	}

	default: break;
	}
}

static void processDataOut(MicroCDC_st* _microCdc, uint8_t _endpointNumber){
	if((_microCdc->state != MICROCDC_STATE_CONFIGURED) || (_endpointNumber != MICROCDC_ENDPOINT_DATA_NUMBER) || !_microCdc->rxArmed){
		return;
	}

	_microCdc->rxArmed      = false;
	_microCdc->rxPacketSize = minUint16(_microCdc->descriptor.getReceivedSize(_microCdc, MICROCDC_ENDPOINT_DATA_OUT), MICROCDC_DATA_ENDPOINT_SIZE);
	_microCdc->rxPending    = true;

	storeRxPacket(_microCdc);
}

static void processSuspend(MicroCDC_st* _microCdc){
	if(_microCdc->suspended){
		return;
	}

	_microCdc->suspended = true;

	sendEvent(_microCdc, MICROCDC_EVENT_SUSPEND);
}

static void processResume(MicroCDC_st* _microCdc){
	if(!_microCdc->suspended){
		return;
	}

	_microCdc->suspended = false;

	sendEvent(_microCdc, MICROCDC_EVENT_RESUME);
}

static void processEventDrop(MicroCDC_st* _microCdc){
	uint8_t eventDropCount = _microCdc->eventDropCount;

	if(eventDropCount == _microCdc->eventDropCountHandled){
		return;
	}

	_microCdc->eventDropCountHandled = eventDropCount;

	sendError(_microCdc, MICROCDC_RESULT_ERROR_OVERFLOW);
}
//-----Hardware events-----



//-----Requests-----
static bool standardDeviceRequest(MicroCDC_st* _microCdc){
	MicroCDC_SetupPacket_st* setup   = &_microCdc->control.setup;
	uint8_t*                 buffer  = _microCdc->controlBuffer;
	bool                     handled = false;

	switch(setup->request){
	case MICROCDC_REQUEST_GET_STATUS:{
		buffer[0] = _microCdc->config->selfPowered ? MICROCDC_STATUS_SELF_POWERED : 0;
		buffer[1] = 0;
		controlSendData(_microCdc, buffer, 2);
		handled = true;
		break;
	}

	case MICROCDC_REQUEST_SET_ADDRESS:{
		if(setup->value <= MICROCDC_ADDRESS_MAX){
			uint8_t address = (uint8_t)setup->value;

			_microCdc->descriptor.setAddress(_microCdc, address);
			controlSendStatus(_microCdc);
			handled = true;

			_microCdc->state = (address != 0) ? MICROCDC_STATE_ADDRESSED : MICROCDC_STATE_DEFAULT;
		}
		break;
	}

	case MICROCDC_REQUEST_GET_DESCRIPTOR:{
		handled = getDescriptorRequest(_microCdc);
		break;
	}

	case MICROCDC_REQUEST_GET_CONFIGURATION:{
		buffer[0] = (_microCdc->state == MICROCDC_STATE_CONFIGURED) ? MICROCDC_CONFIGURATION_VALUE : 0;
		controlSendData(_microCdc, buffer, 1);
		handled = true;
		break;
	}

	case MICROCDC_REQUEST_SET_CONFIGURATION:{
		handled = setConfigurationRequest(_microCdc);
		break;
	}

	default: break;
	}

	return handled;
}

static bool standardInterfaceRequest(MicroCDC_st* _microCdc){
	MicroCDC_SetupPacket_st* setup     = &_microCdc->control.setup;
	uint8_t*                 buffer    = _microCdc->controlBuffer;
	uint8_t                  interface = (uint8_t)(setup->index & 0xFF);
	bool                     handled   = false;

	if((_microCdc->state != MICROCDC_STATE_CONFIGURED) || (interface >= MICROCDC_INTERFACE_COUNT)){
		return false;
	}

	switch(setup->request){
	case MICROCDC_REQUEST_GET_STATUS:{
		buffer[0] = 0;
		buffer[1] = 0;
		controlSendData(_microCdc, buffer, 2);
		handled = true;
		break;
	}

	case MICROCDC_REQUEST_GET_INTERFACE:{
		buffer[0] = 0;
		controlSendData(_microCdc, buffer, 1);
		handled = true;
		break;
	}

	case MICROCDC_REQUEST_SET_INTERFACE:{
		if(setup->value == 0){
			controlSendStatus(_microCdc);
			handled = true;
		}
		break;
	}

	default: break;
	}

	return handled;
}

static bool standardEndpointRequest(MicroCDC_st* _microCdc){
	MicroCDC_SetupPacket_st* setup           = &_microCdc->control.setup;
	uint8_t*                 buffer          = _microCdc->controlBuffer;
	uint8_t                  endpointAddress = (uint8_t)(setup->index & 0xFF);
	bool                     handled         = false;

	if((endpointAddress & MICROCDC_ENDPOINT_NUMBER_MASK) == 0){
		switch(setup->request){
		case MICROCDC_REQUEST_GET_STATUS:{
			buffer[0] = 0;
			buffer[1] = 0;
			controlSendData(_microCdc, buffer, 2);
			handled = true;
			break;
		}

		case MICROCDC_REQUEST_CLEAR_FEATURE:
		case MICROCDC_REQUEST_SET_FEATURE:{
			if(setup->value == MICROCDC_FEATURE_ENDPOINT_HALT){
				controlSendStatus(_microCdc);
				handled = true;
			}
			break;
		}

		default: break;
		}

		return handled;
	}

	if(_microCdc->state != MICROCDC_STATE_CONFIGURED){
		return false;
	}

	bool* halted = getEndpointHalted(_microCdc, endpointAddress);
	if(halted == NULL){
		return false;
	}

	switch(setup->request){
	case MICROCDC_REQUEST_GET_STATUS:{
		buffer[0] = *halted ? MICROCDC_STATUS_ENDPOINT_HALT : 0;
		buffer[1] = 0;
		controlSendData(_microCdc, buffer, 2);
		handled = true;
		break;
	}

	case MICROCDC_REQUEST_CLEAR_FEATURE:{
		if(setup->value != MICROCDC_FEATURE_ENDPOINT_HALT){
			break;
		}

		_microCdc->descriptor.setStall(_microCdc, endpointAddress, false);
		*halted = false;

		switch(endpointAddress){
		case MICROCDC_ENDPOINT_NOTIFICATION:{
			_microCdc->notificationBusy = false;
			break;
		}

		case MICROCDC_ENDPOINT_DATA_IN:{
			_microCdc->txBusy       = false;
			_microCdc->txPacketSize = 0;
			startTx(_microCdc);
			break;
		}

		case MICROCDC_ENDPOINT_DATA_OUT:{
			_microCdc->rxArmed = false;
			armRx(_microCdc);
			break;
		}

		default: break;
		}

		controlSendStatus(_microCdc);
		handled = true;
		break;
	}

	case MICROCDC_REQUEST_SET_FEATURE:{
		if(setup->value != MICROCDC_FEATURE_ENDPOINT_HALT){
			break;
		}

		_microCdc->descriptor.setStall(_microCdc, endpointAddress, true);
		*halted = true;
		controlSendStatus(_microCdc);
		handled = true;
		break;
	}

	default: break;
	}

	return handled;
}

static bool classInterfaceRequest(MicroCDC_st* _microCdc){
	MicroCDC_SetupPacket_st* setup     = &_microCdc->control.setup;
	uint8_t*                 buffer    = _microCdc->controlBuffer;
	uint8_t                  interface = (uint8_t)(setup->index & 0xFF);
	bool                     handled   = false;

	if(interface != MICROCDC_INTERFACE_COMMUNICATION){
		return false;
	}

	switch(setup->request){
	case MICROCDC_REQUEST_SET_LINE_CODING:{
		if(setup->length == MICROCDC_LINE_CODING_SIZE){
			controlReceiveData(_microCdc);
			handled = true;
		}
		break;
	}

	case MICROCDC_REQUEST_GET_LINE_CODING:{
		writeLineCoding(&_microCdc->lineCoding, buffer);
		controlSendData(_microCdc, buffer, MICROCDC_LINE_CODING_SIZE);
		handled = true;
		break;
	}

	case MICROCDC_REQUEST_SET_CONTROL_LINE_STATE:{
		uint8_t controlLineState = (uint8_t)(setup->value & (MICROCDC_CONTROL_LINE_DTR | MICROCDC_CONTROL_LINE_RTS));
		bool    changed          = (controlLineState != _microCdc->controlLineState);

		_microCdc->controlLineState = controlLineState;
		controlSendStatus(_microCdc);
		handled = true;

		if(changed){
			sendEvent(_microCdc, MICROCDC_EVENT_CONTROL_LINE_STATE_CHANGED);
		}
		break;
	}

	case MICROCDC_REQUEST_SEND_BREAK:{
		_microCdc->breakDurationMs = setup->value;
		controlSendStatus(_microCdc);
		handled = true;

		sendEvent(_microCdc, MICROCDC_EVENT_BREAK);
		break;
	}

	default: break;
	}

	return handled;
}

static bool getDescriptorRequest(MicroCDC_st* _microCdc){
	MicroCDC_SetupPacket_st* setup   = &_microCdc->control.setup;
	uint8_t*                 buffer  = _microCdc->controlBuffer;
	uint8_t                  type    = (uint8_t)(setup->value >> 8);
	uint8_t                  index   = (uint8_t)(setup->value & 0xFF);
	bool                     handled = false;

	switch(type){
	case MICROCDC_DESCRIPTOR_TYPE_DEVICE:{
		controlSendData(_microCdc, buffer, buildDeviceDescriptor(_microCdc, buffer));
		handled = true;
		break;
	}

	case MICROCDC_DESCRIPTOR_TYPE_CONFIGURATION:{
		controlSendData(_microCdc, buffer, buildConfigurationDescriptor(_microCdc, buffer));
		handled = true;
		break;
	}

	case MICROCDC_DESCRIPTOR_TYPE_STRING:{
		if(index == MICROCDC_STRING_INDEX_LANGUAGE){
			buffer[0] = 4;
			buffer[1] = MICROCDC_DESCRIPTOR_TYPE_STRING;
			writeUint16(&buffer[2], MICROCDC_LANGUAGE_ID_ENGLISH_US);
			controlSendData(_microCdc, buffer, 4);
			handled = true;
			break;
		}

		const char* string = getString(_microCdc, index);
		if(string != NULL){
			controlSendData(_microCdc, buffer, buildStringDescriptor(string, buffer, MICROCDC_CONTROL_BUFFER_SIZE));
			handled = true;
		}
		break;
	}

	default: break;
	}

	return handled;
}

static bool setConfigurationRequest(MicroCDC_st* _microCdc){
	uint16_t value         = _microCdc->control.setup.value;
	bool     wasConfigured = (_microCdc->state == MICROCDC_STATE_CONFIGURED);

	if((_microCdc->state != MICROCDC_STATE_ADDRESSED) && !wasConfigured){
		return false;
	}

	if((value != 0) && (value != MICROCDC_CONFIGURATION_VALUE)){
		return false;
	}

	if(wasConfigured){
		closeDataEndpoints(_microCdc);
	}
	resetData(_microCdc);

	if(value == 0){
		controlSendStatus(_microCdc);

		_microCdc->state = MICROCDC_STATE_ADDRESSED;

		if(wasConfigured){
			sendEvent(_microCdc, MICROCDC_EVENT_UNCONFIGURED);
		}
		return true;
	}

	if(!openDataEndpoints(_microCdc)){
		closeDataEndpoints(_microCdc);
		sendError(_microCdc, MICROCDC_RESULT_ERROR_HARDWARE);

		_microCdc->state = MICROCDC_STATE_ADDRESSED;

		if(wasConfigured){
			sendEvent(_microCdc, MICROCDC_EVENT_UNCONFIGURED);
		}
		return false;
	}

	controlSendStatus(_microCdc);

	_microCdc->state = MICROCDC_STATE_CONFIGURED;

	armRx(_microCdc);

	sendEvent(_microCdc, MICROCDC_EVENT_CONFIGURED);

	return true;
}

static bool completeControlOut(MicroCDC_st* _microCdc){
	MicroCDC_SetupPacket_st* setup = &_microCdc->control.setup;
	MicroCDC_LineCoding_st   lineCoding;

	if(((setup->requestType & MICROCDC_SETUP_TYPE_MASK) != MICROCDC_SETUP_TYPE_CLASS) || (setup->request != MICROCDC_REQUEST_SET_LINE_CODING)){
		return false;
	}

	if((_microCdc->control.transferred != MICROCDC_LINE_CODING_SIZE) || !parseLineCoding(_microCdc->controlBuffer, &lineCoding)){
		return false;
	}

	bool changed = (lineCoding.baudRate != _microCdc->lineCoding.baudRate) ||
	               (lineCoding.stopBits != _microCdc->lineCoding.stopBits) ||
	               (lineCoding.parity   != _microCdc->lineCoding.parity)   ||
	               (lineCoding.dataBits != _microCdc->lineCoding.dataBits);

	_microCdc->lineCoding = lineCoding;

	if(changed){
		sendEvent(_microCdc, MICROCDC_EVENT_LINE_CODING_CHANGED);
	}

	return true;
}
//-----Requests-----



//-----Control transfer-----
static void controlSendData(MicroCDC_st* _microCdc, const uint8_t* _data, uint16_t _size){
	MicroCDC_Control_st* control = &_microCdc->control;

	if(control->setup.length == 0){
		controlSendStatus(_microCdc);
		return;
	}

	control->data             = _data;
	control->remaining        = minUint16(_size, control->setup.length);
	control->transferred      = 0;
	control->zeroLengthPacket = (control->remaining < control->setup.length) && ((control->remaining % MICROCDC_ENDPOINT0_SIZE) == 0);

	controlSendNextPacket(_microCdc);
}

static void controlSendNextPacket(MicroCDC_st* _microCdc){
	MicroCDC_Control_st* control    = &_microCdc->control;
	uint16_t             packetSize = minUint16(control->remaining, MICROCDC_ENDPOINT0_SIZE);

	checkHardwareResult(_microCdc, _microCdc->descriptor.transmit(_microCdc, MICROCDC_ENDPOINT0_IN, &control->data[control->transferred], packetSize));

	control->transferred = (uint16_t)(control->transferred + packetSize);
	control->remaining   = (uint16_t)(control->remaining - packetSize);
	if(packetSize < MICROCDC_ENDPOINT0_SIZE){
		control->zeroLengthPacket = false;
	}

	control->stage = MICROCDC_CONTROL_STAGE_DATA_IN;
}

static void controlReceiveData(MicroCDC_st* _microCdc){
	MicroCDC_Control_st* control = &_microCdc->control;

	control->data        = NULL;
	control->remaining   = control->setup.length;
	control->transferred = 0;

	controlReceiveNextPacket(_microCdc);
}

static void controlReceiveNextPacket(MicroCDC_st* _microCdc){
	MicroCDC_Control_st* control = &_microCdc->control;

	checkHardwareResult(_microCdc, _microCdc->descriptor.receive(_microCdc, MICROCDC_ENDPOINT0_OUT, &_microCdc->controlBuffer[control->transferred], minUint16(control->remaining, MICROCDC_ENDPOINT0_SIZE)));

	control->stage = MICROCDC_CONTROL_STAGE_DATA_OUT;
}

static void controlSendStatus(MicroCDC_st* _microCdc){
	checkHardwareResult(_microCdc, _microCdc->descriptor.transmit(_microCdc, MICROCDC_ENDPOINT0_IN, _microCdc->controlBuffer, 0));

	_microCdc->control.stage = MICROCDC_CONTROL_STAGE_STATUS_IN;
}

static void controlReceiveStatus(MicroCDC_st* _microCdc){
	checkHardwareResult(_microCdc, _microCdc->descriptor.receive(_microCdc, MICROCDC_ENDPOINT0_OUT, _microCdc->controlBuffer, 0));

	_microCdc->control.stage = MICROCDC_CONTROL_STAGE_STATUS_OUT;
}

static void controlStall(MicroCDC_st* _microCdc){
	_microCdc->descriptor.setStall(_microCdc, MICROCDC_ENDPOINT0_IN, true);
	_microCdc->descriptor.setStall(_microCdc, MICROCDC_ENDPOINT0_OUT, true);

	_microCdc->control.stage = MICROCDC_CONTROL_STAGE_IDLE;
}
//-----Control transfer-----



//-----Data transfer-----
static void storeRxPacket(MicroCDC_st* _microCdc){
	if(!_microCdc->rxPending){
		return;
	}

	uint16_t size = _microCdc->rxPacketSize;

	if((MICROCDC_RX_BUFFER_SIZE - _microCdc->rx.count) < size){
		return;
	}

	(void)ringWrite(&_microCdc->rx, _microCdc->rxBuffer, MICROCDC_RX_BUFFER_SIZE, _microCdc->rxPacket, size);
	_microCdc->rxPending    = false;
	_microCdc->rxPacketSize = 0;

	armRx(_microCdc);

	if(size != 0){
		sendEvent(_microCdc, MICROCDC_EVENT_DATA_RECEIVED);
	}
}

static void armRx(MicroCDC_st* _microCdc){
	if((_microCdc->state != MICROCDC_STATE_CONFIGURED) || _microCdc->rxArmed || _microCdc->rxPending || _microCdc->rxHalted){
		return;
	}

	MicroCDC_Result_et result = _microCdc->descriptor.receive(_microCdc, MICROCDC_ENDPOINT_DATA_OUT, _microCdc->rxPacket, MICROCDC_DATA_ENDPOINT_SIZE);
	if(result != MICROCDC_RESULT_OK){
		sendError(_microCdc, MICROCDC_RESULT_ERROR_HARDWARE);
		return;
	}

	_microCdc->rxArmed = true;
}

static void startTx(MicroCDC_st* _microCdc){
	if((_microCdc->state != MICROCDC_STATE_CONFIGURED) || _microCdc->txBusy || _microCdc->txHalted){
		return;
	}

	uint16_t size = ringPeek(&_microCdc->tx, _microCdc->txBuffer, MICROCDC_TX_BUFFER_SIZE, _microCdc->txPacket, MICROCDC_DATA_ENDPOINT_SIZE);

	// Передача, закончившаяся полным пакетом, завершается пакетом нулевой длины
	if((size == 0) && (_microCdc->txPacketSize != MICROCDC_DATA_ENDPOINT_SIZE)){
		return;
	}

	MicroCDC_Result_et result = _microCdc->descriptor.transmit(_microCdc, MICROCDC_ENDPOINT_DATA_IN, _microCdc->txPacket, size);
	if(result == MICROCDC_RESULT_BUSY){
		return;
	}

	if(result != MICROCDC_RESULT_OK){
		sendError(_microCdc, MICROCDC_RESULT_ERROR_HARDWARE);
		return;
	}

	ringDrop(&_microCdc->tx, MICROCDC_TX_BUFFER_SIZE, size);
	_microCdc->txPacketSize = size;
	_microCdc->txBusy       = true;
}
//-----Data transfer-----



//-----Endpoints and state-----
static bool openDataEndpoints(MicroCDC_st* _microCdc){
	if(_microCdc->descriptor.openEndpoint(_microCdc, MICROCDC_ENDPOINT_NOTIFICATION, MICROCDC_ENDPOINT_TYPE_INTERRUPT, MICROCDC_NOTIFICATION_ENDPOINT_SIZE) != MICROCDC_RESULT_OK){
		return false;
	}

	if(_microCdc->descriptor.openEndpoint(_microCdc, MICROCDC_ENDPOINT_DATA_OUT, MICROCDC_ENDPOINT_TYPE_BULK, MICROCDC_DATA_ENDPOINT_SIZE) != MICROCDC_RESULT_OK){
		return false;
	}

	if(_microCdc->descriptor.openEndpoint(_microCdc, MICROCDC_ENDPOINT_DATA_IN, MICROCDC_ENDPOINT_TYPE_BULK, MICROCDC_DATA_ENDPOINT_SIZE) != MICROCDC_RESULT_OK){
		return false;
	}

	return true;
}

static void closeDataEndpoints(MicroCDC_st* _microCdc){
	_microCdc->descriptor.closeEndpoint(_microCdc, MICROCDC_ENDPOINT_NOTIFICATION);
	_microCdc->descriptor.closeEndpoint(_microCdc, MICROCDC_ENDPOINT_DATA_OUT);
	_microCdc->descriptor.closeEndpoint(_microCdc, MICROCDC_ENDPOINT_DATA_IN);
}

static void resetData(MicroCDC_st* _microCdc){
	ringReset(&_microCdc->rx);
	ringReset(&_microCdc->tx);

	_microCdc->controlLineState   = 0;
	_microCdc->breakDurationMs    = 0;
	_microCdc->rxArmed            = false;
	_microCdc->rxPending          = false;
	_microCdc->rxPacketSize       = 0;
	_microCdc->rxHalted           = false;
	_microCdc->txPacketSize       = 0;
	_microCdc->txBusy             = false;
	_microCdc->txHalted           = false;
	_microCdc->notificationBusy   = false;
	_microCdc->notificationHalted = false;
}

static void resetControl(MicroCDC_st* _microCdc){
	MicroCDC_Control_st* control = &_microCdc->control;

	control->setup.requestType = 0;
	control->setup.request     = 0;
	control->setup.value       = 0;
	control->setup.index       = 0;
	control->setup.length      = 0;
	control->data              = NULL;
	control->remaining         = 0;
	control->transferred       = 0;
	control->zeroLengthPacket  = false;

	control->stage = MICROCDC_CONTROL_STAGE_IDLE;
}

static void resetLineCoding(MicroCDC_st* _microCdc){
	_microCdc->lineCoding.baudRate = MICROCDC_DEFAULT_BAUD_RATE;
	_microCdc->lineCoding.stopBits = MICROCDC_STOP_BITS_1;
	_microCdc->lineCoding.parity   = MICROCDC_PARITY_NONE;
	_microCdc->lineCoding.dataBits = MICROCDC_DEFAULT_DATA_BITS;
}

static bool* getEndpointHalted(MicroCDC_st* _microCdc, uint8_t _endpointAddress){
	switch(_endpointAddress){
	case MICROCDC_ENDPOINT_NOTIFICATION:{
		return &_microCdc->notificationHalted;
	}

	case MICROCDC_ENDPOINT_DATA_OUT:{
		return &_microCdc->rxHalted;
	}

	case MICROCDC_ENDPOINT_DATA_IN:{
		return &_microCdc->txHalted;
	}

	default: break;
	}

	return NULL;
}
//-----Endpoints and state-----



//-----Descriptors-----
static uint16_t buildDeviceDescriptor(MicroCDC_st* _microCdc, uint8_t* _buffer){
	const MicroCDC_Config_st* config = _microCdc->config;

	_buffer[0]  = MICROCDC_DEVICE_DESCRIPTOR_SIZE;
	_buffer[1]  = MICROCDC_DESCRIPTOR_TYPE_DEVICE;
	writeUint16(&_buffer[2], MICROCDC_USB_VERSION_BCD);
	_buffer[4]  = MICROCDC_CLASS_COMMUNICATION;
	_buffer[5]  = 0;
	_buffer[6]  = 0;
	_buffer[7]  = MICROCDC_ENDPOINT0_SIZE;
	writeUint16(&_buffer[8], config->vendorId);
	writeUint16(&_buffer[10], config->productId);
	writeUint16(&_buffer[12], config->deviceVersionBcd);
	_buffer[14] = (config->manufacturer != NULL) ? MICROCDC_STRING_INDEX_MANUFACTURER : 0;
	_buffer[15] = (config->product != NULL) ? MICROCDC_STRING_INDEX_PRODUCT : 0;
	_buffer[16] = (config->serialNumber != NULL) ? MICROCDC_STRING_INDEX_SERIAL_NUMBER : 0;
	_buffer[17] = 1;

	return MICROCDC_DEVICE_DESCRIPTOR_SIZE;
}

static uint16_t buildConfigurationDescriptor(MicroCDC_st* _microCdc, uint8_t* _buffer){
	const MicroCDC_Config_st* config     = _microCdc->config;
	uint16_t                  offset     = MICROCDC_CONFIGURATION_HEADER_SIZE;
	uint8_t                   attributes = MICROCDC_CONFIGURATION_ATTRIBUTES;

	if(config->selfPowered){
		attributes |= MICROCDC_CONFIGURATION_SELF_POWERED;
	}

	//-----Communication interface-----
	offset = (uint16_t)(offset + buildInterfaceDescriptor(&_buffer[offset], MICROCDC_INTERFACE_COMMUNICATION, 1, MICROCDC_CLASS_COMMUNICATION, MICROCDC_SUBCLASS_ACM));

	_buffer[offset + 0] = MICROCDC_HEADER_DESCRIPTOR_SIZE;
	_buffer[offset + 1] = MICROCDC_DESCRIPTOR_TYPE_CS_INTERFACE;
	_buffer[offset + 2] = MICROCDC_DESCRIPTOR_SUBTYPE_HEADER;
	writeUint16(&_buffer[offset + 3], MICROCDC_CDC_VERSION_BCD);
	offset = (uint16_t)(offset + MICROCDC_HEADER_DESCRIPTOR_SIZE);

	_buffer[offset + 0] = MICROCDC_CALL_DESCRIPTOR_SIZE;
	_buffer[offset + 1] = MICROCDC_DESCRIPTOR_TYPE_CS_INTERFACE;
	_buffer[offset + 2] = MICROCDC_DESCRIPTOR_SUBTYPE_CALL;
	_buffer[offset + 3] = 0;
	_buffer[offset + 4] = MICROCDC_INTERFACE_DATA;
	offset = (uint16_t)(offset + MICROCDC_CALL_DESCRIPTOR_SIZE);

	_buffer[offset + 0] = MICROCDC_ACM_DESCRIPTOR_SIZE;
	_buffer[offset + 1] = MICROCDC_DESCRIPTOR_TYPE_CS_INTERFACE;
	_buffer[offset + 2] = MICROCDC_DESCRIPTOR_SUBTYPE_ACM;
	_buffer[offset + 3] = MICROCDC_ACM_CAPABILITIES;
	offset = (uint16_t)(offset + MICROCDC_ACM_DESCRIPTOR_SIZE);

	_buffer[offset + 0] = MICROCDC_UNION_DESCRIPTOR_SIZE;
	_buffer[offset + 1] = MICROCDC_DESCRIPTOR_TYPE_CS_INTERFACE;
	_buffer[offset + 2] = MICROCDC_DESCRIPTOR_SUBTYPE_UNION;
	_buffer[offset + 3] = MICROCDC_INTERFACE_COMMUNICATION;
	_buffer[offset + 4] = MICROCDC_INTERFACE_DATA;
	offset = (uint16_t)(offset + MICROCDC_UNION_DESCRIPTOR_SIZE);

	offset = (uint16_t)(offset + buildEndpointDescriptor(&_buffer[offset], MICROCDC_ENDPOINT_NOTIFICATION, MICROCDC_ENDPOINT_TYPE_INTERRUPT, MICROCDC_NOTIFICATION_ENDPOINT_SIZE, MICROCDC_NOTIFICATION_INTERVAL_MS));
	//-----Communication interface-----

	//-----Data interface-----
	offset = (uint16_t)(offset + buildInterfaceDescriptor(&_buffer[offset], MICROCDC_INTERFACE_DATA, 2, MICROCDC_CLASS_DATA, 0));
	offset = (uint16_t)(offset + buildEndpointDescriptor(&_buffer[offset], MICROCDC_ENDPOINT_DATA_OUT, MICROCDC_ENDPOINT_TYPE_BULK, MICROCDC_DATA_ENDPOINT_SIZE, 0));
	offset = (uint16_t)(offset + buildEndpointDescriptor(&_buffer[offset], MICROCDC_ENDPOINT_DATA_IN, MICROCDC_ENDPOINT_TYPE_BULK, MICROCDC_DATA_ENDPOINT_SIZE, 0));
	//-----Data interface-----

	_buffer[0] = MICROCDC_CONFIGURATION_HEADER_SIZE;
	_buffer[1] = MICROCDC_DESCRIPTOR_TYPE_CONFIGURATION;
	writeUint16(&_buffer[2], offset);
	_buffer[4] = MICROCDC_INTERFACE_COUNT;
	_buffer[5] = MICROCDC_CONFIGURATION_VALUE;
	_buffer[6] = 0;
	_buffer[7] = attributes;
	_buffer[8] = (uint8_t)((config->maxPowerMa + 1) / 2);

	return offset;
}

static uint16_t buildInterfaceDescriptor(uint8_t* _buffer, uint8_t _number, uint8_t _endpointCount, uint8_t _class, uint8_t _subclass){
	_buffer[0] = MICROCDC_INTERFACE_DESCRIPTOR_SIZE;
	_buffer[1] = MICROCDC_DESCRIPTOR_TYPE_INTERFACE;
	_buffer[2] = _number;
	_buffer[3] = 0;
	_buffer[4] = _endpointCount;
	_buffer[5] = _class;
	_buffer[6] = _subclass;
	_buffer[7] = MICROCDC_PROTOCOL_NONE;
	_buffer[8] = 0;

	return MICROCDC_INTERFACE_DESCRIPTOR_SIZE;
}

static uint16_t buildEndpointDescriptor(uint8_t* _buffer, uint8_t _endpointAddress, MicroCDC_EndpointType_et _type, uint16_t _maxPacketSize, uint8_t _interval){
	_buffer[0] = MICROCDC_ENDPOINT_DESCRIPTOR_SIZE;
	_buffer[1] = MICROCDC_DESCRIPTOR_TYPE_ENDPOINT;
	_buffer[2] = _endpointAddress;
	_buffer[3] = (uint8_t)_type;
	writeUint16(&_buffer[4], _maxPacketSize);
	_buffer[6] = _interval;

	return MICROCDC_ENDPOINT_DESCRIPTOR_SIZE;
}

static uint16_t buildStringDescriptor(const char* _string, uint8_t* _buffer, uint16_t _bufferSize){
	uint16_t lengthMax = (uint16_t)((_bufferSize - 2) / 2);
	uint16_t length    = 0;

	if(lengthMax > MICROCDC_STRING_LENGTH_MAX){
		lengthMax = MICROCDC_STRING_LENGTH_MAX;
	}

	while((_string[length] != '\0') && (length < lengthMax)){
		_buffer[2 + (length * 2)] = (uint8_t)_string[length];
		_buffer[3 + (length * 2)] = 0;
		length++;
	}

	_buffer[0] = (uint8_t)(2 + (length * 2));
	_buffer[1] = MICROCDC_DESCRIPTOR_TYPE_STRING;

	return _buffer[0];
}

static const char* getString(MicroCDC_st* _microCdc, uint8_t _index){
	const char* string = NULL;

	switch(_index){
	case MICROCDC_STRING_INDEX_MANUFACTURER:{
		string = _microCdc->config->manufacturer;
		break;
	}

	case MICROCDC_STRING_INDEX_PRODUCT:{
		string = _microCdc->config->product;
		break;
	}

	case MICROCDC_STRING_INDEX_SERIAL_NUMBER:{
		string = _microCdc->config->serialNumber;
		break;
	}

	default: break;
	}

	return string;
}

static MicroCDC_Result_et validateConfig(const MicroCDC_Config_st* _config){
	if(_config == NULL){
		return MICROCDC_RESULT_ERROR_INVALID_ARGUMENT;
	}

	if(_config->maxPowerMa > MICROCDC_MAX_POWER_MA){
		return MICROCDC_RESULT_ERROR_INVALID_ARGUMENT;
	}

	return MICROCDC_RESULT_OK;
}

static bool parseLineCoding(const uint8_t* _buffer, MicroCDC_LineCoding_st* _lineCoding){
	uint8_t stopBits = _buffer[4];
	uint8_t parity   = _buffer[5];
	uint8_t dataBits = _buffer[6];

	if((stopBits > MICROCDC_STOP_BITS_2) || (parity > MICROCDC_PARITY_SPACE)){
		return false;
	}

	if(((dataBits < 5) || (dataBits > 8)) && (dataBits != 16)){
		return false;
	}

	_lineCoding->baudRate = (uint32_t)readUint16(&_buffer[0]) | ((uint32_t)readUint16(&_buffer[2]) << 16);
	_lineCoding->stopBits = (MicroCDC_StopBits_et)stopBits;
	_lineCoding->parity   = (MicroCDC_Parity_et)parity;
	_lineCoding->dataBits = dataBits;

	return true;
}

static void writeLineCoding(const MicroCDC_LineCoding_st* _lineCoding, uint8_t* _buffer){
	writeUint16(&_buffer[0], (uint16_t)(_lineCoding->baudRate & 0xFFFF));
	writeUint16(&_buffer[2], (uint16_t)(_lineCoding->baudRate >> 16));
	_buffer[4] = (uint8_t)_lineCoding->stopBits;
	_buffer[5] = (uint8_t)_lineCoding->parity;
	_buffer[6] = _lineCoding->dataBits;
}
//-----Descriptors-----



//-----Ring buffer-----
static void ringReset(MicroCDC_RingBuffer_st* _ring){
	_ring->head  = 0;
	_ring->tail  = 0;
	_ring->count = 0;
}

static uint16_t ringWrite(MicroCDC_RingBuffer_st* _ring, uint8_t* _storage, uint16_t _capacity, const uint8_t* _data, uint16_t _size){
	uint16_t size = minUint16(_size, (uint16_t)(_capacity - _ring->count));

	for(uint16_t i = 0; i < size; i++){
		_storage[_ring->head] = _data[i];
		_ring->head = (uint16_t)((_ring->head + 1) % _capacity);
	}

	_ring->count = (uint16_t)(_ring->count + size);

	return size;
}

static uint16_t ringPeek(const MicroCDC_RingBuffer_st* _ring, const uint8_t* _storage, uint16_t _capacity, uint8_t* _data, uint16_t _size){
	uint16_t size  = minUint16(_size, _ring->count);
	uint16_t index = _ring->tail;

	for(uint16_t i = 0; i < size; i++){
		_data[i] = _storage[index];
		index = (uint16_t)((index + 1) % _capacity);
	}

	return size;
}

static void ringDrop(MicroCDC_RingBuffer_st* _ring, uint16_t _capacity, uint16_t _size){
	uint16_t size = minUint16(_size, _ring->count);

	_ring->tail  = (uint16_t)((_ring->tail + size) % _capacity);
	_ring->count = (uint16_t)(_ring->count - size);
}
//-----Ring buffer-----



//-----Helpers-----
static void pushHardwareEvent(MicroCDC_st* _microCdc, MicroCDC_HardwareEvent_et _type, uint8_t _endpointNumber, const uint8_t* _setup){
	uint8_t head = _microCdc->eventQueueHead;
	uint8_t next = (uint8_t)((head + 1) % MICROCDC_EVENT_QUEUE_SIZE);

	if(next == _microCdc->eventQueueTail){
		_microCdc->eventDropCount = (uint8_t)(_microCdc->eventDropCount + 1);
		return;
	}

	_microCdc->eventQueue[head].type           = _type;
	_microCdc->eventQueue[head].endpointNumber = _endpointNumber;
	if(_setup != NULL){
		for(uint8_t i = 0; i < MICROCDC_SETUP_PACKET_SIZE; i++){
			_microCdc->eventQueue[head].setup[i] = _setup[i];
		}
	}

	_microCdc->eventQueueHead = next;
}

static void checkHardwareResult(MicroCDC_st* _microCdc, MicroCDC_Result_et _result){
	if(_result != MICROCDC_RESULT_OK){
		sendError(_microCdc, MICROCDC_RESULT_ERROR_HARDWARE);
	}
}

static void sendEvent(MicroCDC_st* _microCdc, MicroCDC_Event_et _event){
	if(_microCdc->descriptor.eventCallback != NULL){
		_microCdc->descriptor.eventCallback(_microCdc, _event);
	}
}

static void sendError(MicroCDC_st* _microCdc, MicroCDC_Result_et _result){
	if(_microCdc->descriptor.errorCallback != NULL){
		_microCdc->descriptor.errorCallback(_microCdc, _result);
	}
}

static void writeUint16(uint8_t* _buffer, uint16_t _value){
	_buffer[0] = (uint8_t)(_value & 0xFF);
	_buffer[1] = (uint8_t)(_value >> 8);
}

static uint16_t readUint16(const uint8_t* _buffer){
	return (uint16_t)(_buffer[0] | (_buffer[1] << 8));
}

static uint16_t minUint16(uint16_t _a, uint16_t _b){
	return (_a < _b) ? _a : _b;
}
//-----Helpers-----
