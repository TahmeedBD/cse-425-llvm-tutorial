#include "../src/parser.h"

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

using namespace toy;

namespace {

void require(bool condition, const char *message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
  }
}

template <typename T> const T &as(const ExprPtr &expression) {
  const auto *node = dynamic_cast<const T *>(expression.get());
  require(node != nullptr, "unexpected expression node");
  return *node;
}

void reject(const char *source, const char *message) {
  try {
    Parser(source).parse();
  } catch (const ParseError &error) {
    require(std::string(error.what()).find(message) != std::string::npos,
            "unexpected diagnostic");
    return;
  }
  require(false, "expected syntax error");
}

} // namespace

int main() {
  require(Parser("").parse().items.empty(), "empty source");
  require(Parser("// blank\n/* blank */").parse().items.empty(),
          "comment-only source");

  auto precedence = Parser("a + b * -c\n8 / 4 / 2\n(1 + 2) * 3").parse();
  require(precedence.items.size() == 3, "three expressions");
  const auto &sum = as<BinaryExpr>(std::get<ExprPtr>(precedence.items[0]));
  require(sum.op == "+" && as<VariableExpr>(sum.left).name == "a",
          "addition root");
  const auto &product = as<BinaryExpr>(sum.right);
  require(product.op == "*" && as<VariableExpr>(product.left).name == "b",
          "multiplication precedence");
  const auto &negation = as<UnaryExpr>(product.right);
  require(negation.op == "-" && as<VariableExpr>(negation.operand).name == "c",
          "unary precedence");
  const auto &division = as<BinaryExpr>(std::get<ExprPtr>(precedence.items[1]));
  require(division.op == "/" && as<BinaryExpr>(division.left).op == "/",
          "left associativity");
  const auto &group = as<BinaryExpr>(std::get<ExprPtr>(precedence.items[2]));
  require(group.op == "*" && as<BinaryExpr>(group.left).op == "+",
          "parentheses override precedence");

  auto program = Parser("function square(x: float) -> float:\r\n"
                        "    return x * x\r\n"
                        "\r\n"
                        "function f() -> float:\n"
                        "    // ignored\n"
                        "    return (\n"
                        "        square(2.5e-3) + zero()\n"
                        "    )\n"
                        "f()")
                     .parse();
  require(program.items.size() == 3, "functions and top-level expression");
  const auto &square = std::get<Function>(program.items[0]);
  require(square.signature.name == "square" &&
              square.signature.parameters.size() == 1 &&
              square.signature.parameters[0].name == "x" &&
              square.signature.parameters[0].type == Type::Float &&
              square.signature.returnType == Type::Float,
          "typed signature");
  require(square.body.statements.size() == 1, "one statement");
  const auto *ret =
      dynamic_cast<const ReturnStmt *>(square.body.statements[0].get());
  require(ret != nullptr && ret->location.line == 2 &&
              ret->location.column == 5,
          "return statement location");
  require(as<BinaryExpr>(ret->value).op == "*", "return expression");
  const auto &f = std::get<Function>(program.items[1]);
  require(f.signature.parameters.empty(), "empty parameter list");
  const auto *fret =
      dynamic_cast<const ReturnStmt *>(f.body.statements[0].get());
  require(fret != nullptr, "return statement");
  const auto &addition = as<BinaryExpr>(fret->value);
  const auto &call = as<CallExpr>(addition.left);
  require(call.callee == "square" && call.arguments.size() == 1 &&
              as<NumberExpr>(call.arguments[0]).spelling == "2.5e-3" &&
              as<NumberExpr>(call.arguments[0]).value == 0.0025,
          "call and literal spelling");
  require(as<CallExpr>(addition.right).arguments.empty(),
          "empty argument list");
  require(as<CallExpr>(std::get<ExprPtr>(program.items[2])).callee == "f",
          "standalone call");

  auto comparisons = Parser("1 + 2 < 4 * 5\n1 <= 2\n1 > 2\n1 >= 2\n"
                            "1 == 2\n1 != 2")
                         .parse();
  const auto &less = as<BinaryExpr>(std::get<ExprPtr>(comparisons.items[0]));
  require(less.op == "<" && as<BinaryExpr>(less.left).op == "+" &&
              as<BinaryExpr>(less.right).op == "*",
          "comparison precedence");
  const char *ops[] = {"<", "<=", ">", ">=", "==", "!="};
  for (std::size_t i = 0; i < 6; ++i)
    require(as<BinaryExpr>(std::get<ExprPtr>(comparisons.items[i])).op ==
                ops[i],
            "comparison operator");

  auto boolProgram = Parser("function same(x: bool) -> bool:\n"
                            "    return x == true\nfalse != true")
                         .parse();
  const auto &same = std::get<Function>(boolProgram.items[0]);
  require(same.signature.parameters[0].type == Type::Bool &&
              same.signature.returnType == Type::Bool,
          "Boolean function signature");
  const auto *sameReturn =
      dynamic_cast<const ReturnStmt *>(same.body.statements[0].get());
  require(sameReturn != nullptr && as<BinaryExpr>(sameReturn->value).op == "==",
          "Boolean comparison expression");
  require(!as<BooleanExpr>(
               as<BinaryExpr>(std::get<ExprPtr>(boolProgram.items[1])).left)
               .value,
          "Boolean literal false");

  auto args = Parser("function add(x: float, y: float) -> float:\n"
                     "    return x + y\nadd(1, -2)")
                  .parse();
  require(std::get<Function>(args.items[0]).signature.parameters.size() == 2,
          "multiple parameters");
  require(as<CallExpr>(std::get<ExprPtr>(args.items[1])).arguments.size() == 2,
          "multiple arguments");

  auto control = Parser(R"(function f(n: float) -> float:
    for i: float = 0, i < n, 0.5:
        for j: float = i, j < n:
            j
        if false:
            1
        else:
            i
    return if n < 0:
        -n
    else:
        n
if true:
    1
else:
    2)")
                     .parse();
  require(control.items.size() == 2, "dedent after a multiline return");
  const auto &controlBody = std::get<Function>(control.items[0]).body;
  require(controlBody.statements.size() == 2,
          "loop followed by explicit return");
  const auto *outer =
      dynamic_cast<const ForStmt *>(controlBody.statements[0].get());
  require(outer && outer->counter == "i" && outer->counterType == Type::Float &&
              outer->body.statements.size() == 2,
          "typed loop header and body");
  require(as<NumberExpr>(outer->step).value == 0.5, "explicit loop step");
  const auto *inner =
      dynamic_cast<const ForStmt *>(outer->body.statements[0].get());
  require(inner && !inner->step && inner->counter == "j", "nested loop");
  const auto *bodyExpression =
      dynamic_cast<const ExpressionStmt *>(outer->body.statements[1].get());
  require(
      bodyExpression &&
          as<VariableExpr>(as<IfExpr>(bodyExpression->value).elseValue).name ==
              "i",
      "conditional in a loop body");
  const auto *controlReturn =
      dynamic_cast<const ReturnStmt *>(controlBody.statements[1].get());
  require(controlReturn &&
              as<UnaryExpr>(as<IfExpr>(controlReturn->value).thenValue).op ==
                  "-",
          "conditional return");
  require(
      as<NumberExpr>(as<IfExpr>(std::get<ExprPtr>(control.items[1])).elseValue)
              .value == 2.0,
      "top-level conditional at EOF");

  auto logic = Parser("false or true and not 1 + 2 < 4\n"
                      "true and false and true\n"
                      "not not false\n"
                      "false == (not true)\n"
                      "1 < 2 and 3 < 4")
                   .parse();
  const auto &disjunction = as<BinaryExpr>(std::get<ExprPtr>(logic.items[0]));
  const auto &conjunction = as<BinaryExpr>(disjunction.right);
  const auto &logicalNot = as<UnaryExpr>(conjunction.right);
  const auto &negatedComparison = as<BinaryExpr>(logicalNot.operand);
  require(disjunction.op == "or" && conjunction.op == "and" &&
              logicalNot.op == "not" && negatedComparison.op == "<" &&
              as<BinaryExpr>(negatedComparison.left).op == "+",
          "arithmetic, comparison and Boolean precedence");
  const auto &chain = as<BinaryExpr>(std::get<ExprPtr>(logic.items[1]));
  require(chain.op == "and" && as<BinaryExpr>(chain.left).op == "and",
          "logical left associativity");
  const auto &nestedNot = as<UnaryExpr>(std::get<ExprPtr>(logic.items[2]));
  require(nestedNot.op == "not" && as<UnaryExpr>(nestedNot.operand).op == "not",
          "repeated negation");
  const auto &equality = as<BinaryExpr>(std::get<ExprPtr>(logic.items[3]));
  require(equality.op == "==" && as<UnaryExpr>(equality.right).op == "not",
          "parentheses allow negation inside a comparison");
  const auto &separateComparisons =
      as<BinaryExpr>(std::get<ExprPtr>(logic.items[4]));
  require(separateComparisons.op == "and" &&
              as<BinaryExpr>(separateComparisons.left).op == "<" &&
              as<BinaryExpr>(separateComparisons.right).op == "<",
          "logical operators separate comparisons");

  auto locals = Parser(R"(function f(flag: bool) -> float:
    let initial: float = if flag:
        0
    else:
        1
    total: float = initial
    for i: float = 0, i < 2:
        total = total + i
        total == 0
    total = if flag:
        total + 1
    else:
        total
    return total)")
                    .parse();
  const auto &statements = std::get<Function>(locals.items[0]).body.statements;
  require(statements.size() == 5, "locals precede the explicit return");
  const auto *initial =
      dynamic_cast<const DeclarationStmt *>(statements[0].get());
  require(initial && !initial->isMutable && initial->name == "initial" &&
              initial->type == Type::Float &&
              initial->initializer->kind == ExprKind::If,
          "read-only declaration with conditional initializer");
  const auto *total =
      dynamic_cast<const DeclarationStmt *>(statements[1].get());
  require(total && total->isMutable && total->name == "total" &&
              as<VariableExpr>(total->initializer).name == "initial",
          "keyword-free mutable declaration");
  const auto *loop = dynamic_cast<const ForStmt *>(statements[2].get());
  require(loop && loop->body.statements.size() == 2 &&
              loop->body.statements[0]->kind == StatementKind::Assignment &&
              loop->body.statements[1]->kind == StatementKind::Expression,
          "assignment and equality produce different statements");
  const auto *assignment =
      dynamic_cast<const AssignmentStmt *>(statements[3].get());
  require(assignment && assignment->name == "total" &&
              assignment->value->kind == ExprKind::If,
          "assignment accepts a conditional value");

  std::ostringstream output;
  Parser("1+2").parse().print(output);
  require(output.str() ==
              "TopLevelExpression\n  Binary +\n    Number 1\n    Number 2\n",
          "AST output");

  reject("1 < 2 < 3", "cannot be chained");
  reject("1 == 2 != 3", "cannot be chained");
  reject("not 1 < 2 < 3", "cannot be chained");
  reject("true == not false", "expected expression");
  reject("not", "expected expression");
  reject("true and", "expected expression");
  reject("false or or true", "expected expression");
  reject("f(1,)", "expected expression");
  reject("f(1 2)", "expected ')'");
  reject("(1 + 2", "expected ')'");
  reject("1 +\n2", "expected expression");
  reject("1 2", "expected end of expression");
  reject("1;", "expected end of expression");
  reject("function f(x) -> float:\n    return x", "expected ':'");
  reject("function f(x: int) -> float:\n    return x", "supported type");
  reject("function f() - > float:\n    return 1", "expected '->'");
  reject("function f() -> float: return 1", "expected newline");
  reject("function f() -> float:\nreturn 1", "expected indented body");
  reject("function f() -> float:\n  return 1", "indentation");
  reject("function f() -> float:\n    1", "explicit 'return'");
  reject("function f() -> float:\n    return", "expected expression");
  reject("function f() -> float:\n    return 1\n    return 2",
         "one return only");
  reject("return 1", "expected expression");
  reject("if true:\n    1", "expected 'else'");
  reject("if true:\n1\nelse:\n    2", "expected indented conditional branch");
  reject("if true:\n    1\n    else:\n        2",
         "expected end of conditional branch");
  reject(
      "function f() -> float:\n    for i = 0, false:\n        i\n    return 0",
      "expected ':'");
  reject("function f() -> float:\n    for i: float = 0, false:\n        i",
         "explicit 'return'");
  reject("function f() -> float:\n    let x = 0\n    return x", "expected ':'");
  reject("function f() -> float:\n    x: float\n    return x", "expected '='");
  reject("function f() -> float:\n    x: float =\n    return x",
         "expected expression");
  reject("function f() -> float:\n    x = y = 1\n    return x",
         "expected end of assignment");
  reject("function f() -> float:\n    return x = 1",
         "expected end of return statement");
  reject("x: float = 0", "expected end of expression");
  reject("let x: float = 0", "expected expression");
  reject("1e+", "numeric exponent");

  try {
    Parser("function f() -> float:\n    return +1").parse();
    require(false, "expected located error");
  } catch (const ParseError &error) {
    require(error.location.line == 2 && error.location.column == 12,
            "syntax diagnostic location");
  }

  std::cout << "All parser tests passed.\n";
}
