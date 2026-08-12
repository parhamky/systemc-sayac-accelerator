SHELL := /bin/bash

BUILD_DIR ?= build
DATA_DIR ?= data
RESULT_DIR ?= results
WORK_DIR ?= $(BUILD_DIR)/work
CMAKE_ARGS ?=

PHASE2_FILTER_EXE := $(BUILD_DIR)/phase2_filter_system
PHASE3_FILTER_EXE := $(BUILD_DIR)/filter
PHASE2_DOUBLE_EXE := $(BUILD_DIR)/phase2_double_speed_system
PHASE3_DOUBLE_EXE := $(BUILD_DIR)/double_speed
PHASE2_HALF_EXE := $(BUILD_DIR)/phase2_half_speed_system
PHASE3_HALF_EXE := $(BUILD_DIR)/half_speed
WAV_TO_TXT := $(BUILD_DIR)/wav_to_txt
TXT_TO_WAV := $(BUILD_DIR)/txt_to_wav
REFERENCE := $(BUILD_DIR)/fir_filter_reference

INPUT_WAV := $(DATA_DIR)/noisy.wav
COEFFICIENTS := $(DATA_DIR)/coefficients.txt
INPUT_TXT := $(WORK_DIR)/noisy.txt
PHASE2_CLEAN := $(WORK_DIR)/clean_phase2.txt
PHASE3_CLEAN := $(RESULT_DIR)/clean.txt
PHASE2_2X := $(WORK_DIR)/clean_phase2_2x.txt
PHASE3_2X := $(RESULT_DIR)/clean_2x.txt
PHASE2_HALF := $(WORK_DIR)/clean_phase2_0_5x.txt
PHASE3_HALF := $(RESULT_DIR)/clean_0_5x.txt
REFERENCE_CLEAN := $(WORK_DIR)/filtered_reference.txt

.PHONY: all configure build phase2 phase3 software tools input prepare \
	phase2-filter phase2-double phase2-half \
	phase3-filter phase3-double phase3-half simulate outputs audio reference \
	unit-tests integration-tests equivalence-tests regression test clean

all: build

configure:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release $(CMAKE_ARGS)

build: configure
	cmake --build $(BUILD_DIR) --parallel

phase2: configure
	cmake --build $(BUILD_DIR) --parallel --target phase2

phase3: configure
	cmake --build $(BUILD_DIR) --parallel --target phase3

software: configure
	cmake --build $(BUILD_DIR) --parallel --target processor_programs

tools: configure
	cmake --build $(BUILD_DIR) --parallel --target project_tools

input: tools
	cmake -E make_directory $(WORK_DIR) $(RESULT_DIR)
	$(WAV_TO_TXT) $(INPUT_WAV) $(INPUT_TXT)
	test "$$(wc -l < $(INPUT_TXT))" -eq 22050

prepare: input

phase2-filter: phase2 input
	@$(PHASE2_FILTER_EXE) $(INPUT_TXT) $(COEFFICIENTS) \
		$(PHASE2_CLEAN) $(WORK_DIR)/phase2_filter_summary.txt > /dev/null 2>&1

phase3-filter: phase3 input
	$(PHASE3_FILTER_EXE) $(INPUT_TXT) $(COEFFICIENTS) \
		$(PHASE3_CLEAN) $(WORK_DIR)/phase3_filter_summary.txt \
		$(WORK_DIR)/phase3_filter.trace.csv

phase2-double: phase2-filter
	@$(PHASE2_DOUBLE_EXE) $(PHASE2_CLEAN) $(PHASE2_2X) \
		$(WORK_DIR)/phase2_double_summary.txt > /dev/null 2>&1

phase3-double: phase3-filter
	$(PHASE3_DOUBLE_EXE) $(PHASE3_CLEAN) $(PHASE3_2X) \
		$(WORK_DIR)/phase3_double_summary.txt \
		$(WORK_DIR)/phase3_double.trace.csv

phase2-half: phase2-filter
	@$(PHASE2_HALF_EXE) $(PHASE2_CLEAN) $(PHASE2_HALF) \
		$(WORK_DIR)/phase2_half_summary.txt > /dev/null 2>&1

phase3-half: phase3-filter
	$(PHASE3_HALF_EXE) $(PHASE3_CLEAN) $(PHASE3_HALF) \
		$(WORK_DIR)/phase3_half_summary.txt \
		$(WORK_DIR)/phase3_half.trace.csv

simulate: phase2-double phase2-half phase3-double phase3-half

outputs: simulate
	cmp -s $(PHASE2_CLEAN) $(PHASE3_CLEAN)
	cmp -s $(PHASE2_2X) $(PHASE3_2X)
	cmp -s $(PHASE2_HALF) $(PHASE3_HALF)
	$(TXT_TO_WAV) $(PHASE3_CLEAN) $(RESULT_DIR)/clean.wav 44100
	$(TXT_TO_WAV) $(PHASE3_2X) $(RESULT_DIR)/clean_2x.wav 44100
	$(TXT_TO_WAV) $(PHASE3_HALF) $(RESULT_DIR)/clean_0_5x.wav 44100

audio: outputs

reference: input
	$(REFERENCE) $(INPUT_TXT) $(COEFFICIENTS) $(REFERENCE_CLEAN)

unit-tests: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure -L unit

integration-tests: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure -L integration

equivalence-tests: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure -L equivalence

regression: build outputs reference
	ctest --test-dir $(BUILD_DIR) --output-on-failure
	cmp -s $(PHASE3_CLEAN) $(REFERENCE_CLEAN)
	test "$$(wc -l < $(INPUT_TXT))" -eq 22050
	test "$$(wc -l < $(PHASE3_CLEAN))" -eq 22050
	test "$$(wc -l < $(PHASE3_2X))" -eq 11025
	test "$$(wc -l < $(PHASE3_HALF))" -eq 44100
	$(WAV_TO_TXT) $(RESULT_DIR)/clean.wav $(WORK_DIR)/clean_from_wav.txt
	$(WAV_TO_TXT) $(RESULT_DIR)/clean_2x.wav $(WORK_DIR)/clean_2x_from_wav.txt
	$(WAV_TO_TXT) $(RESULT_DIR)/clean_0_5x.wav \
		$(WORK_DIR)/clean_0_5x_from_wav.txt 1.0
	cmp -s $(PHASE3_CLEAN) $(WORK_DIR)/clean_from_wav.txt
	cmp -s $(PHASE3_2X) $(WORK_DIR)/clean_2x_from_wav.txt
	cmp -s $(PHASE3_HALF) $(WORK_DIR)/clean_0_5x_from_wav.txt
	@echo "[regression] PASS: 0.5-second input, in-place workloads, exact Phase 2/3 equality, and WAV outputs verified"

test: regression

clean:
	cmake -E remove_directory $(BUILD_DIR)
