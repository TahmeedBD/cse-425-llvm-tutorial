cmake_minimum_required(VERSION 3.20)
project(KaleidoscopeTutorial CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(LLVM 21.1 REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")

add_library(toy_lexer src/lexer.cpp)
target_include_directories(toy_lexer PUBLIC src)

add_library(toy_parser src/parser.cpp src/ast.cpp)
target_link_libraries(toy_parser PUBLIC toy_lexer)

add_library(toy_semantic src/semantic.cpp)
target_link_libraries(toy_semantic PUBLIC toy_parser)

llvm_map_components_to_libnames(LLVM_LIBS core analysis support)
separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND "${LLVM_DEFINITIONS}")

add_library(toy_codegen src/codegen.cpp src/debug_info.cpp)
target_include_directories(toy_codegen SYSTEM PUBLIC ${LLVM_INCLUDE_DIRS})
target_compile_options(toy_codegen PUBLIC ${LLVM_DEFINITIONS_LIST})
target_link_libraries(toy_codegen PUBLIC toy_semantic ${LLVM_LIBS})

llvm_map_components_to_libnames(LLVM_BACKEND_LIBS passes instcombine scalaropts transformutils orcjit native target targetparser)
add_library(toy_backend src/optimizer.cpp src/jit.cpp src/native.cpp src/object.cpp)
target_link_libraries(toy_backend PUBLIC toy_codegen PRIVATE ${LLVM_BACKEND_LIBS})

add_executable(toy toy.cpp)
target_link_libraries(toy PRIVATE toy_backend)

include(CTest)
if(BUILD_TESTING)
    add_executable(lexer_test tests/lexer_test.cpp)
    target_link_libraries(lexer_test PRIVATE toy_lexer)
    add_test(NAME lexer COMMAND lexer_test)

    add_executable(parser_test tests/parser_test.cpp)
    target_link_libraries(parser_test PRIVATE toy_parser)
    add_test(NAME parser COMMAND parser_test)

    add_executable(semantic_test tests/semantic_test.cpp)
    target_link_libraries(semantic_test PRIVATE toy_semantic)
    add_test(NAME semantic COMMAND semantic_test)

    add_executable(codegen_test tests/codegen_test.cpp)
    target_link_libraries(codegen_test PRIVATE toy_codegen)
    add_test(NAME codegen COMMAND codegen_test)

    add_test(NAME cli COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.sh $<TARGET_FILE:toy>)
    add_test(NAME object COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/object_test.sh $<TARGET_FILE:toy> ${CMAKE_CXX_COMPILER})
    add_test(NAME debug COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/debug_test.sh $<TARGET_FILE:toy> ${LLVM_TOOLS_BINARY_DIR}/llvm-dwarfdump ${CMAKE_CXX_COMPILER})
endif()
