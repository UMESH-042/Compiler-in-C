CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2
CPPFLAGS += -Isrc
BUILD := build
BIN := $(BUILD)/ccompiler
CORE := src/lexer.cpp src/parser.cpp src/ast.cpp
HEADERS := $(wildcard src/*.hpp)

.PHONY: all test clean
all: $(BIN)

$(BIN): src/main.cpp $(CORE) $(HEADERS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/main.cpp $(CORE) -o $@

$(BUILD)/frontend_tests: tests/frontend_tests.cpp $(CORE) $(HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/frontend_tests.cpp $(CORE) -o $@

$(BIN): | $(BUILD)
$(BUILD):
	mkdir -p $(BUILD)

test: $(BIN) $(BUILD)/frontend_tests
	./$(BUILD)/frontend_tests
	./$(BIN) tests/test.c --ast
	./$(BIN) tests/sample1.c --ast
	! ./$(BIN) tests/sample2.c --ast

clean:
	rm -rf $(BUILD)
