CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2
CPPFLAGS += -Isrc
BUILD := build
BIN := $(BUILD)/cppcompiler
BACKEND := src/semantic.cpp src/ir.cpp src/x86.cpp src/image.cpp
CORE := src/preprocess.cpp src/lexer.cpp src/parser.cpp src/ast.cpp
HEADERS := $(wildcard src/*.hpp)

.PHONY: run all test clean
all: $(BIN)

$(BIN): src/main.cpp $(CORE) $(BACKEND) $(HEADERS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/main.cpp $(CORE) $(BACKEND) -o $@

$(BUILD)/frontend_tests: tests/frontend_tests.cpp $(CORE) $(HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/frontend_tests.cpp $(CORE) -o $@

$(BIN): | $(BUILD)
$(BUILD):
	mkdir -p $(BUILD)

run: $(BIN)
	./$(BIN) tests/hello.cpp -o $(BUILD)/hello
	./$(BUILD)/hello

test: $(BIN) $(BUILD)/frontend_tests
	./$(BUILD)/frontend_tests
	./$(BIN) tests/hello.cpp --tokens | grep -q 'SCOPE ::'
	./$(BIN) tests/hello.cpp --ast | grep -q 'Identifier: std::cout'
	./$(BIN) tests/hello.cpp -o $(BUILD)/hello
	test "$$(./$(BUILD)/hello)" = "Answer: 42"
	sh tests/native.sh
	! ./$(BIN) tests/invalid.cpp --ast
	! ./$(BIN) tests/invalid.cpp -o $(BUILD)/invalid
	! ./$(BIN) tests/hello.cpp -o tests/hello.cpp

clean:
	rm -rf $(BUILD)
