#include "src/parser.h"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <utility>

namespace {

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

} // namespace

int main(int argc, char **argv) {
  int index = 1;
  const bool tokens = index < argc && std::string(argv[index]) == "--tokens";
  if (tokens)
    ++index;
  if (argc - index > 1 ||
      (index < argc && std::string(argv[index]).rfind("--", 0) == 0)) {
    std::cerr << "usage: toy [--tokens] [source-file]\n";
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
  if (tokens)
    return dumpTokens(std::move(source), name);
  try {
    toy::Parser parser(std::move(source));
    parser.parse().print(std::cout);
  } catch (const toy::ParseError &error) {
    diagnostic(name, error.location, error.what());
    return 1;
  }
  return 0;
}
