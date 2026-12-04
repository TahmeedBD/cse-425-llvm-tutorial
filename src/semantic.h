#ifndef TOY_SEMANTIC_H
#define TOY_SEMANTIC_H

#include "ast.h"
#include "local_scopes.h"

#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace toy {

struct FunctionType {
  std::vector<Type> parameters;
  Type returnType;
  SourceLocation location;
};

class SemanticModel {
public:
  const FunctionType *findFunction(const std::string &name) const;
  Type typeOf(const Expr &expression) const;

private:
  friend class SemanticAnalyzer;

  std::unordered_map<std::string, FunctionType> functions_;
  std::unordered_map<const Expr *, Type> expressionTypes_;
};

class SemanticError : public std::runtime_error {
public:
  SourceLocation location;

  SemanticError(SourceLocation location, const std::string &message)
      : std::runtime_error(message), location(location) {}
};

class SemanticAnalyzer {
public:
  SemanticModel analyze(const Program &program);

private:
  struct LocalBinding {
    Type type;
    bool isMutable;
  };

  const LocalBinding &findLocal(const std::string &name,
                                SourceLocation location) const;
  Type analyzeExpression(const Expr &expression);
  void analyzeFunction(const Function &function);
  void analyzeBlock(const Block &block, Type returnType);
  void analyzeFor(const ForStmt &loop, Type returnType);
  void analyzeDeclaration(const DeclarationStmt &declaration);
  void analyzeAssignment(const AssignmentStmt &assignment);
  [[noreturn]] void fail(SourceLocation location,
                         const std::string &message) const;

  SemanticModel model_;
  LocalScopes<LocalBinding> variables_;
};

} // namespace toy

#endif
