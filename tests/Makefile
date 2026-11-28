CC       := gcc
CXX      := g++
BUILD    ?= build
CFLAGS   := -std=c99 -Wall -Wextra -Wpedantic -Wshadow -Werror -g
LDLIBS   := -lMicroTest -lm
INCLUDES := -I.. -I../Examples/STM32F103/Applications/Device

.PHONY: all test clean

all: test

test: $(BUILD)/TestMicroCDC $(BUILD)/MicroCDC.o $(BUILD)/Device.o $(BUILD)/HeaderCpp.ok
	$(BUILD)/TestMicroCDC

$(BUILD)/TestMicroCDC: TestMicroCDC.c ../MicroCDC.c ../MicroCDC.h | $(BUILD)
	$(CC) $(CFLAGS) $(INCLUDES) TestMicroCDC.c ../MicroCDC.c $(LDLIBS) -o $@

# Библиотека должна собираться без предупреждений и с -Wconversion
$(BUILD)/MicroCDC.o: ../MicroCDC.c ../MicroCDC.h | $(BUILD)
	$(CC) $(CFLAGS) -Wconversion $(INCLUDES) -c $< -o $@

# Пример приложения собирается на хосте: он не зависит от HAL
$(BUILD)/Device.o: ../Examples/STM32F103/Applications/Device/Device.c ../MicroCDC.h | $(BUILD)
	$(CC) $(CFLAGS) -Wconversion $(INCLUDES) -c $< -o $@

# Заголовок должен компилироваться в C++
$(BUILD)/HeaderCpp.ok: ../MicroCDC.h | $(BUILD)
	echo '#include "MicroCDC.h"' | $(CXX) -std=c++11 -Wall -Wextra -Werror -x c++ -fsyntax-only $(INCLUDES) -
	touch $@

$(BUILD):
	mkdir -p $@

clean:
	rm -rf $(BUILD)
