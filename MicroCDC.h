#ifndef MICROCDC_H_
#define MICROCDC_H_

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifndef MICROCDC_ENDPOINT0_SIZE
#define MICROCDC_ENDPOINT0_SIZE                 64
#endif

#ifndef MICROCDC_DATA_ENDPOINT_SIZE
#define MICROCDC_DATA_ENDPOINT_SIZE             64
#endif

#ifndef MICROCDC_NOTIFICATION_ENDPOINT_SIZE
#define MICROCDC_NOTIFICATION_ENDPOINT_SIZE     16
#endif

#ifndef MICROCDC_NOTIFICATION_INTERVAL_MS
#define MICROCDC_NOTIFICATION_INTERVAL_MS       16
#endif

#ifndef MICROCDC_RX_BUFFER_SIZE
#define MICROCDC_RX_BUFFER_SIZE                 256
#endif

#ifndef MICROCDC_TX_BUFFER_SIZE
#define MICROCDC_TX_BUFFER_SIZE                 256
#endif

#ifndef MICROCDC_CONTROL_BUFFER_SIZE
#define MICROCDC_CONTROL_BUFFER_SIZE            128
#endif

#ifndef MICROCDC_EVENT_QUEUE_SIZE
#define MICROCDC_EVENT_QUEUE_SIZE               16
#endif

#define MICROCDC_SETUP_PACKET_SIZE              8

#define MICROCDC_ENDPOINT_NOTIFICATION          0x81
#define MICROCDC_ENDPOINT_DATA_OUT              0x02
#define MICROCDC_ENDPOINT_DATA_IN               0x82

#define MICROCDC_CONTROL_LINE_DTR               0x01
#define MICROCDC_CONTROL_LINE_RTS               0x02

#define MICROCDC_SERIAL_STATE_DCD               0x0001
#define MICROCDC_SERIAL_STATE_DSR               0x0002
#define MICROCDC_SERIAL_STATE_BREAK             0x0004
#define MICROCDC_SERIAL_STATE_RING              0x0008
#define MICROCDC_SERIAL_STATE_FRAMING_ERROR     0x0010
#define MICROCDC_SERIAL_STATE_PARITY_ERROR      0x0020
#define MICROCDC_SERIAL_STATE_OVERRUN           0x0040

enum MicroCDC_Result{
	MICROCDC_RESULT_OK = 0,
	MICROCDC_RESULT_BUSY,
	MICROCDC_RESULT_ERROR_INVALID_ARGUMENT,
	MICROCDC_RESULT_ERROR_NOT_READY,
	MICROCDC_RESULT_ERROR_HARDWARE,
	MICROCDC_RESULT_ERROR_OVERFLOW
};

enum MicroCDC_Event{
	MICROCDC_EVENT_RESET,
	MICROCDC_EVENT_CONFIGURED,
	MICROCDC_EVENT_UNCONFIGURED,
	MICROCDC_EVENT_SUSPEND,
	MICROCDC_EVENT_RESUME,
	MICROCDC_EVENT_LINE_CODING_CHANGED,
	MICROCDC_EVENT_CONTROL_LINE_STATE_CHANGED,
	MICROCDC_EVENT_BREAK,
	MICROCDC_EVENT_DATA_RECEIVED,
	MICROCDC_EVENT_DATA_SENT
};

enum MicroCDC_State{
	MICROCDC_STATE_STOPPED,
	MICROCDC_STATE_POWERED,
	MICROCDC_STATE_DEFAULT,
	MICROCDC_STATE_ADDRESSED,
	MICROCDC_STATE_CONFIGURED
};

enum MicroCDC_StopBits{
	MICROCDC_STOP_BITS_1   = 0,
	MICROCDC_STOP_BITS_1_5 = 1,
	MICROCDC_STOP_BITS_2   = 2
};

enum MicroCDC_Parity{
	MICROCDC_PARITY_NONE  = 0,
	MICROCDC_PARITY_ODD   = 1,
	MICROCDC_PARITY_EVEN  = 2,
	MICROCDC_PARITY_MARK  = 3,
	MICROCDC_PARITY_SPACE = 4
};

enum MicroCDC_EndpointType{
	MICROCDC_ENDPOINT_TYPE_CONTROL   = 0,
	MICROCDC_ENDPOINT_TYPE_BULK      = 2,
	MICROCDC_ENDPOINT_TYPE_INTERRUPT = 3
};

enum MicroCDC_HardwareEvent{
	MICROCDC_HARDWARE_EVENT_RESET,
	MICROCDC_HARDWARE_EVENT_SETUP,
	MICROCDC_HARDWARE_EVENT_DATA_IN,
	MICROCDC_HARDWARE_EVENT_DATA_OUT,
	MICROCDC_HARDWARE_EVENT_SUSPEND,
	MICROCDC_HARDWARE_EVENT_RESUME
};

enum MicroCDC_ControlStage{
	MICROCDC_CONTROL_STAGE_IDLE,
	MICROCDC_CONTROL_STAGE_DATA_IN,
	MICROCDC_CONTROL_STAGE_DATA_OUT,
	MICROCDC_CONTROL_STAGE_STATUS_IN,
	MICROCDC_CONTROL_STAGE_STATUS_OUT
};

typedef enum MicroCDC_Result        MicroCDC_Result_et;
typedef enum MicroCDC_Event         MicroCDC_Event_et;
typedef enum MicroCDC_State         MicroCDC_State_et;
typedef enum MicroCDC_StopBits      MicroCDC_StopBits_et;
typedef enum MicroCDC_Parity        MicroCDC_Parity_et;
typedef enum MicroCDC_EndpointType  MicroCDC_EndpointType_et;
typedef enum MicroCDC_HardwareEvent MicroCDC_HardwareEvent_et;
typedef enum MicroCDC_ControlStage  MicroCDC_ControlStage_et;

typedef struct MicroCDC_Config             MicroCDC_Config_st;
typedef struct MicroCDC_LineCoding         MicroCDC_LineCoding_st;
typedef struct MicroCDC_Descriptor         MicroCDC_Descriptor_st;
typedef struct MicroCDC_SetupPacket        MicroCDC_SetupPacket_st;
typedef struct MicroCDC_Control            MicroCDC_Control_st;
typedef struct MicroCDC_RingBuffer         MicroCDC_RingBuffer_st;
typedef struct MicroCDC_HardwareEventEntry MicroCDC_HardwareEventEntry_st;
typedef struct MicroCDC                    MicroCDC_st;

//-----Hardware-----
typedef MicroCDC_Result_et (*MicroCDC_SetConnection)(MicroCDC_st* _microCdc, bool _connected);
typedef void               (*MicroCDC_SetAddress)(MicroCDC_st* _microCdc, uint8_t _address);
typedef MicroCDC_Result_et (*MicroCDC_OpenEndpoint)(MicroCDC_st* _microCdc, uint8_t _endpointAddress, MicroCDC_EndpointType_et _type, uint16_t _maxPacketSize);
typedef void               (*MicroCDC_CloseEndpoint)(MicroCDC_st* _microCdc, uint8_t _endpointAddress);
typedef MicroCDC_Result_et (*MicroCDC_Transmit)(MicroCDC_st* _microCdc, uint8_t _endpointAddress, const uint8_t* _data, uint16_t _size);
typedef MicroCDC_Result_et (*MicroCDC_Receive)(MicroCDC_st* _microCdc, uint8_t _endpointAddress, uint8_t* _buffer, uint16_t _size);
typedef uint16_t           (*MicroCDC_GetReceivedSize)(MicroCDC_st* _microCdc, uint8_t _endpointAddress);
typedef void               (*MicroCDC_SetStall)(MicroCDC_st* _microCdc, uint8_t _endpointAddress, bool _stall);
//-----Hardware-----

//-----Callbacks-----
typedef void               (*MicroCDC_EventCallback)(MicroCDC_st* _microCdc, MicroCDC_Event_et _event);
typedef void               (*MicroCDC_ErrorCallback)(MicroCDC_st* _microCdc, MicroCDC_Result_et _result);
//-----Callbacks-----

struct MicroCDC_Config{
	uint16_t    vendorId;
	uint16_t    productId;
	uint16_t    deviceVersionBcd;
	const char* manufacturer;
	const char* product;
	const char* serialNumber;
	uint16_t    maxPowerMa;
	bool        selfPowered;
};

struct MicroCDC_LineCoding{
	uint32_t             baudRate;
	MicroCDC_StopBits_et stopBits;
	MicroCDC_Parity_et   parity;
	uint8_t              dataBits;
};

struct MicroCDC_Descriptor{
	MicroCDC_SetConnection   setConnection;
	MicroCDC_SetAddress      setAddress;
	MicroCDC_OpenEndpoint    openEndpoint;
	MicroCDC_CloseEndpoint   closeEndpoint;
	MicroCDC_Transmit        transmit;
	MicroCDC_Receive         receive;
	MicroCDC_GetReceivedSize getReceivedSize;
	MicroCDC_SetStall        setStall;
	MicroCDC_EventCallback   eventCallback;
	MicroCDC_ErrorCallback   errorCallback;
	void*                    context;
};

struct MicroCDC_SetupPacket{
	uint8_t  requestType;
	uint8_t  request;
	uint16_t value;
	uint16_t index;
	uint16_t length;
};

struct MicroCDC_Control{
	MicroCDC_SetupPacket_st  setup;
	const uint8_t*           data;
	uint16_t                 remaining;
	uint16_t                 transferred;
	bool                     zeroLengthPacket;
	MicroCDC_ControlStage_et stage;
};

struct MicroCDC_RingBuffer{
	uint16_t head;
	uint16_t tail;
	uint16_t count;
};

struct MicroCDC_HardwareEventEntry{
	MicroCDC_HardwareEvent_et type;
	uint8_t                   endpointNumber;
	uint8_t                   setup[MICROCDC_SETUP_PACKET_SIZE];
};

struct MicroCDC{
	MicroCDC_Descriptor_st                  descriptor;

	const MicroCDC_Config_st*               config;
	MicroCDC_State_et                       state;
	bool                                    suspended;
	MicroCDC_Control_st                     control;
	uint8_t                                 controlBuffer[MICROCDC_CONTROL_BUFFER_SIZE];

	MicroCDC_LineCoding_st                  lineCoding;
	uint8_t                                 controlLineState;
	uint16_t                                breakDurationMs;

	MicroCDC_RingBuffer_st                  rx;
	uint8_t                                 rxBuffer[MICROCDC_RX_BUFFER_SIZE];
	uint8_t                                 rxPacket[MICROCDC_DATA_ENDPOINT_SIZE];
	bool                                    rxArmed;
	bool                                    rxPending;
	uint16_t                                rxPacketSize;
	bool                                    rxHalted;

	MicroCDC_RingBuffer_st                  tx;
	uint8_t                                 txBuffer[MICROCDC_TX_BUFFER_SIZE];
	uint8_t                                 txPacket[MICROCDC_DATA_ENDPOINT_SIZE];
	uint16_t                                txPacketSize;
	bool                                    txBusy;
	bool                                    txHalted;

	uint8_t                                 notificationPacket[MICROCDC_NOTIFICATION_ENDPOINT_SIZE];
	bool                                    notificationBusy;
	bool                                    notificationHalted;

	volatile MicroCDC_HardwareEventEntry_st eventQueue[MICROCDC_EVENT_QUEUE_SIZE];
	volatile uint8_t                        eventQueueHead;
	volatile uint8_t                        eventQueueTail;
	volatile uint8_t                        eventDropCount;
	uint8_t                                 eventDropCountHandled;
};

#ifdef __cplusplus
extern "C" {
#endif

void                   MicroCDC_Init(MicroCDC_st* _microCdc, MicroCDC_Descriptor_st* _descriptor);
void                   MicroCDC_Run(MicroCDC_st* _microCdc);

MicroCDC_Result_et     MicroCDC_Start(MicroCDC_st* _microCdc, const MicroCDC_Config_st* _config);
void                   MicroCDC_Stop(MicroCDC_st* _microCdc);

void                   MicroCDC_SetEventCallback(MicroCDC_st* _microCdc, MicroCDC_EventCallback _callback, void* _context);
void                   MicroCDC_SetErrorCallback(MicroCDC_st* _microCdc, MicroCDC_ErrorCallback _callback, void* _context);

bool                   MicroCDC_IsConfigured(MicroCDC_st* _microCdc);
bool                   MicroCDC_IsSuspended(MicroCDC_st* _microCdc);
bool                   MicroCDC_IsConnected(MicroCDC_st* _microCdc);
MicroCDC_LineCoding_st MicroCDC_GetLineCoding(MicroCDC_st* _microCdc);
uint8_t                MicroCDC_GetControlLineState(MicroCDC_st* _microCdc);
uint16_t               MicroCDC_GetBreakDuration(MicroCDC_st* _microCdc);

MicroCDC_Result_et     MicroCDC_Write(MicroCDC_st* _microCdc, const uint8_t* _data, uint16_t _size, uint16_t* _written);
MicroCDC_Result_et     MicroCDC_WriteString(MicroCDC_st* _microCdc, const char* _string, uint16_t* _written);
MicroCDC_Result_et     MicroCDC_Read(MicroCDC_st* _microCdc, uint8_t* _buffer, uint16_t _size, uint16_t* _read);
uint16_t               MicroCDC_GetRxCount(MicroCDC_st* _microCdc);
uint16_t               MicroCDC_GetTxFree(MicroCDC_st* _microCdc);
bool                   MicroCDC_IsTxEmpty(MicroCDC_st* _microCdc);
void                   MicroCDC_ClearRx(MicroCDC_st* _microCdc);
void                   MicroCDC_ClearTx(MicroCDC_st* _microCdc);
MicroCDC_Result_et     MicroCDC_SendSerialState(MicroCDC_st* _microCdc, uint16_t _serialState);

void                   MicroCDC_ResetFromISR(MicroCDC_st* _microCdc);
void                   MicroCDC_SetupFromISR(MicroCDC_st* _microCdc, const uint8_t* _setup);
void                   MicroCDC_DataInFromISR(MicroCDC_st* _microCdc, uint8_t _endpointNumber);
void                   MicroCDC_DataOutFromISR(MicroCDC_st* _microCdc, uint8_t _endpointNumber);
void                   MicroCDC_SuspendFromISR(MicroCDC_st* _microCdc);
void                   MicroCDC_ResumeFromISR(MicroCDC_st* _microCdc);

#ifdef __cplusplus
}
#endif

#endif
