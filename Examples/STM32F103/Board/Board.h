#ifndef BOARD_H_
#define BOARD_H_

#include <stddef.h>
#include <stdint.h>
#include "MicroCDC.h"

typedef struct Board Board_st;

struct Board{
	MicroCDC_st usbCdc;
};

#ifdef __cplusplus
extern "C" {
#endif

void Board_Init(Board_st* _board);

#ifdef __cplusplus
}
#endif

#endif
