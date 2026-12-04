CXX ?= clang++
CXXFLAGS ?= -g -O3 -Wall -Wextra -std=c++17

TARGET = toy
FRONTEND = src/lexer.cpp src/parser.cpp src/ast.cpp
SRC = toy.cpp $(FRONTEND)
HEADERS = src/lexer.h src/parser.h src/ast.h
LEXER_TEST = build/lexer-test
PARSER_TEST = build/parser-test

all: $(TARGET)

$(TARGET): $(SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

$(LEXER_TEST): tests/lexer_test.cpp src/lexer.cpp src/lexer.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/lexer_test.cpp src/lexer.cpp -o $(LEXER_TEST)

$(PARSER_TEST): tests/parser_test.cpp $(FRONTEND) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/parser_test.cpp $(FRONTEND) -o $(PARSER_TEST)

test: $(LEXER_TEST) $(PARSER_TEST)
	./$(LEXER_TEST)
	./$(PARSER_TEST)

# Retained for subsequent chapters that require LLVM libraries.
llvm-ch3: $(SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(shell llvm-config --cxxflags) $(SRC) $(shell llvm-config --ldflags --system-libs --libs core) -o $(TARGET)

llvm-ch4: $(SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(shell llvm-config --cxxflags) $(SRC) $(shell llvm-config --ldflags --system-libs --libs core orcjit native) -o $(TARGET)

format:
	clang-format -i $(SRC) $(HEADERS) tests/lexer_test.cpp tests/parser_test.cpp

clean:
	rm -f $(TARGET) $(LEXER_TEST) $(PARSER_TEST) *.o *.ll *.s *.bc

.PHONY: all test llvm-ch3 llvm-ch4 format clean
