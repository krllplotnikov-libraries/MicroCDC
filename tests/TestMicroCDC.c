// Host-тест MicroCDC: эмуляция USB-хоста и аппаратного слоя.
// Сборка и запуск: make -C tests

#include <string.h>
#include "MicroTest.h"
#include "MicroCDC.h"

#define TEST_ENDPOINT_COUNT       16
#define TEST_EVENT_COUNT          16
#define TEST_STALL                (-1)

#define TEST_REQUEST_DEVICE_IN    0x80
#define TEST_REQUEST_DEVICE_OUT   0x00
#define TEST_REQUEST_ENDPOINT_IN  0x82
#define TEST_REQUEST_ENDPOINT_OUT 0x02
#define TEST_REQUEST_CLASS_IN     0xA1
#define TEST_REQUEST_CLASS_OUT    0x21

//-----Mock hardware-----
typedef struct{
	uint8_t  data[256];
	uint16_t size;
	bool     pending;
	uint32_t count;
} MockTransmit_st;

static MicroCDC_st        cdc;
static MockTransmit_st    mockTransmit[TEST_ENDPOINT_COUNT];
static uint8_t*           mockReceiveBuffer[TEST_ENDPOINT_COUNT];
static uint16_t           mockReceiveSize[TEST_ENDPOINT_COUNT];
static bool               mockReceiveArmed[TEST_ENDPOINT_COUNT];
static uint16_t           mockReceivedSize[TEST_ENDPOINT_COUNT];
static bool               mockStall[TEST_ENDPOINT_COUNT * 2];
static bool               mockOpen[TEST_ENDPOINT_COUNT * 2];
static uint8_t            mockOpenType[TEST_ENDPOINT_COUNT * 2];
static uint16_t           mockOpenSize[TEST_ENDPOINT_COUNT * 2];
static uint8_t            mockAddress;
static bool               mockConnected;
static MicroCDC_Result_et mockConnectionResult;
static MicroCDC_Result_et mockOpenResult;
static MicroCDC_Result_et mockDataTransmitResult;

static int                eventCount[TEST_EVENT_COUNT];
static MicroCDC_Event_et  lastEvent;
static int                errorCount;
static MicroCDC_Result_et lastError;

static int endpointIndex(uint8_t _address){
	return (_address & 0x0F) + (((_address & 0x80) != 0) ? TEST_ENDPOINT_COUNT : 0);
}

static MicroCDC_Result_et mockSetConnection(MicroCDC_st* _microCdc, bool _connected){
	(void)_microCdc;
	if(mockConnectionResult != MICROCDC_RESULT_OK){
		return mockConnectionResult;
	}
	mockConnected = _connected;
	return MICROCDC_RESULT_OK;
}

static void mockSetAddress(MicroCDC_st* _microCdc, uint8_t _address){
	(void)_microCdc;
	mockAddress = _address;
}

static MicroCDC_Result_et mockOpenEndpoint(MicroCDC_st* _microCdc, uint8_t _address, MicroCDC_EndpointType_et _type, uint16_t _size){
	(void)_microCdc;
	if(((_address & 0x0F) != 0) && (mockOpenResult != MICROCDC_RESULT_OK)){
		return mockOpenResult;
	}
	mockOpen[endpointIndex(_address)]     = true;
	mockOpenType[endpointIndex(_address)] = (uint8_t)_type;
	mockOpenSize[endpointIndex(_address)] = _size;
	return MICROCDC_RESULT_OK;
}

static void mockCloseEndpoint(MicroCDC_st* _microCdc, uint8_t _address){
	(void)_microCdc;
	mockOpen[endpointIndex(_address)] = false;
	if((_address & 0x80) == 0){
		mockReceiveArmed[_address & 0x0F] = false;
	}
}

static MicroCDC_Result_et mockTransmitData(MicroCDC_st* _microCdc, uint8_t _address, const uint8_t* _data, uint16_t _size){
	(void)_microCdc;
	MockTransmit_st* transmit = &mockTransmit[_address & 0x0F];

	if(((_address & 0x0F) != 0) && (mockDataTransmitResult != MICROCDC_RESULT_OK)){
		return mockDataTransmitResult;
	}
	if(_size > 0){
		memcpy(transmit->data, _data, _size);
	}
	transmit->size    = _size;
	transmit->pending = true;
	transmit->count++;
	mockStall[endpointIndex(_address)] = false;
	return MICROCDC_RESULT_OK;
}

static MicroCDC_Result_et mockReceive(MicroCDC_st* _microCdc, uint8_t _address, uint8_t* _buffer, uint16_t _size){
	(void)_microCdc;
	mockReceiveBuffer[_address & 0x0F] = _buffer;
	mockReceiveSize[_address & 0x0F]   = _size;
	mockReceiveArmed[_address & 0x0F]  = true;
	return MICROCDC_RESULT_OK;
}

static uint16_t mockGetReceivedSize(MicroCDC_st* _microCdc, uint8_t _address){
	(void)_microCdc;
	return mockReceivedSize[_address & 0x0F];
}

static void mockSetStall(MicroCDC_st* _microCdc, uint8_t _address, bool _stall){
	(void)_microCdc;
	mockStall[endpointIndex(_address)] = _stall;
}

static void testEvent(MicroCDC_st* _microCdc, MicroCDC_Event_et _event){
	(void)_microCdc;
	eventCount[_event]++;
	lastEvent = _event;
}

static void testError(MicroCDC_st* _microCdc, MicroCDC_Result_et _result){
	(void)_microCdc;
	errorCount++;
	lastError = _result;
}
//-----Mock hardware-----



//-----Host-----
static void hostSetup(uint8_t _requestType, uint8_t _request, uint16_t _value, uint16_t _index, uint16_t _length){
	uint8_t setup[8] = {
		_requestType, _request,
		(uint8_t)(_value & 0xFF), (uint8_t)(_value >> 8),
		(uint8_t)(_index & 0xFF), (uint8_t)(_index >> 8),
		(uint8_t)(_length & 0xFF), (uint8_t)(_length >> 8),
	};

	mockStall[endpointIndex(0x00)] = false;
	mockStall[endpointIndex(0x80)] = false;
	mockTransmit[0].pending        = false;
	mockReceiveArmed[0]            = false;

	MicroCDC_SetupFromISR(&cdc, setup);
	MicroCDC_Run(&cdc);
}

static bool hostStalled(void){
	return mockStall[endpointIndex(0x80)] && mockStall[endpointIndex(0x00)];
}

// Возвращает число принятых байт или TEST_STALL
static int hostControlIn(uint8_t _requestType, uint8_t _request, uint16_t _value, uint16_t _index, uint16_t _length, uint8_t* _out){
	int total = 0;

	hostSetup(_requestType, _request, _value, _index, _length);

	while(1){
		if(hostStalled()){
			return TEST_STALL;
		}
		MICROTEST_ASSERT_TRUE_MESSAGE(mockTransmit[0].pending, "control IN: no data stage");

		uint16_t size = mockTransmit[0].size;
		memcpy(&_out[total], mockTransmit[0].data, size);
		total += size;
		mockTransmit[0].pending = false;

		MicroCDC_DataInFromISR(&cdc, 0);
		MicroCDC_Run(&cdc);

		if((size < MICROCDC_ENDPOINT0_SIZE) || (total >= _length)){
			break;
		}
	}

	MICROTEST_ASSERT_TRUE_MESSAGE(mockReceiveArmed[0] && (mockReceiveSize[0] == 0), "control IN: no status stage");
	MICROTEST_ASSERT_FALSE_MESSAGE(mockTransmit[0].pending, "control IN: extra data");
	mockReceiveArmed[0] = false;
	mockReceivedSize[0] = 0;
	MicroCDC_DataOutFromISR(&cdc, 0);
	MicroCDC_Run(&cdc);

	return total;
}

// Возвращает 0 при успехе или TEST_STALL
static int hostControlOut(uint8_t _requestType, uint8_t _request, uint16_t _value, uint16_t _index, const uint8_t* _data, uint16_t _length){
	uint16_t sent = 0;

	hostSetup(_requestType, _request, _value, _index, _length);

	while(sent < _length){
		if(hostStalled()){
			return TEST_STALL;
		}
		MICROTEST_ASSERT_TRUE_MESSAGE(mockReceiveArmed[0], "control OUT: data stage not armed");

		uint16_t size = (uint16_t)(_length - sent);
		if(size > MICROCDC_ENDPOINT0_SIZE){
			size = MICROCDC_ENDPOINT0_SIZE;
		}
		MICROTEST_ASSERT_LESS_OR_EQUAL_UINT16(mockReceiveSize[0], size);

		memcpy(mockReceiveBuffer[0], &_data[sent], size);
		sent = (uint16_t)(sent + size);
		mockReceiveArmed[0] = false;
		mockReceivedSize[0] = size;
		MicroCDC_DataOutFromISR(&cdc, 0);
		MicroCDC_Run(&cdc);
	}

	if(hostStalled()){
		return TEST_STALL;
	}
	MICROTEST_ASSERT_TRUE_MESSAGE(mockTransmit[0].pending && (mockTransmit[0].size == 0), "control OUT: no status stage");
	mockTransmit[0].pending = false;
	MicroCDC_DataInFromISR(&cdc, 0);
	MicroCDC_Run(&cdc);

	return 0;
}

static int hostControlNoData(uint8_t _requestType, uint8_t _request, uint16_t _value, uint16_t _index){
	return hostControlOut(_requestType, _request, _value, _index, NULL, 0);
}

static void hostReset(void){
	MicroCDC_ResetFromISR(&cdc);
	MicroCDC_Run(&cdc);
}

static void hostConfigure(void){
	hostReset();
	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(TEST_REQUEST_DEVICE_OUT, 0x05, 7, 0));
	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(TEST_REQUEST_DEVICE_OUT, 0x09, 1, 0));
	MICROTEST_ASSERT_TRUE(MicroCDC_IsConfigured(&cdc));
}

static void hostSetControlLineState(uint8_t _state){
	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(TEST_REQUEST_CLASS_OUT, 0x22, _state, 0));
}

static void hostSendData(const uint8_t* _data, uint16_t _size){
	MICROTEST_ASSERT_TRUE_MESSAGE(mockReceiveArmed[2], "data OUT endpoint not armed");
	MICROTEST_ASSERT_LESS_OR_EQUAL_UINT16(mockReceiveSize[2], _size);

	if(_size > 0){
		memcpy(mockReceiveBuffer[2], _data, _size);
	}
	mockReceiveArmed[2] = false;
	mockReceivedSize[2] = _size;
	MicroCDC_DataOutFromISR(&cdc, 2);
	MicroCDC_Run(&cdc);
}

// Забирает пакет с IN конечной точки и подтверждает его; возвращает размер
static uint16_t hostTakeIn(uint8_t _endpointNumber, uint8_t* _out){
	MockTransmit_st* transmit = &mockTransmit[_endpointNumber];

	MICROTEST_ASSERT_TRUE_MESSAGE(transmit->pending, "no IN packet");

	uint16_t size = transmit->size;
	if((_out != NULL) && (size > 0)){
		memcpy(_out, transmit->data, size);
	}
	transmit->pending = false;
	MicroCDC_DataInFromISR(&cdc, _endpointNumber);
	MicroCDC_Run(&cdc);

	return size;
}
//-----Host-----



//-----Configuration-----
static const MicroCDC_Config_st testConfig = {
	.vendorId         = 0x1209,
	.productId        = 0xC0DE,
	.deviceVersionBcd = 0x0102,
	.manufacturer     = "MicroCDC",
	.product          = "Port",
	.serialNumber     = NULL,
	.maxPowerMa       = 100,
	.selfPowered      = false,
};
//-----Configuration-----

void MicroTest_SetUp(void){
	memset(mockTransmit, 0, sizeof(mockTransmit));
	memset(mockReceiveBuffer, 0, sizeof(mockReceiveBuffer));
	memset(mockReceiveSize, 0, sizeof(mockReceiveSize));
	memset(mockReceiveArmed, 0, sizeof(mockReceiveArmed));
	memset(mockReceivedSize, 0, sizeof(mockReceivedSize));
	memset(mockStall, 0, sizeof(mockStall));
	memset(mockOpen, 0, sizeof(mockOpen));
	memset(mockOpenType, 0, sizeof(mockOpenType));
	memset(mockOpenSize, 0, sizeof(mockOpenSize));
	memset(eventCount, 0, sizeof(eventCount));
	mockAddress            = 0;
	mockConnected          = false;
	mockConnectionResult   = MICROCDC_RESULT_OK;
	mockOpenResult         = MICROCDC_RESULT_OK;
	mockDataTransmitResult = MICROCDC_RESULT_OK;
	lastEvent              = MICROCDC_EVENT_RESET;
	errorCount             = 0;
	lastError              = MICROCDC_RESULT_OK;

	MicroCDC_Descriptor_st descriptor = {
		.setConnection   = mockSetConnection,
		.setAddress      = mockSetAddress,
		.openEndpoint    = mockOpenEndpoint,
		.closeEndpoint   = mockCloseEndpoint,
		.transmit        = mockTransmitData,
		.receive         = mockReceive,
		.getReceivedSize = mockGetReceivedSize,
		.setStall        = mockSetStall,
		.eventCallback   = NULL,
		.errorCallback   = NULL,
		.context         = NULL,
	};

	memset(&cdc, 0xA5, sizeof(cdc));
	MicroCDC_Init(&cdc, &descriptor);
	MicroCDC_SetEventCallback(&cdc, testEvent, NULL);
	MicroCDC_SetErrorCallback(&cdc, testError, NULL);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Start(&cdc, &testConfig));
}



//-----Lifecycle-----
static void testStartConnects(void){
	MICROTEST_ASSERT_TRUE(mockConnected);
	MICROTEST_ASSERT_FALSE(MicroCDC_IsConfigured(&cdc));
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_BUSY, MicroCDC_Start(&cdc, &testConfig));
}

static void testStartValidatesConfig(void){
	MicroCDC_Config_st config = testConfig;

	MicroCDC_Stop(&cdc);
	MICROTEST_ASSERT_FALSE(mockConnected);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_INVALID_ARGUMENT, MicroCDC_Start(&cdc, NULL));

	config.maxPowerMa = 501;
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_INVALID_ARGUMENT, MicroCDC_Start(&cdc, &config));

	mockConnectionResult = MICROCDC_RESULT_ERROR_HARDWARE;
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_HARDWARE, MicroCDC_Start(&cdc, &testConfig));

	mockConnectionResult = MICROCDC_RESULT_OK;
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Start(&cdc, &testConfig));
}

static void testDefaultLineCoding(void){
	MicroCDC_LineCoding_st lineCoding = MicroCDC_GetLineCoding(&cdc);

	MICROTEST_ASSERT_EQUAL_UINT32(115200, lineCoding.baudRate);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_STOP_BITS_1, lineCoding.stopBits);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_PARITY_NONE, lineCoding.parity);
	MICROTEST_ASSERT_EQUAL_UINT8(8, lineCoding.dataBits);
}

static void testStopUnconfiguresAndCloses(void){
	hostConfigure();
	MicroCDC_Stop(&cdc);

	MICROTEST_ASSERT_FALSE(mockConnected);
	MICROTEST_ASSERT_FALSE(MicroCDC_IsConfigured(&cdc));
	MICROTEST_ASSERT_FALSE(mockOpen[endpointIndex(0x81)]);
	MICROTEST_ASSERT_FALSE(mockOpen[endpointIndex(0x02)]);
	MICROTEST_ASSERT_FALSE(mockOpen[endpointIndex(0x82)]);
	MICROTEST_ASSERT_FALSE(mockOpen[endpointIndex(0x00)]);
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_UNCONFIGURED]);
}

static void testEventsIgnoredWhenStopped(void){
	MicroCDC_Stop(&cdc);
	hostReset();

	MICROTEST_ASSERT_EQUAL_INT(0, eventCount[MICROCDC_EVENT_RESET]);
	MICROTEST_ASSERT_FALSE(mockOpen[endpointIndex(0x00)]);
}
//-----Lifecycle-----



//-----Enumeration-----
static void testResetOpensEndpoint0(void){
	hostReset();

	MICROTEST_ASSERT_TRUE(mockOpen[endpointIndex(0x00)]);
	MICROTEST_ASSERT_TRUE(mockOpen[endpointIndex(0x80)]);
	MICROTEST_ASSERT_EQUAL_UINT16(MICROCDC_ENDPOINT0_SIZE, mockOpenSize[endpointIndex(0x80)]);
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_RESET]);
}

static void testDeviceDescriptor(void){
	uint8_t buffer[64];

	hostReset();

	MICROTEST_ASSERT_EQUAL_INT(18, hostControlIn(TEST_REQUEST_DEVICE_IN, 0x06, 0x0100, 0, 64, buffer));
	MICROTEST_ASSERT_EQUAL_HEX8(18, buffer[0]);
	MICROTEST_ASSERT_EQUAL_HEX8(0x01, buffer[1]);
	MICROTEST_ASSERT_EQUAL_HEX8(0x02, buffer[4]);
	MICROTEST_ASSERT_EQUAL_UINT8(MICROCDC_ENDPOINT0_SIZE, buffer[7]);
	MICROTEST_ASSERT_EQUAL_HEX16(0x1209, (uint16_t)(buffer[8] | (buffer[9] << 8)));
	MICROTEST_ASSERT_EQUAL_HEX16(0xC0DE, (uint16_t)(buffer[10] | (buffer[11] << 8)));
	MICROTEST_ASSERT_EQUAL_HEX16(0x0102, (uint16_t)(buffer[12] | (buffer[13] << 8)));
	MICROTEST_ASSERT_EQUAL_UINT8(1, buffer[14]);
	MICROTEST_ASSERT_EQUAL_UINT8(2, buffer[15]);
	MICROTEST_ASSERT_EQUAL_UINT8(0, buffer[16]);
	MICROTEST_ASSERT_EQUAL_UINT8(1, buffer[17]);
}

static void testConfigurationDescriptor(void){
	static const uint8_t expected[67] = {
		0x09, 0x02, 67, 0x00, 0x02, 0x01, 0x00, 0x80, 50,
		0x09, 0x04, 0x00, 0x00, 0x01, 0x02, 0x02, 0x00, 0x00,
		0x05, 0x24, 0x00, 0x10, 0x01,
		0x05, 0x24, 0x01, 0x00, 0x01,
		0x04, 0x24, 0x02, 0x06,
		0x05, 0x24, 0x06, 0x00, 0x01,
		0x07, 0x05, 0x81, 0x03, MICROCDC_NOTIFICATION_ENDPOINT_SIZE, 0x00, MICROCDC_NOTIFICATION_INTERVAL_MS,
		0x09, 0x04, 0x01, 0x00, 0x02, 0x0A, 0x00, 0x00, 0x00,
		0x07, 0x05, 0x02, 0x02, MICROCDC_DATA_ENDPOINT_SIZE, 0x00, 0x00,
		0x07, 0x05, 0x82, 0x02, MICROCDC_DATA_ENDPOINT_SIZE, 0x00, 0x00,
	};
	uint8_t buffer[128];

	hostReset();

	MICROTEST_ASSERT_EQUAL_INT(9, hostControlIn(TEST_REQUEST_DEVICE_IN, 0x06, 0x0200, 0, 9, buffer));
	MICROTEST_ASSERT_EQUAL_MEMORY(expected, buffer, 9);

	MICROTEST_ASSERT_EQUAL_INT(67, hostControlIn(TEST_REQUEST_DEVICE_IN, 0x06, 0x0200, 0, 255, buffer));
	MICROTEST_ASSERT_EQUAL_MEMORY(expected, buffer, sizeof(expected));
}

static void testSelfPoweredAttributes(void){
	MicroCDC_Config_st config = testConfig;
	uint8_t            buffer[128];

	config.selfPowered = true;
	config.maxPowerMa  = 0;
	MicroCDC_Stop(&cdc);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Start(&cdc, &config));
	hostReset();

	MICROTEST_ASSERT_EQUAL_INT(9, hostControlIn(TEST_REQUEST_DEVICE_IN, 0x06, 0x0200, 0, 9, buffer));
	MICROTEST_ASSERT_EQUAL_HEX8(0xC0, buffer[7]);
	MICROTEST_ASSERT_EQUAL_UINT8(0, buffer[8]);

	MICROTEST_ASSERT_EQUAL_INT(2, hostControlIn(TEST_REQUEST_DEVICE_IN, 0x00, 0, 0, 2, buffer));
	MICROTEST_ASSERT_EQUAL_HEX8(0x01, buffer[0]);
}

static void testStringDescriptors(void){
	uint8_t buffer[128];

	hostReset();

	MICROTEST_ASSERT_EQUAL_INT(4, hostControlIn(TEST_REQUEST_DEVICE_IN, 0x06, 0x0300, 0, 255, buffer));
	MICROTEST_ASSERT_EQUAL_HEX8(0x09, buffer[2]);
	MICROTEST_ASSERT_EQUAL_HEX8(0x04, buffer[3]);

	MICROTEST_ASSERT_EQUAL_INT(10, hostControlIn(TEST_REQUEST_DEVICE_IN, 0x06, 0x0302, 0x0409, 255, buffer));
	MICROTEST_ASSERT_EQUAL_UINT8(10, buffer[0]);
	MICROTEST_ASSERT_EQUAL_HEX8(0x03, buffer[1]);
	MICROTEST_ASSERT_EQUAL_UINT8('P', buffer[2]);
	MICROTEST_ASSERT_EQUAL_UINT8(0, buffer[3]);
	MICROTEST_ASSERT_EQUAL_UINT8('t', buffer[8]);

	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlIn(TEST_REQUEST_DEVICE_IN, 0x06, 0x0303, 0x0409, 255, buffer));
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlIn(TEST_REQUEST_DEVICE_IN, 0x06, 0x0600, 0, 10, buffer));
}

static void testSetAddress(void){
	hostReset();

	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(TEST_REQUEST_DEVICE_OUT, 0x05, 42, 0));
	MICROTEST_ASSERT_EQUAL_UINT8(42, mockAddress);
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlNoData(TEST_REQUEST_DEVICE_OUT, 0x05, 128, 0));
}

static void testSetConfigurationRequiresAddress(void){
	hostReset();

	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlNoData(TEST_REQUEST_DEVICE_OUT, 0x09, 1, 0));
	MICROTEST_ASSERT_FALSE(MicroCDC_IsConfigured(&cdc));
}

static void testSetConfigurationOpensEndpoints(void){
	uint8_t buffer[4];

	hostConfigure();

	MICROTEST_ASSERT_TRUE(mockOpen[endpointIndex(0x81)]);
	MICROTEST_ASSERT_TRUE(mockOpen[endpointIndex(0x02)]);
	MICROTEST_ASSERT_TRUE(mockOpen[endpointIndex(0x82)]);
	MICROTEST_ASSERT_EQUAL_UINT8(MICROCDC_ENDPOINT_TYPE_INTERRUPT, mockOpenType[endpointIndex(0x81)]);
	MICROTEST_ASSERT_EQUAL_UINT8(MICROCDC_ENDPOINT_TYPE_BULK, mockOpenType[endpointIndex(0x02)]);
	MICROTEST_ASSERT_EQUAL_UINT8(MICROCDC_ENDPOINT_TYPE_BULK, mockOpenType[endpointIndex(0x82)]);
	MICROTEST_ASSERT_TRUE(mockReceiveArmed[2]);
	MICROTEST_ASSERT_EQUAL_UINT16(MICROCDC_DATA_ENDPOINT_SIZE, mockReceiveSize[2]);
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_CONFIGURED]);

	MICROTEST_ASSERT_EQUAL_INT(1, hostControlIn(TEST_REQUEST_DEVICE_IN, 0x08, 0, 0, 1, buffer));
	MICROTEST_ASSERT_EQUAL_UINT8(1, buffer[0]);

	MICROTEST_ASSERT_EQUAL_INT(1, hostControlIn(0x81, 0x0A, 0, 1, 1, buffer));
	MICROTEST_ASSERT_EQUAL_UINT8(0, buffer[0]);
	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(0x01, 0x0B, 0, 1));
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlNoData(0x01, 0x0B, 1, 1));
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlIn(0x81, 0x0A, 0, 2, 1, buffer));
}

static void testSetConfigurationZeroUnconfigures(void){
	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(TEST_REQUEST_DEVICE_OUT, 0x09, 0, 0));
	MICROTEST_ASSERT_FALSE(MicroCDC_IsConfigured(&cdc));
	MICROTEST_ASSERT_FALSE(mockOpen[endpointIndex(0x82)]);
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_UNCONFIGURED]);
}

static void testOpenEndpointFailureReportsError(void){
	hostReset();
	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(TEST_REQUEST_DEVICE_OUT, 0x05, 7, 0));

	mockOpenResult = MICROCDC_RESULT_ERROR_HARDWARE;
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlNoData(TEST_REQUEST_DEVICE_OUT, 0x09, 1, 0));
	MICROTEST_ASSERT_FALSE(MicroCDC_IsConfigured(&cdc));
	MICROTEST_ASSERT_EQUAL_INT(1, errorCount);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_HARDWARE, lastError);
}

static void testBusResetUnconfigures(void){
	uint8_t data[3] = {1, 2, 3};

	hostConfigure();
	hostSetControlLineState(MICROCDC_CONTROL_LINE_DTR);
	hostSendData(data, sizeof(data));
	hostReset();

	MICROTEST_ASSERT_FALSE(MicroCDC_IsConfigured(&cdc));
	MICROTEST_ASSERT_FALSE(MicroCDC_IsConnected(&cdc));
	MICROTEST_ASSERT_EQUAL_UINT16(0, MicroCDC_GetRxCount(&cdc));
	MICROTEST_ASSERT_EQUAL_UINT8(0, MicroCDC_GetControlLineState(&cdc));
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_UNCONFIGURED]);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_EVENT_RESET, lastEvent);
}

static void testUnknownRequestStalls(void){
	uint8_t buffer[8];

	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlNoData(TEST_REQUEST_CLASS_OUT, 0x7F, 0, 0));
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlIn(TEST_REQUEST_CLASS_IN, 0x21, 0, 1, 7, buffer));
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlNoData(0x40, 0x01, 0, 0));
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlNoData(TEST_REQUEST_DEVICE_OUT, 0x03, 1, 0));
}
//-----Enumeration-----



//-----Class requests-----
static void testLineCodingRoundTrip(void){
	const uint8_t lineCoding[7] = {0x80, 0x25, 0x00, 0x00, 2, 2, 7};
	uint8_t       buffer[8];

	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(0, hostControlOut(TEST_REQUEST_CLASS_OUT, 0x20, 0, 0, lineCoding, sizeof(lineCoding)));
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_LINE_CODING_CHANGED]);

	MicroCDC_LineCoding_st current = MicroCDC_GetLineCoding(&cdc);
	MICROTEST_ASSERT_EQUAL_UINT32(9600, current.baudRate);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_STOP_BITS_2, current.stopBits);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_PARITY_EVEN, current.parity);
	MICROTEST_ASSERT_EQUAL_UINT8(7, current.dataBits);

	MICROTEST_ASSERT_EQUAL_INT(7, hostControlIn(TEST_REQUEST_CLASS_IN, 0x21, 0, 0, 7, buffer));
	MICROTEST_ASSERT_EQUAL_MEMORY(lineCoding, buffer, sizeof(lineCoding));

	MICROTEST_ASSERT_EQUAL_INT(0, hostControlOut(TEST_REQUEST_CLASS_OUT, 0x20, 0, 0, lineCoding, sizeof(lineCoding)));
	MICROTEST_ASSERT_EQUAL_INT_MESSAGE(1, eventCount[MICROCDC_EVENT_LINE_CODING_CHANGED], "same line coding must not raise an event");
}

static void testLineCodingLargeBaudRate(void){
	const uint8_t lineCoding[7] = {0x00, 0x09, 0x3D, 0x00, 0, 0, 8};

	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(0, hostControlOut(TEST_REQUEST_CLASS_OUT, 0x20, 0, 0, lineCoding, sizeof(lineCoding)));
	MICROTEST_ASSERT_EQUAL_UINT32(4000000, MicroCDC_GetLineCoding(&cdc).baudRate);
}

static void testLineCodingInvalidStalls(void){
	const uint8_t badDataBits[7] = {0x80, 0x25, 0x00, 0x00, 0, 0, 9};
	const uint8_t badParity[7]   = {0x80, 0x25, 0x00, 0x00, 0, 5, 8};
	const uint8_t badStopBits[7] = {0x80, 0x25, 0x00, 0x00, 3, 0, 8};

	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlOut(TEST_REQUEST_CLASS_OUT, 0x20, 0, 0, badDataBits, 7));
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlOut(TEST_REQUEST_CLASS_OUT, 0x20, 0, 0, badParity, 7));
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlOut(TEST_REQUEST_CLASS_OUT, 0x20, 0, 0, badStopBits, 7));
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlOut(TEST_REQUEST_CLASS_OUT, 0x20, 0, 0, badStopBits, 6));
	MICROTEST_ASSERT_EQUAL_UINT32(115200, MicroCDC_GetLineCoding(&cdc).baudRate);
	MICROTEST_ASSERT_EQUAL_INT(0, eventCount[MICROCDC_EVENT_LINE_CODING_CHANGED]);
}

static void testControlLineState(void){
	hostConfigure();
	MICROTEST_ASSERT_FALSE(MicroCDC_IsConnected(&cdc));

	hostSetControlLineState(MICROCDC_CONTROL_LINE_DTR | MICROCDC_CONTROL_LINE_RTS);
	MICROTEST_ASSERT_TRUE(MicroCDC_IsConnected(&cdc));
	MICROTEST_ASSERT_EQUAL_HEX8(0x03, MicroCDC_GetControlLineState(&cdc));
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_CONTROL_LINE_STATE_CHANGED]);

	hostSetControlLineState(MICROCDC_CONTROL_LINE_DTR | MICROCDC_CONTROL_LINE_RTS);
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_CONTROL_LINE_STATE_CHANGED]);

	hostSetControlLineState(MICROCDC_CONTROL_LINE_RTS);
	MICROTEST_ASSERT_FALSE(MicroCDC_IsConnected(&cdc));
	MICROTEST_ASSERT_EQUAL_INT(2, eventCount[MICROCDC_EVENT_CONTROL_LINE_STATE_CHANGED]);
}

static void testSendBreak(void){
	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(TEST_REQUEST_CLASS_OUT, 0x23, 250, 0));
	MICROTEST_ASSERT_EQUAL_UINT16(250, MicroCDC_GetBreakDuration(&cdc));
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_BREAK]);
}

static void testSerialStateNotification(void){
	uint8_t packet[16];

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_NOT_READY, MicroCDC_SendSerialState(&cdc, MICROCDC_SERIAL_STATE_DCD));
	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_SendSerialState(&cdc, MICROCDC_SERIAL_STATE_DCD | MICROCDC_SERIAL_STATE_DSR));
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_BUSY, MicroCDC_SendSerialState(&cdc, 0));

	const uint8_t expected[10] = {0xA1, 0x20, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x03, 0x00};
	MICROTEST_ASSERT_EQUAL_UINT16(10, hostTakeIn(1, packet));
	MICROTEST_ASSERT_EQUAL_MEMORY(expected, packet, sizeof(expected));

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_SendSerialState(&cdc, 0));
}
//-----Class requests-----



//-----Data-----
static void testReceiveData(void){
	const uint8_t data[5] = {'H', 'e', 'l', 'l', 'o'};
	uint8_t       buffer[16];
	uint16_t      read = 0;

	hostConfigure();
	hostSendData(data, sizeof(data));

	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_DATA_RECEIVED]);
	MICROTEST_ASSERT_EQUAL_UINT16(5, MicroCDC_GetRxCount(&cdc));
	MICROTEST_ASSERT_TRUE_MESSAGE(mockReceiveArmed[2], "endpoint re-armed after packet");

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Read(&cdc, buffer, 3, &read));
	MICROTEST_ASSERT_EQUAL_UINT16(3, read);
	MICROTEST_ASSERT_EQUAL_MEMORY(data, buffer, 3);

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Read(&cdc, buffer, sizeof(buffer), &read));
	MICROTEST_ASSERT_EQUAL_UINT16(2, read);
	MICROTEST_ASSERT_EQUAL_MEMORY(&data[3], buffer, 2);

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Read(&cdc, buffer, sizeof(buffer), &read));
	MICROTEST_ASSERT_EQUAL_UINT16(0, read);
}

static void testReceiveZeroLengthPacket(void){
	hostConfigure();
	hostSendData(NULL, 0);

	MICROTEST_ASSERT_EQUAL_INT(0, eventCount[MICROCDC_EVENT_DATA_RECEIVED]);
	MICROTEST_ASSERT_TRUE(mockReceiveArmed[2]);
}

static void testReceiveFlowControl(void){
	uint8_t  packet[MICROCDC_DATA_ENDPOINT_SIZE];
	uint8_t  buffer[MICROCDC_RX_BUFFER_SIZE];
	uint16_t read     = 0;
	uint16_t packets  = MICROCDC_RX_BUFFER_SIZE / MICROCDC_DATA_ENDPOINT_SIZE;

	hostConfigure();

	for(uint16_t i = 0; i < packets; i++){
		memset(packet, (int)i, sizeof(packet));
		hostSendData(packet, sizeof(packet));
	}
	MICROTEST_ASSERT_EQUAL_UINT16(MICROCDC_RX_BUFFER_SIZE, MicroCDC_GetRxCount(&cdc));
	MICROTEST_ASSERT_TRUE(mockReceiveArmed[2]);

	// Буфер полон: пакет остаётся в rxPacket, конечная точка не перевзводится (хост получает NAK)
	memset(packet, 0xEE, sizeof(packet));
	hostSendData(packet, sizeof(packet));
	MICROTEST_ASSERT_FALSE(mockReceiveArmed[2]);
	MicroCDC_Run(&cdc);
	MICROTEST_ASSERT_FALSE(mockReceiveArmed[2]);

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Read(&cdc, buffer, MICROCDC_DATA_ENDPOINT_SIZE, &read));
	MICROTEST_ASSERT_EQUAL_UINT8(0, buffer[0]);
	MicroCDC_Run(&cdc);

	MICROTEST_ASSERT_TRUE(mockReceiveArmed[2]);
	MICROTEST_ASSERT_EQUAL_UINT16(MICROCDC_RX_BUFFER_SIZE, MicroCDC_GetRxCount(&cdc));

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Read(&cdc, buffer, sizeof(buffer), &read));
	MICROTEST_ASSERT_EQUAL_UINT16(MICROCDC_RX_BUFFER_SIZE, read);
	MICROTEST_ASSERT_EQUAL_UINT8(1, buffer[0]);
	MICROTEST_ASSERT_EQUAL_HEX8(0xEE, buffer[MICROCDC_RX_BUFFER_SIZE - 1]);
}

static void testClearRx(void){
	uint8_t data[4] = {1, 2, 3, 4};

	hostConfigure();
	hostSendData(data, sizeof(data));
	MicroCDC_ClearRx(&cdc);

	MICROTEST_ASSERT_EQUAL_UINT16(0, MicroCDC_GetRxCount(&cdc));
}

static void testReadInvalidArgument(void){
	uint16_t read = 1;

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_INVALID_ARGUMENT, MicroCDC_Read(&cdc, NULL, 1, &read));
	MICROTEST_ASSERT_EQUAL_UINT16(0, read);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Read(&cdc, NULL, 0, NULL));
}

static void testWriteNotConfigured(void){
	uint16_t written = 1;

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_NOT_READY, MicroCDC_WriteString(&cdc, "abc", &written));
	MICROTEST_ASSERT_EQUAL_UINT16(0, written);
}

static void testWriteInvalidArgument(void){
	uint16_t written = 1;

	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_INVALID_ARGUMENT, MicroCDC_Write(&cdc, NULL, 1, &written));
	MICROTEST_ASSERT_EQUAL_UINT16(0, written);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_INVALID_ARGUMENT, MicroCDC_WriteString(&cdc, NULL, &written));
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Write(&cdc, NULL, 0, &written));
	MICROTEST_ASSERT_FALSE(mockTransmit[2].pending);
}

static void testWriteSendsShortPacket(void){
	uint8_t  packet[MICROCDC_DATA_ENDPOINT_SIZE];
	uint16_t written = 0;

	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_WriteString(&cdc, "Hello", &written));
	MICROTEST_ASSERT_EQUAL_UINT16(5, written);
	MICROTEST_ASSERT_FALSE(MicroCDC_IsTxEmpty(&cdc));

	// Пока пакет не забран хостом, новые данные копятся в буфере
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_WriteString(&cdc, ", USB", &written));
	MICROTEST_ASSERT_EQUAL_UINT32(1, mockTransmit[2].count);

	MICROTEST_ASSERT_EQUAL_UINT16(5, hostTakeIn(2, packet));
	MICROTEST_ASSERT_EQUAL_MEMORY("Hello", packet, 5);
	MICROTEST_ASSERT_EQUAL_INT(0, eventCount[MICROCDC_EVENT_DATA_SENT]);

	MICROTEST_ASSERT_EQUAL_UINT16(5, hostTakeIn(2, packet));
	MICROTEST_ASSERT_EQUAL_MEMORY(", USB", packet, 5);
	MICROTEST_ASSERT_FALSE(mockTransmit[2].pending);
	MICROTEST_ASSERT_TRUE(MicroCDC_IsTxEmpty(&cdc));
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_DATA_SENT]);
}

static void testWriteFullPacketSendsZeroLengthPacket(void){
	uint8_t data[MICROCDC_DATA_ENDPOINT_SIZE];

	memset(data, 'x', sizeof(data));
	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Write(&cdc, data, sizeof(data), NULL));
	MICROTEST_ASSERT_EQUAL_UINT16(MICROCDC_DATA_ENDPOINT_SIZE, hostTakeIn(2, NULL));
	MICROTEST_ASSERT_EQUAL_INT(0, eventCount[MICROCDC_EVENT_DATA_SENT]);

	MICROTEST_ASSERT_EQUAL_UINT16(0, hostTakeIn(2, NULL));
	MICROTEST_ASSERT_FALSE(mockTransmit[2].pending);
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_DATA_SENT]);
}

static void testWriteSplitsIntoPackets(void){
	uint8_t data[200];
	uint8_t received[200];
	uint16_t total = 0;

	for(uint16_t i = 0; i < sizeof(data); i++){
		data[i] = (uint8_t)i;
	}
	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Write(&cdc, data, sizeof(data), NULL));

	while(mockTransmit[2].pending){
		uint16_t size = hostTakeIn(2, &received[total]);
		MICROTEST_ASSERT_LESS_OR_EQUAL_UINT16(MICROCDC_DATA_ENDPOINT_SIZE, size);
		total = (uint16_t)(total + size);
	}

	MICROTEST_ASSERT_EQUAL_UINT16(sizeof(data), total);
	MICROTEST_ASSERT_EQUAL_MEMORY(data, received, sizeof(data));
	MICROTEST_ASSERT_EQUAL_UINT32(4, mockTransmit[2].count);
}

static void testWriteBufferFull(void){
	uint8_t  data[MICROCDC_TX_BUFFER_SIZE + MICROCDC_DATA_ENDPOINT_SIZE + 10];
	uint16_t written = 0;

	memset(data, 'y', sizeof(data));
	hostConfigure();

	// Первый пакет сразу уходит в конечную точку и освобождает место в буфере
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Write(&cdc, data, sizeof(data), &written));
	MICROTEST_ASSERT_EQUAL_UINT16(MICROCDC_TX_BUFFER_SIZE, written);
	MICROTEST_ASSERT_EQUAL_UINT16(MICROCDC_DATA_ENDPOINT_SIZE, MicroCDC_GetTxFree(&cdc));

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Write(&cdc, data, sizeof(data), &written));
	MICROTEST_ASSERT_EQUAL_UINT16(MICROCDC_DATA_ENDPOINT_SIZE, written);

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_BUSY, MicroCDC_Write(&cdc, data, 1, &written));
	MICROTEST_ASSERT_EQUAL_UINT16(0, written);
}

static void testClearTx(void){
	uint8_t data[100];

	memset(data, 'z', sizeof(data));
	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_Write(&cdc, data, sizeof(data), NULL));
	MicroCDC_ClearTx(&cdc);
	MICROTEST_ASSERT_EQUAL_UINT16(MICROCDC_TX_BUFFER_SIZE, MicroCDC_GetTxFree(&cdc));

	// Уже отправленный полный пакет завершается ZLP
	MICROTEST_ASSERT_EQUAL_UINT16(MICROCDC_DATA_ENDPOINT_SIZE, hostTakeIn(2, NULL));
	MICROTEST_ASSERT_EQUAL_UINT16(0, hostTakeIn(2, NULL));
	MICROTEST_ASSERT_TRUE(MicroCDC_IsTxEmpty(&cdc));
}

static void testTransmitBusyRetriedInRun(void){
	hostConfigure();

	mockDataTransmitResult = MICROCDC_RESULT_BUSY;
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_WriteString(&cdc, "abc", NULL));
	MICROTEST_ASSERT_FALSE(mockTransmit[2].pending);
	MICROTEST_ASSERT_EQUAL_INT(0, errorCount);

	mockDataTransmitResult = MICROCDC_RESULT_OK;
	MicroCDC_Run(&cdc);
	MICROTEST_ASSERT_EQUAL_UINT16(3, hostTakeIn(2, NULL));
}

static void testTransmitFailureReportsError(void){
	hostConfigure();

	mockDataTransmitResult = MICROCDC_RESULT_ERROR_HARDWARE;
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_WriteString(&cdc, "abc", NULL));
	MICROTEST_ASSERT_EQUAL_INT(1, errorCount);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_HARDWARE, lastError);
}
//-----Data-----



//-----Halt, suspend, overflow-----
static void testEndpointHaltIn(void){
	uint8_t buffer[2];

	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(TEST_REQUEST_ENDPOINT_OUT, 0x03, 0, 0x82));
	MICROTEST_ASSERT_TRUE(mockStall[endpointIndex(0x82)]);
	MICROTEST_ASSERT_EQUAL_INT(2, hostControlIn(TEST_REQUEST_ENDPOINT_IN, 0x00, 0, 0x82, 2, buffer));
	MICROTEST_ASSERT_EQUAL_HEX8(0x01, buffer[0]);

	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_OK, MicroCDC_WriteString(&cdc, "abc", NULL));
	MICROTEST_ASSERT_FALSE(mockTransmit[2].pending);

	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(TEST_REQUEST_ENDPOINT_OUT, 0x01, 0, 0x82));
	MICROTEST_ASSERT_FALSE(mockStall[endpointIndex(0x82)]);
	MICROTEST_ASSERT_EQUAL_UINT16(3, hostTakeIn(2, NULL));

	MICROTEST_ASSERT_EQUAL_INT(2, hostControlIn(TEST_REQUEST_ENDPOINT_IN, 0x00, 0, 0x82, 2, buffer));
	MICROTEST_ASSERT_EQUAL_HEX8(0x00, buffer[0]);
}

static void testEndpointHaltOut(void){
	uint8_t data[2] = {1, 2};

	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(TEST_REQUEST_ENDPOINT_OUT, 0x03, 0, 0x02));
	MICROTEST_ASSERT_TRUE(mockStall[endpointIndex(0x02)]);
	MICROTEST_ASSERT_EQUAL_INT(0, hostControlNoData(TEST_REQUEST_ENDPOINT_OUT, 0x01, 0, 0x02));
	MICROTEST_ASSERT_FALSE(mockStall[endpointIndex(0x02)]);

	hostSendData(data, sizeof(data));
	MICROTEST_ASSERT_EQUAL_UINT16(2, MicroCDC_GetRxCount(&cdc));
}

static void testEndpointRequestsInvalid(void){
	uint8_t buffer[2];

	hostConfigure();

	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlNoData(TEST_REQUEST_ENDPOINT_OUT, 0x03, 0, 0x83));
	MICROTEST_ASSERT_EQUAL_INT(TEST_STALL, hostControlNoData(TEST_REQUEST_ENDPOINT_OUT, 0x03, 1, 0x82));
	MICROTEST_ASSERT_EQUAL_INT(2, hostControlIn(TEST_REQUEST_ENDPOINT_IN, 0x00, 0, 0x80, 2, buffer));
}

static void testSuspendResume(void){
	hostConfigure();
	hostSetControlLineState(MICROCDC_CONTROL_LINE_DTR);

	MicroCDC_SuspendFromISR(&cdc);
	MicroCDC_SuspendFromISR(&cdc);
	MicroCDC_Run(&cdc);
	MICROTEST_ASSERT_TRUE(MicroCDC_IsSuspended(&cdc));
	MICROTEST_ASSERT_FALSE(MicroCDC_IsConnected(&cdc));
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_SUSPEND]);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_NOT_READY, MicroCDC_SendSerialState(&cdc, 0));

	MicroCDC_ResumeFromISR(&cdc);
	MicroCDC_Run(&cdc);
	MICROTEST_ASSERT_FALSE(MicroCDC_IsSuspended(&cdc));
	MICROTEST_ASSERT_TRUE(MicroCDC_IsConnected(&cdc));
	MICROTEST_ASSERT_EQUAL_INT(1, eventCount[MICROCDC_EVENT_RESUME]);
}

static void testEventQueueOverflow(void){
	hostReset();

	for(uint16_t i = 0; i < (MICROCDC_EVENT_QUEUE_SIZE + 3); i++){
		MicroCDC_SuspendFromISR(&cdc);
	}
	MicroCDC_Run(&cdc);
	MicroCDC_Run(&cdc);

	MICROTEST_ASSERT_EQUAL_INT(1, errorCount);
	MICROTEST_ASSERT_EQUAL_INT(MICROCDC_RESULT_ERROR_OVERFLOW, lastError);
	MICROTEST_ASSERT_TRUE(MicroCDC_IsSuspended(&cdc));
}
//-----Halt, suspend, overflow-----

int main(void){
	MICROTEST_BEGIN();

	MICROTEST_RUN_TEST(testStartConnects);
	MICROTEST_RUN_TEST(testStartValidatesConfig);
	MICROTEST_RUN_TEST(testDefaultLineCoding);
	MICROTEST_RUN_TEST(testStopUnconfiguresAndCloses);
	MICROTEST_RUN_TEST(testEventsIgnoredWhenStopped);

	MICROTEST_RUN_TEST(testResetOpensEndpoint0);
	MICROTEST_RUN_TEST(testDeviceDescriptor);
	MICROTEST_RUN_TEST(testConfigurationDescriptor);
	MICROTEST_RUN_TEST(testSelfPoweredAttributes);
	MICROTEST_RUN_TEST(testStringDescriptors);
	MICROTEST_RUN_TEST(testSetAddress);
	MICROTEST_RUN_TEST(testSetConfigurationRequiresAddress);
	MICROTEST_RUN_TEST(testSetConfigurationOpensEndpoints);
	MICROTEST_RUN_TEST(testSetConfigurationZeroUnconfigures);
	MICROTEST_RUN_TEST(testOpenEndpointFailureReportsError);
	MICROTEST_RUN_TEST(testBusResetUnconfigures);
	MICROTEST_RUN_TEST(testUnknownRequestStalls);

	MICROTEST_RUN_TEST(testLineCodingRoundTrip);
	MICROTEST_RUN_TEST(testLineCodingLargeBaudRate);
	MICROTEST_RUN_TEST(testLineCodingInvalidStalls);
	MICROTEST_RUN_TEST(testControlLineState);
	MICROTEST_RUN_TEST(testSendBreak);
	MICROTEST_RUN_TEST(testSerialStateNotification);

	MICROTEST_RUN_TEST(testReceiveData);
	MICROTEST_RUN_TEST(testReceiveZeroLengthPacket);
	MICROTEST_RUN_TEST(testReceiveFlowControl);
	MICROTEST_RUN_TEST(testClearRx);
	MICROTEST_RUN_TEST(testReadInvalidArgument);
	MICROTEST_RUN_TEST(testWriteNotConfigured);
	MICROTEST_RUN_TEST(testWriteInvalidArgument);
	MICROTEST_RUN_TEST(testWriteSendsShortPacket);
	MICROTEST_RUN_TEST(testWriteFullPacketSendsZeroLengthPacket);
	MICROTEST_RUN_TEST(testWriteSplitsIntoPackets);
	MICROTEST_RUN_TEST(testWriteBufferFull);
	MICROTEST_RUN_TEST(testClearTx);
	MICROTEST_RUN_TEST(testTransmitBusyRetriedInRun);
	MICROTEST_RUN_TEST(testTransmitFailureReportsError);

	MICROTEST_RUN_TEST(testEndpointHaltIn);
	MICROTEST_RUN_TEST(testEndpointHaltOut);
	MICROTEST_RUN_TEST(testEndpointRequestsInvalid);
	MICROTEST_RUN_TEST(testSuspendResume);
	MICROTEST_RUN_TEST(testEventQueueOverflow);

	return (int)MICROTEST_END();
}
