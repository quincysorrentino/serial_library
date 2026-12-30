CXX      := g++
CXXFLAGS := -std=c++23 -Wall -Wextra
# lets files include from the project root, and tracks which headers each file uses
CPPFLAGS := -I. -MMD -MP
GTEST    := $(shell brew --prefix googletest)

BUILD := build
SRCS  := COBS/COBSEncode.cpp COBS/FrameReader/FrameReader.cpp Packet/Packet.cpp Packet/CRCUtils/CRC.cpp SerialPort/SerialPort.cpp
# every .cpp file in tests/ is picked up automatically
TESTS := $(wildcard tests/*.cpp)

OBJS      := $(SRCS:%.cpp=$(BUILD)/%.o)
TEST_OBJS := $(TESTS:%.cpp=$(BUILD)/%.o)
TEST_BIN  := $(BUILD)/run_tests

.PHONY: all test clean

all: $(TEST_BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	rm -rf $(BUILD)

$(TEST_BIN): $(OBJS) $(TEST_OBJS)
	$(CXX) $^ -o $@ -L$(GTEST)/lib -lgtest_main -lgtest -pthread

# only the tests need the googletest headers
$(TEST_OBJS): CPPFLAGS += -I$(GTEST)/include

$(BUILD)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

-include $(OBJS:.o=.d) $(TEST_OBJS:.o=.d)
