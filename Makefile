CXX ?= clang++
CXXFLAGS ?= -g -O3 -Wall -Wextra -std=c++17
LLVM_CONFIG ?= llvm-config

TARGET = toy
FRONTEND = src/lexer.cpp src/parser.cpp src/ast.cpp
SEMANTIC = src/semantic.cpp
CODEGEN = src/codegen.cpp src/debug_info.cpp
COMPILER = $(FRONTEND) $(SEMANTIC) $(CODEGEN)
BACKEND = src/optimizer.cpp src/jit.cpp src/native.cpp src/object.cpp
SRC = toy.cpp $(COMPILER) $(BACKEND)
HEADERS = src/lexer.h src/parser.h src/ast.h src/semantic.h src/codegen.h src/debug_info.h src/local_scopes.h
BACKEND_HEADERS = src/optimizer.h src/jit.h src/native.h src/object.h
# Treat third-party LLVM headers as system headers; retain warnings for our code.
LLVM_CXXFLAGS = $(patsubst -I%,-isystem %,$(shell $(LLVM_CONFIG) --cxxflags))
LLVM_LDFLAGS = $(shell $(LLVM_CONFIG) --ldflags --system-libs --libs core analysis)
LLVM_BACKEND_LDFLAGS = $(shell $(LLVM_CONFIG) --ldflags --system-libs --libs core analysis passes instcombine scalaropts transformutils orcjit native target targetparser)

LEXER_TEST = build/lexer-test
PARSER_TEST = build/parser-test
SEMANTIC_TEST = build/semantic-test
CODEGEN_TEST = build/codegen-test

all: $(TARGET)

# Only LLVM-dependent targets require the selected LLVM toolchain.
check-llvm:
	@version="$$($(LLVM_CONFIG) --version)" || exit 1; \
	case "$$version" in 21.1|21.1.*) ;; \
	  *) echo "error: LLVM 21.1 required, found $$version" >&2; exit 1;; \
	esac

$(TARGET): $(SRC) $(HEADERS) $(BACKEND_HEADERS) | check-llvm
	$(CXX) $(CXXFLAGS) $(LLVM_CXXFLAGS) -fexceptions $(SRC) $(LLVM_BACKEND_LDFLAGS) -o $(TARGET)

$(LEXER_TEST): tests/lexer_test.cpp src/lexer.cpp src/lexer.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/lexer_test.cpp src/lexer.cpp -o $(LEXER_TEST)

$(PARSER_TEST): tests/parser_test.cpp $(FRONTEND) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/parser_test.cpp $(FRONTEND) -o $(PARSER_TEST)

$(SEMANTIC_TEST): tests/semantic_test.cpp $(FRONTEND) $(SEMANTIC) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/semantic_test.cpp $(FRONTEND) $(SEMANTIC) -o $(SEMANTIC_TEST)

$(CODEGEN_TEST): tests/codegen_test.cpp $(COMPILER) $(HEADERS) | check-llvm
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(LLVM_CXXFLAGS) -fexceptions tests/codegen_test.cpp $(COMPILER) $(LLVM_LDFLAGS) -o $(CODEGEN_TEST)

test: $(TARGET) $(LEXER_TEST) $(PARSER_TEST) $(SEMANTIC_TEST) $(CODEGEN_TEST)
	./$(LEXER_TEST)
	./$(PARSER_TEST)
	./$(SEMANTIC_TEST)
	./$(CODEGEN_TEST)
	sh tests/cli_test.sh ./$(TARGET)
	sh tests/object_test.sh ./$(TARGET) $(CXX)
	sh tests/debug_test.sh ./$(TARGET) "$(shell $(LLVM_CONFIG) --bindir)/llvm-dwarfdump" $(CXX)

# Compatibility target retained from the tutorial progression.
llvm-ch3: $(TARGET)

llvm-ch4: $(TARGET)

format:
	clang-format -i $(SRC) $(HEADERS) $(BACKEND_HEADERS) tests/lexer_test.cpp tests/parser_test.cpp tests/semantic_test.cpp tests/codegen_test.cpp

clean:
	rm -f $(TARGET) $(LEXER_TEST) $(PARSER_TEST) $(SEMANTIC_TEST) $(CODEGEN_TEST) *.o *.ll *.s *.bc

.PHONY: all test check-llvm llvm-ch3 llvm-ch4 format clean
