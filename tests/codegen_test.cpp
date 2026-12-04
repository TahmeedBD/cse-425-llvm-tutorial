#include "../src/codegen.h"
#include "../src/parser.h"
#include "../src/semantic.h"

#include <llvm/IR/Verifier.h>
#include <llvm/Support/raw_ostream.h>

#include <cstdlib>
#include <iostream>
#include <string>

using namespace toy;

namespace {

void require(bool condition, const char *message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
  }
}

std::string generate(const char *source) {
  auto program = Parser(source).parse();
  const auto semantics = SemanticAnalyzer().analyze(program);
  CodeGenerator codegen("codegen-test");
  codegen.generate(program, semantics);
  std::string ir;
  llvm::raw_string_ostream output(ir);
  codegen.module().print(output, nullptr);
  output.flush();
  return ir;
}

} // namespace

int main() {
  const auto ir = generate(
      "function square(x: float) -> float:\n"
      "    return x * x\n"
      "function positive(x: float) -> bool:\n"
      "    return x > 0.0\n"
      "function same(x: bool, y: bool) -> bool:\n"
      "    return x == y\n"
      "function different(x: float, y: float) -> bool:\n"
      "    return x != y\n"
      "function first(x: float) -> float:\n"
      "    return second(x)\n"
      "function second(x: float) -> float:\n"
      "    return first(x)\n"
      "square(3.0) + -2.0 * 5.0\n"
      "true != false");

  require(ir.find("define double @square(double %x)") != std::string::npos,
          "float function signature");
  require(ir.find("fmul double %x, %x") != std::string::npos,
          "floating-point multiplication");
  require(ir.find("define i1 @positive(double %x)") != std::string::npos,
          "Boolean return signature");
  require(ir.find("fcmp ogt double %x, 0.000000e+00") != std::string::npos,
          "ordered floating-point greater-than");
  require(ir.find("define i1 @same(i1 %x, i1 %y)") != std::string::npos,
          "Boolean parameters");
  require(ir.find("icmp eq i1 %x, %y") != std::string::npos,
          "Boolean equality");
  require(ir.find("fcmp une double %x, %y") != std::string::npos,
          "IEEE not-equal NaN semantics");
  require(ir.find("call double @second(double %x)") != std::string::npos,
          "forward function call");
  require(ir.find("call double @first(double %x)") != std::string::npos,
          "mutual recursion");
  require(ir.find("define double @__toy_expr.0()") != std::string::npos,
          "floating-point top-level expression");
  require(ir.find("define i1 @__toy_expr.1()") != std::string::npos,
          "Boolean top-level expression");
  require(ir.find("ret i1") != std::string::npos,
          "Boolean return instruction");

  std::cout << "All code generation tests passed.\n";
}
