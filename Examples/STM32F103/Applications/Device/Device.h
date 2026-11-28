#ifndef DEVICE_H_
#define DEVICE_H_

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "MicroCDC.h"

#define DEVICE_ECHO_CHUNK_SIZE  64

enum Device_State{
	DEVICE_STATE_ERROR,
	DEVICE_STATE_WAIT_CONNECTED,
	DEVICE_STATE_ECHO
};

typedef enum Device_State Device_State_et;

typedef struct Device_Descriptor Device_Descriptor_st;
typedef struct Device            Device_st;

struct Device_Descriptor{
	MicroCDC_st* usbCdc;
};

struct Device{
	Device_Descriptor_st descriptor;

	Device_State_et      state;
	bool                 bannerPending;
	uint32_t             usbErrorCount;
};

#ifdef __cplusplus
extern "C" {
#endif

void Device_Init(Device_st* _device, Device_Descriptor_st* _descriptor);
void Device_Run(Device_st* _device);

#ifdef __cplusplus
}
#endif

#endif
