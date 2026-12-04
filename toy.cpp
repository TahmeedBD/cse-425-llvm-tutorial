#include "src/codegen.h"
#include "src/jit.h"
#include "src/object.h"
#include "src/optimizer.h"
#include "src/parser.h"
#include "src/semantic.h"

#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>

#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <utility>

namespace {

enum class OutputMode { LLVMIR, OptimizedIR, Run, AST, Tokens, Object };

void diagnostic(const char *name, toy::SourceLocation loc,
                const std::string &message) {
  std::cerr << name << ':' << loc.line << ':' << loc.column
            << ": error: " << message << '\n';
}

int dumpTokens(std::string source, const char *name) {
  toy::Lexer lexer(std::move(source));
  bool failed = false;
  for (;;) {
    const auto token = lexer.next();
    const auto &loc = token.location;
    if (token.kind == toy::TokenKind::Error) {
      diagnostic(name, loc, token.diagnostic);
      failed = true;
      continue;
    }
    std::cout << loc.line << ':' << loc.column << ' '
              << toy::tokenName(token.kind);
    if (token.kind == toy::TokenKind::Newline) {
      std::cout << " \"";
      for (char c : token.lexeme)
        std::cout << (c == '\r' ? "\\r" : "\\n");
      std::cout << '"';
    } else if (token.kind != toy::TokenKind::Eof) {
      std::cout << ' ' << std::quoted(token.lexeme);
    }
    if (token.kind == toy::TokenKind::Number)
      std::cout << " = "
                << std::setprecision(std::numeric_limits<double>::max_digits10)
                << token.number;
    std::cout << '\n';
    if (token.kind == toy::TokenKind::Eof)
      break;
  }
  return failed ? 1 : 0;
}

void usage(std::ostream &out) {
  out << "usage: toy [--opt | --run | --ast | --tokens] [source-file]\n"
         "       toy --emit-obj [-g] -o output-file [source-file]\n"
         "  default: generate and print LLVM IR\n"
         "  --opt:   optimize and print LLVM IR\n"
         "  --run:   execute top-level expressions and print their results\n"
         "  --ast:   print the parsed abstract syntax tree\n"
         "  --tokens: print the lexer token stream\n"
         "  -g:      emit DWARF debug information in an unoptimized object\n";
}

} // namespace

int main(int argc, char **argv) {
  OutputMode mode = OutputMode::LLVMIR;
  bool debugInfo = false;
  std::string objectPath;
  int index = 1;
  if (index < argc) {
    const std::string option = argv[index];
    if (option == "--ast") {
      mode = OutputMode::AST;
      ++index;
    } else if (option == "--tokens") {
      mode = OutputMode::Tokens;
      ++index;
    } else if (option == "--opt") {
      mode = OutputMode::OptimizedIR;
      ++index;
    } else if (option == "--run") {
      mode = OutputMode::Run;
      ++index;
    } else if (option == "--emit-obj") {
      ++index;
      if (index < argc && std::string(argv[index]) == "-g") {
        debugInfo = true;
        ++index;
      }
      if (argc - index < 2 || std::string(argv[index]) != "-o") {
        usage(std::cerr);
        return 2;
      }
      objectPath = argv[index + 1];
      if (objectPath.empty() || objectPath == "-" ||
          objectPath.rfind("--", 0) == 0) {
        usage(std::cerr);
        return 2;
      }
      mode = OutputMode::Object;
      index += 2;
    } else if (option == "--help") {
      usage(std::cout);
      return 0;
    } else if (option.rfind("--", 0) == 0) {
      usage(std::cerr);
      return 2;
    }
  }

  const std::string inputPath = index < argc ? argv[index] : "";
  if (argc - index > 1 || inputPath.rfind("--", 0) == 0 || inputPath == "-g") {
    usage(std::cerr);
    return 2;
  }

  std::ifstream file;
  std::istream *input = &std::cin;
  const char *name = "<stdin>";
  if (index < argc) {
    name = argv[index];
    file.open(name, std::ios::binary);
    if (!file) {
      std::cerr << "cannot open " << name << '\n';
      return 2;
    }
    input = &file;
  }

  std::string source(std::istreambuf_iterator<char>(*input), {});
  if (mode == OutputMode::Tokens)
    return dumpTokens(std::move(source), name);

  try {
    toy::Parser parser(std::move(source));
    auto program = parser.parse();

    if (mode == OutputMode::AST) {
      program.print(std::cout);
      return 0;
    }

    const auto semantics = toy::SemanticAnalyzer().analyze(program);
    auto generated = toy::generateIR(name, program, semantics, debugInfo);
    if (mode == OutputMode::Run) {
      toy::runProgram(std::move(generated), std::cout);
    } else if (mode == OutputMode::Object) {
      if (file.is_open() && llvm::sys::fs::equivalent(name, objectPath))
        throw toy::CodegenError({},
                                "object output would replace the source file");
      toy::emitObject(std::move(generated), objectPath);
    } else {
      if (mode == OutputMode::OptimizedIR)
        toy::optimizeIR(*generated.module);
      generated.module->print(llvm::outs(), nullptr);
    }
  } catch (const toy::ParseError &error) {
    diagnostic(name, error.location, error.what());
    return 1;
  } catch (const toy::SemanticError &error) {
    diagnostic(name, error.location, error.what());
    return 1;
  } catch (const toy::CodegenError &error) {
    diagnostic(name, error.location, error.what());
    return 1;
  }

  return 0;
}
