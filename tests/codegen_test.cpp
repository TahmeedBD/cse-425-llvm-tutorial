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
  const auto generated = generateIR("codegen-test", program, semantics);
  require(!llvm::verifyModule(*generated.module, &llvm::errs()),
          "generated module passes independent verification");
  std::string ir;
  llvm::raw_string_ostream output(ir);
  generated.module->print(output, nullptr);
  output.flush();
  return ir;
}

} // namespace

int main() {
  const auto ir = generate("function square(x: float) -> float:\n"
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
  require(ir.find("ret i1") != std::string::npos, "Boolean return instruction");

  // Nonconstant operands prevent IRBuilder's constant folder from hiding
  // the instruction kinds and comparison predicates under test.
  const auto operators =
      generate("function arithmetic(x: float, y: float) -> float:\n"
               "    return -(x + y) * (x - y) / y\n"
               "function lt(x: float, y: float) -> bool:\n"
               "    return x < y\n"
               "function le(x: float, y: float) -> bool:\n"
               "    return x <= y\n"
               "function gt(x: float, y: float) -> bool:\n"
               "    return x > y\n"
               "function ge(x: float, y: float) -> bool:\n"
               "    return x >= y\n"
               "function eq(x: float, y: float) -> bool:\n"
               "    return x == y\n"
               "function ne(x: float, y: float) -> bool:\n"
               "    return x != y\n"
               "function boolNe(x: bool, y: bool) -> bool:\n"
               "    return x != y\n"
               "function recurse(x: float) -> float:\n"
               "    return recurse(x)\n");
  for (const char *instruction :
       {"fadd double", "fsub double", "fmul double", "fdiv double",
        "fneg double", "fcmp olt", "fcmp ole", "fcmp ogt", "fcmp oge",
        "fcmp oeq", "fcmp une", "icmp ne i1", "call double @recurse"})
    require(operators.find(instruction) != std::string::npos, instruction);

  // The default IRBuilder folds these constant expressions. NaN is unequal
  // to itself and all ordered comparisons with NaN must be false.
  require(generate("(0.0 / 0.0) == (0.0 / 0.0)").find("ret i1 false") !=
              std::string::npos,
          "NaN equality");
  require(generate("(0.0 / 0.0) != (0.0 / 0.0)").find("ret i1 true") !=
              std::string::npos,
          "NaN inequality");
  require(generate("(0.0 / 0.0) < 1.0").find("ret i1 false") !=
              std::string::npos,
          "ordered NaN comparison");
  require(generate("true == true").find("ret i1 true") != std::string::npos,
          "Boolean constant equality");
  require(generate("false").find("ret i1 false") != std::string::npos,
          "Boolean constant false");
  require(generate("later(1)\n"
                   "function later(x: float) -> float:\n"
                   "    return x")
                  .find("call double @later") != std::string::npos,
          "top-level call before function definition");

  const auto control =
      generate(R"(function control(n: float, flag: bool) -> bool:
    for i: float = 0, i < n:
        for j: float = i, j < n, 2:
            j
        if flag:
            i + 1
        else:
            i - 1
    return if flag:
        if n > 0:
            true
        else:
            false
    else:
        n < 0)");
  require(control.find("br i1 %flag, label %if.then") != std::string::npos,
          "condition becomes a Boolean branch");
  require(control.find("phi i1") != std::string::npos,
          "Boolean branch results merge in an i1 phi");
  require(control.find("phi double") != std::string::npos,
          "float branch results and loop counters use double phis");
  require(control.find("br i1 %cmptmp, label %for.body, label %for.exit") !=
              std::string::npos,
          "loop header tests before entering the body");
  require(control.find("fadd double %j, 2.000000e+00") != std::string::npos,
          "explicit step updates the inner loop counter");
  require(control.find("fadd double %i, 1.000000e+00") != std::string::npos,
          "default step updates the outer loop counter");

  const auto logic = generate(R"(function both(left: bool, right: bool) -> bool:
    return left and probe(right)
function either(left: bool, right: bool) -> bool:
    return left or probe(right)
function nested(a: bool, b: bool, c: bool) -> bool:
    return (a or b) and (b or not c)
function probe(value: bool) -> bool:
    return value)");
  require(logic.find("br i1 %left, label %logic.rhs, label %logic.merge") !=
              std::string::npos,
          "and enters the right-hand block on true");
  require(logic.find("br i1 %left, label %logic.merge, label %logic.rhs") !=
              std::string::npos,
          "or enters the right-hand block on false");
  const auto rhs = logic.find("\nlogic.rhs:");
  const auto merge = logic.find("\nlogic.merge:", rhs);
  const auto call = logic.find("call i1 @probe(i1 %right)", rhs);
  require(rhs != std::string::npos && merge != std::string::npos &&
              call < merge,
          "the right-hand call is emitted inside its guarded block");
  require(logic.find("phi i1 [ false, %entry ]") != std::string::npos &&
              logic.find("phi i1 [ true, %entry ]") != std::string::npos,
          "short-circuited results enter the Boolean phi");
  require(logic.find("xor i1 %c, true") != std::string::npos,
          "not inverts an i1 value");

  const auto locals =
      generate(R"(function update(limit: float, flag: bool) -> bool:
    let stop: float = limit
    result: bool = flag
    for i: float = 0, i < stop:
        term: float = i + 1
        result = result or term > 2
    return result)");
  const auto entry = locals.find("\nentry:");
  const auto header = locals.find("\nfor.header:");
  const auto body = locals.find("\nfor.body:");
  const auto exit = locals.find("\nfor.exit:");
  const auto floatSlot = locals.find("%term.addr = alloca double");
  const auto boolSlot = locals.find("%result.addr = alloca i1");
  require(entry < floatSlot && floatSlot < header && entry < boolSlot &&
              boolSlot < header,
          "mutable locals allocate typed storage in the entry block");
  require(locals.find("alloca", header) == std::string::npos &&
              locals.find("%stop.addr") == std::string::npos,
          "loop iterations and immutable locals need no extra allocation");
  const auto initializeTerm = locals.find("store double", body);
  require(body < initializeTerm && initializeTerm < exit &&
              locals.find("load double, ptr %term.addr") != std::string::npos,
          "loop locals initialize inside the loop and load when read");
  require(
      locals.find("store i1 %flag, ptr %result.addr") != std::string::npos &&
          locals.find("store i1 %logic.value, ptr %result.addr") !=
              std::string::npos &&
          locals.find("load i1, ptr %result.addr", exit) != std::string::npos,
      "Boolean assignments and reads use the same typed slot");

  std::cout << "All code generation tests passed.\n";
}
