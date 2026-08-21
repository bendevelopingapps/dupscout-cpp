CXX ?= c++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wpedantic -pthread
BUILD_DIR := build

.PHONY: all test clean

all: $(BUILD_DIR)/dupscout

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/dupscout: src/main.cpp src/dupscout.cpp src/dupscout.hpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -Isrc src/main.cpp src/dupscout.cpp -o $@

$(BUILD_DIR)/test_dupscout: tests/test_dupscout.cpp src/dupscout.cpp src/dupscout.hpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -Isrc tests/test_dupscout.cpp src/dupscout.cpp -o $@

test: $(BUILD_DIR)/test_dupscout
	./$(BUILD_DIR)/test_dupscout

clean:
	rm -rf $(BUILD_DIR)
