#include "../src/parser.h"
#include "../src/semantic.h"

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

void analyze(const char *source) {
  auto program = Parser(source).parse();
  (void)SemanticAnalyzer().analyze(program);
}

void reject(const char *source, const char *message) {
  try {
    analyze(source);
  } catch (const SemanticError &error) {
    require(std::string(error.what()).find(message) != std::string::npos,
            "unexpected semantic diagnostic");
    return;
  }
  require(false, "expected semantic error");
}

} // namespace

int main() {
  auto program = Parser("function square(x: float) -> float:\n"
                        "    return x * x\n"
                        "function positive(x: float) -> bool:\n"
                        "    return x > 0.0\n"
                        "function same(x: bool, y: bool) -> bool:\n"
                        "    return x == y\n"
                        "function first(x: float) -> float:\n"
                        "    return second(x)\n"
                        "function second(x: float) -> float:\n"
                        "    return first(x)\n"
                        "square(3.0)\n"
                        "positive(-1.0)\n"
                        "same(true, false)\n"
                        "true != false")
                     .parse();
  const auto model = SemanticAnalyzer().analyze(program);
  require(model.findFunction("square") != nullptr, "function signature lookup");
  require(model.findFunction("positive")->returnType == Type::Bool,
          "Boolean function return type");
  require(model.findFunction("same")->parameters.size() == 2,
          "function parameter types");
  require(model.findFunction("first") != nullptr &&
              model.findFunction("second") != nullptr,
          "mutual forward references");
  require(model.typeOf(*std::get<ExprPtr>(program.items[5])) == Type::Float,
          "float call result");
  require(model.typeOf(*std::get<ExprPtr>(program.items[6])) == Type::Bool,
          "Boolean call result");
  require(model.typeOf(*std::get<ExprPtr>(program.items[7])) == Type::Bool,
          "Boolean comparison result");

  require(model.typeOf(*std::get<ExprPtr>(program.items[8])) == Type::Bool,
          "Boolean inequality result");
  require(model.findFunction("unknown") == nullptr, "unknown signature");
  analyze("f(1)\nfunction f(x: float) -> float:\n    return x");
  analyze("function f(x: float) -> float:\n    return f(x)");
  reject("function f(x: float) -> float:\n    return x\n"
         "function g() -> float:\n    return x",
         "unknown variable 'x'");
  reject("function f(x: float) -> float:\n    return x\nx",
         "unknown variable 'x'");
  reject("function f(x: float) -> float:\n    return x\nf(1, 2)",
         "expects 1 arguments, found 2");
  reject("function f(x: bool) -> bool:\n    return x\nf(1)",
         "expects bool, found float");

  reject("function f() -> float:\n    return missing",
         "unknown variable 'missing'");
  reject("function f() -> float:\n    return missing()",
         "unknown function 'missing'");
  reject("function f() -> float:\n    return 1.0\n"
         "function f() -> float:\n    return 2.0",
         "duplicate function declaration");
  reject("function f(x: float, x: bool) -> float:\n    return x",
         "duplicate parameter name");
  reject("function f(x: float) -> float:\n    return x\nf()",
         "expects 1 arguments, found 0");
  reject("function f(x: float) -> float:\n    return x\nf(true)",
         "expects float, found bool");
  reject("function f() -> float:\n    return true", "return type mismatch");
  reject("function f() -> bool:\n    return 1.0", "return type mismatch");
  reject("function f() -> float:\n    return true + false",
         "requires two float operands");
  reject("function f() -> float:\n    return -true",
         "requires a float operand");
  reject("function f() -> bool:\n    return true < false",
         "requires two float operands");
  reject("function f() -> bool:\n    return true == 1.0", "same type");

  auto logic = Parser("not false and true or 1 < 2").parse();
  const auto logicModel = SemanticAnalyzer().analyze(logic);
  require(logicModel.typeOf(*std::get<ExprPtr>(logic.items[0])) == Type::Bool,
          "Boolean operators produce bool");
  reject("not 1", "operator 'not' requires a bool operand");
  reject("false and 2", "operator 'and' requires two bool operands");
  reject("1 or true", "operator 'or' requires two bool operands");
  reject("true or missing()", "unknown function 'missing'");

  auto conditional = Parser("if false:\n    true\nelse:\n    false").parse();
  const auto conditionalModel = SemanticAnalyzer().analyze(conditional);
  require(conditionalModel.typeOf(*std::get<ExprPtr>(conditional.items[0])) ==
              Type::Bool,
          "conditional receives the branch type");
  reject("if 1:\n    2\nelse:\n    3", "if condition must be bool");
  reject("if true:\n    2\nelse:\n    false",
         "if branches must have the same type");
  reject("if true:\n    2\nelse:\n    absent", "unknown variable 'absent'");
  analyze("function f(i: bool) -> bool:\n"
          "    for i: float = 0, i < 2:\n"
          "        for i: float = i, i < 2:\n"
          "            i + 1\n"
          "        i + 2\n"
          "    return i");
  reject("function f() -> float:\n    for i: bool = 0, false:\n        i\n    "
         "return 0",
         "for counter must be declared float");
  reject("function f() -> float:\n    for i: float = true, false:\n        i\n "
         "   return 0",
         "for initializer must be float");
  reject("function f() -> float:\n    for i: float = 0, 1:\n        i\n    "
         "return 0",
         "for condition must be bool");
  reject("function f() -> float:\n    for i: float = 0, false, true:\n        "
         "i\n    return 0",
         "for step must be float");
  reject("function f() -> float:\n    for i: float = i, false:\n        i\n    "
         "return 0",
         "unknown variable 'i'");
  reject("function f() -> float:\n    for i: float = 0, false:\n        i\n    "
         "return i",
         "unknown variable 'i'");

  analyze(R"(function f(original: float) -> float:
    let initial: float = original
    result: float = initial
    for i: float = 0, i < 2, result:
        let result: bool = result >= 0
        i: float = i + 1
        i = i + 1
        result and i > 0
    result = result + 1
    return result)");
  reject("function f() -> float:\n    x: float = true\n    return x",
         "initializer for 'x' expects float, found bool");
  reject("function f() -> bool:\n    x: bool = false\n    x = 1\n    return x",
         "assignment to 'x' expects bool, found float");
  reject(
      "function f() -> float:\n    let x: float = 1\n    x = 2\n    return x",
      "cannot assign to read-only binding 'x'");
  reject("function f(x: float) -> float:\n    x = 2\n    return x",
         "cannot assign to read-only binding 'x'");
  reject("function f() -> float:\n    for i: float = 0, false:\n        i = "
         "1\n    return 0",
         "cannot assign to read-only binding 'i'");
  reject("function f() -> float:\n    x = 1\n    return x",
         "unknown variable 'x'");
  reject("function f() -> float:\n    x: float = x + 1\n    return x",
         "unknown variable 'x'");
  reject("function f() -> float:\n    x: float = 0\n    let x: bool = false\n  "
         "  return x",
         "duplicate local declaration 'x'");
  reject("function f(x: float) -> float:\n    x: float = 0\n    return x",
         "duplicate local declaration 'x'");
  reject("function f() -> float:\n    for i: float = 0, false:\n        x: "
         "float = i\n    return x",
         "unknown variable 'x'");
  reject("function f() -> float:\n    for i: float = 0, false, x:\n        x: "
         "float = i\n    return 0",
         "unknown variable 'x'");

  try {
    auto invalid = Parser("function f() -> float:\n    return 1.0\n"
                          "function g() -> float:\n    return unknown")
                       .parse();
    SemanticAnalyzer().analyze(invalid);
    require(false, "expected source-located semantic error");
  } catch (const SemanticError &error) {
    require(error.location.line == 4 && error.location.column == 12,
            "semantic diagnostic source location");
  }

  std::cout << "All semantic tests passed.\n";
}
