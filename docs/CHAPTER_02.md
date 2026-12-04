# Chapter 2 — Parser and abstract syntax tree

Reference: [LLVM Kaleidoscope, Chapter 2 (LLVM 21.1)](https://releases.llvm.org/21.1.0/docs/tutorial/MyFirstLanguageFrontend/LangImpl02.html).

## Scope

The parser consumes the lexer token stream and constructs an LLVM-independent
AST. Recursive descent recognizes primary expressions, typed signatures and
function bodies. Precedence climbing resolves binary expression grouping.
Unique ownership represents the tree; the parser owns its lexer and one
lookahead token. Invalid input stops parsing with a source-located diagnostic.

The frontend is syntactic only. Name resolution, duplicate declarations,
argument compatibility, expression types, return-type checking, evaluation
and LLVM IR generation are not implemented. All numeric literal values still
use double precision; the AST retains their original spellings.

## Supported grammar

```ebnf
program       = { function | expression NEWLINE } EOF ;
function      = "function" signature ":" NEWLINE
                INDENT return_stmt DEDENT ;
signature     = identifier "(" [ parameters ] ")" "->" type ;
parameters    = parameter { "," parameter } ;
parameter     = identifier ":" type ;
type          = "float" ;
return_stmt   = "return" expression NEWLINE ;
expression    = unary { binary_op unary } ;
unary         = "-" unary | primary ;
primary       = number | identifier [ "(" [ arguments ] ")" ]
                | "(" expression ")" ;
arguments     = expression { "," expression } ;
binary_op     = "+" | "-" | "*" | "/" | "<" | ">" | "<=" | ">="
                | "==" | "!=" ;
```

The expression production describes the token sequence, not the grouping:
the following precedence and associativity rules determine the AST.

| Priority (high to low) | Operators | Associativity |
| --- | --- | --- |
| Primary | Function calls, parentheses | — |
| Unary | Minus | Right |
| 30 | Multiplication, division | Left |
| 20 | Addition, subtraction | Left |
| 10 | All six comparisons | Non-associative |

Unparenthesized comparison chains are syntax errors; parentheses can express
explicit grouping, but do not guarantee semantic validity. Comparison results
will eventually have type bool, not double. No Boolean literals or comparison
semantics are implemented in this chapter.

Function calls take comma-separated arguments; trailing commas are rejected.
Function declarations require comma-separated, explicitly typed parameters
and a return annotation. Each body currently contains exactly one return
statement with an expression. Bare returns, semicolons, implicit last-expression
returns, unit values and declarations without bodies are not supported.

## Layout and tokenization

- A physical line ending is LF, CRLF or CR. Outside parentheses, a line ending
  terminates a nonempty logical line with NEWLINE.
- Inside unmatched opening parentheses, physical newlines and indentation
  are ignored. Grouping must be closed for the parser to succeed.
- Leading indentation on a significant outer line must be spaces, in multiples
  of four. An indentation increase must be exactly four spaces. Dedents match
  an established level; a stack records levels.
- Blank and comment-only lines do not alter indentation. Leading horizontal
  whitespace in continuation lines is not block indentation.
- Comments are non-nested and contribute no indentation width. Spaces outside
  comments before the first token on a physical line determine indentation.
  Physical line endings inside block comments obey the same logical newline
  rules as those outside comments.
- At EOF, a nonempty outer logical line receives a synthetic NEWLINE if
  necessary; remaining indentation levels produce DEDENT tokens before EOF.
  Layout transitions and the synthetic newline have empty lexemes.
- The contiguous arrow and two-character comparisons are single symbol tokens.
  The individual characters separated by whitespace are not equivalent.
- Chapter 1 numeric and identifier grammar remains unchanged.

## Tutorial adaptations

The AST retains the tutorial's numeric, variable, binary and call expressions,
and adds unary negation and explicit return statements. A typed signature
replaces the untyped prototype. A compact statement and block representation
allows later extension without adding more statement kinds now.

The tutorial's def keyword is replaced by function; hash comments are replaced
by C-style comments. External declarations are deliberately deferred. Calls
and standalone expressions remain supported syntactically. A future signature
collection pass and FFI/import design must address external declarations and
forward references before replacing later tutorial examples that depend on
them.

The driver prints a tree instead of executing a REPL, with --tokens retaining
the lexical inspection facility. No LLVM library is required at this stage.

## Validation

Run make test or CTest. Lexer tests cover literal validation, source locations,
operators, CRLF, comment and blank lines, invalid indentation, parenthesized
continuation and EOF dedents. Parser tests inspect AST shape, precedence,
associativity, signatures, calls, comparison syntax, diagnostics and invalid
programs. Formatting follows the repository's existing clang-format settings.
