# FCP HOMER
#   make          build/homer (riga di comando)
#   make test     prove del motore
#   make clean

UNAME := $(shell uname)
ifeq ($(UNAME),Darwin)
ARCHS ?= -arch arm64 -arch x86_64
MINOS ?= -mmacosx-version-min=11.0
endif

CXX      ?= clang++
CXXFLAGS := $(ARCHS) $(MINOS) -O2 -Wall -Wextra -std=c++17 -Iengine/include
BUILD    := build

ENGINE_SRC := $(wildcard engine/src/*.cpp)
ENGINE_HDR := $(wildcard engine/include/homer/*.h)

.PHONY: all test clean presets

all: presets $(BUILD)/homer

# preset di fabbrica: presets.json -> engine/include/homer/Presets.h e ui/presets-data.js
presets: engine/include/homer/Presets.h ui/presets-data.js
engine/include/homer/Presets.h ui/presets-data.js: presets.json tools/gen-presets.py engine/src/Homer.cpp
	python3 -I tools/gen-presets.py

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/homer: tools/homer.cpp $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ tools/homer.cpp $(ENGINE_SRC)

$(BUILD)/homer_test: tests/homer_test.cpp $(ENGINE_SRC) $(ENGINE_HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ tests/homer_test.cpp $(ENGINE_SRC)

test: presets $(BUILD)/homer_test
	./$(BUILD)/homer_test

clean:
	rm -rf $(BUILD)

include plugin/plugin.mk
