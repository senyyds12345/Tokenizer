# Start quickly

`Token.hpp` provides a `token::tokenizer` function in the `token` namespace. It requires three parameters:

1. The input string to be tokenized.
2. A container (e.g., `std::vector<TokenType>`) that supports `push_back` to store token types.
3. A container (e.g., `std::vector<std::string_view>`) that supports `push_back` to store token values.

The function fills both containers with the corresponding token data, and you can then process them as needed.

## Sample code

```cpp
#include <vector>
#include "Token.hpp"

int main() {
    std::vector<TokenType> types;
    std::vector<std::string_view> values;
    token::tokenizer("1 + 1 = 2", types, values);
    // ...
}
```

> **Lifetime**: the source string must outlive the token containers. Every `std::string_view` points into the source buffer.

## Inherit from the Parser class

If you find the tokenizer function too low-level, you can inherit from the `Parser` class. It provides various helper methods that streamline the parsing process.

```cpp
#include "Token.hpp"

class MyClass : public Parser {
public:
    MyClass(std::string s) : Parser(std::move(s)) {/*...*/}
    // ...
};
```

> **Note (v1.2.1)**: `Parser` takes `std::string` **by value** and moves it into the member. This accepts both lvalues and rvalues, with zero copy on rvalues.
>
> **Note**: `Parser` is non-copyable and non-movable. Both copy and move constructors/assignments are explicitly deleted, because internal `std::string_view` tokens point into the member `src`. Move would leave them dangling.

# New Features in v1.1.0

### 1. Expression Parsing with Shunting-yard (Dual-Stack Algorithm)

This version introduces a complete implementation of the Shunting-yard dual-stack algorithm for expression parsing. You can easily evaluate mathematical expressions or string operations by leveraging `Parser`'s helper methods and defining your own rules.

### 2. Undefined Behavior (UB) Fix in ctype Functions

Previously, passing a potentially negative `char` (from `std::string` indexing) directly into `isdigit` or `isspace` could cause undefined behavior. This has been fixed by rigorously casting arguments to `unsigned char` before type judgment.

> **Note (v1.2.1)**: the hot-path character checks (`isSpace`, `isDigit`, `isAlpha`, `isAlnum`) are no longer `ctype` calls at all — they are inlined range comparisons. This eliminates both the UB and the function-call overhead.

### Usage Example: Expression Parser

Below is a sample implementation inheriting from `Parser` to evaluate expressions like `2 ^ 3 ^ 2` (with correct right-associativity) using the dual-stack algorithm:

```cpp
#include "Token.hpp"
#include <cmath>
#include <cstdio>

class ExprParser : public Parser {
private:
    static int prec(TokenType t) {
        switch (t) {
            case SUM: case MIN: return 5;
            case MUL: case DEL: return 6;
            case POW: return 7;
            default: return -1;
        }
    }

    void pushOpWithPrec(TokenType op) {
        bool rightAssoc = (op == POW);
        while (!ops.empty() && ops.top() != LP) {
            int topPrec = prec(ops.top());
            int curPrec = prec(op);
            if (topPrec > curPrec || (topPrec == curPrec && !rightAssoc))
                apply();
            else
                break;
        }
        ops.push(op);
    }

    void closeParen() {
        while (!ops.empty() && ops.top() != LP) apply();
        if (!ops.empty()) ops.pop(); // pop LP
    }

    void finish() {
        while (!ops.empty()) apply();
    }

    std::vector<Rule> rules = {
        {NUM, [this]() {
            pushVal(std::stod(std::string(cuVal)));
            eat();
        }},
        {STR, [this]() {
            std::string s(cuVal.substr(1, cuVal.size() - 2));
            pushVal(std::move(s));
            eat();
        }},
        {SUM, [this]() { pushOpWithPrec(SUM); eat(); }},
        {MIN, [this]() { pushOpWithPrec(MIN); eat(); }},
        {MUL, [this]() { pushOpWithPrec(MUL); eat(); }},
        {DEL, [this]() { pushOpWithPrec(DEL); eat(); }},
        {POW, [this]() { pushOpWithPrec(POW); eat(); }},
        {LP,  [this]() { ops.push(LP); eat(); }},
        {RP,  [this]() { closeParen(); eat(); }},
    };

public:
    using Parser::Parser;

    Value parseExpr() {
        while (cuTy != FIN && cuTy != RP)
            regex(rules);
        finish();
        Value r = std::move(vals.top()); vals.pop();
        return r;
    }
};
```

# Utility Functions

1. **Constructor**
   `Parser(std::string src)`
   Initializes the parser with source code, runs tokenizer to fill `types` and `values` vectors.
   Since v1.2.1, takes `std::string` by value and moves it into the member — accepts lvalues and rvalues, zero copy on rvalues.

2. **eat**
   `void eat()`
   Consumes the current token and advances to the next one.

3. **is_match**
   `StatusCode is_match(size_t n, TokenType type, std::string_view value = "")`
   Checks if the token at specified index `n` matches the given type and optional value. Returns `MATCH_STATUS_OK` or `MATCH_STATUS_FAILED`.

4. **expect**
   `void expect(StatusCode match_return, const std::string& msg)`
   If `match_return` is `MATCH_STATUS_FAILED`, throws a `std::runtime_error` with the provided message.

5. **peekPrev**
   `TokenType peekPrev()`
   Returns the type of the previous token.

6. **getType**
   `TokenType getType(size_t n)`
   Returns the token type at the specified index. Returns `UNK` if out of bounds.

7. **getVal**
   `std::string_view getVal(size_t n)`
   Returns the token value at the specified index. Returns empty string if out of bounds.

8. **getPos**
   `size_t getPos() const`
   Returns the current parsing position.

9. **peek**
   `template <TokenType type> bool peek() const`
   Checks if the next token matches the specified type.

10. **regex**
    `template <typename arr_t> void regex(const arr_t& action_t)`
    Iterates through an array of action rules. If the current token type matches a rule's type, executes the associated action.

# Stack Operation Functions (For Rule Actions)

When writing custom parsing logic in `Rule` actions, these helpers allow you to manipulate the dual stacks directly:

- `apply()`: Pops an operator and two operands, computes the result using the operator table, and pushes the result onto the value stack.
- `pushVal(Value v)`: Pushes a value onto the value stack.
- `pushOp(TokenType ty)`: Pushes an operator onto the operator stack.
- `topVal()`: Returns the top value of the value stack.
- `topOp()`: Returns the top operator of the operator stack.
- `popVal()`: Pops the top value from the value stack.
- `popOp()`: Pops the top operator from the operator stack.

# AST (v1.2.0)

The `AST` class provides a lightweight node tree builder plus a variable environment. Node factories return `std::unique_ptr<ASTNode>` for automatic memory management.

## Node Types

| Struct | Fields | Purpose |
|--------|--------|---------|
| `Number` | `double val` | numeric literal |
| `Str` | `std::string val` | string literal |
| `Var` | `std::string name` | variable reference |
| `Op` | `TokenType op`, `left`, `right` | binary operation |

## Factory Methods

```cpp
std::unique_ptr<ASTNode> make_number(double val);
std::unique_ptr<ASTNode> make_str(std::string s);
std::unique_ptr<ASTNode> make_var(std::string name);
std::unique_ptr<ASTNode> make_op(TokenType op,
    std::unique_ptr<ASTNode> left,
    std::unique_ptr<ASTNode> right);
```

## Environment

```cpp
Value& getVar(const std::string& name,
              const std::string& e_msg = "unknown variable: ");
void setVar(std::string name, Value val);
```

`getVar` throws if the name is not found. `setVar` silently ignores empty names.

## Root Holder

```cpp
void setRoot(std::unique_ptr<ASTNode> r);
const ASTNode* getRoot() const;
```

Users implement their own `eval(const ASTNode*)` — the `AST` class does not define evaluation semantics.

## Example

```cpp
class MyLang : public Parser {
public:
    Value eval(const ASTNode* node) {
        if (auto* n = std::get_if<Number>(&node->type)) return n->val;
        if (auto* s = std::get_if<Str>(&node->type))    return s->val;
        if (auto* v = std::get_if<Var>(&node->type))    return ast.getVar(v->name);
        if (auto* o = std::get_if<Op>(&node->type)) {
            Value l = eval(o->left.get());
            Value r = eval(o->right.get());
            return opTable.at(o->op)(l, r);
        }
        throw std::runtime_error("unknown node");
    }
};
```

# Performance (v1.2.1)

## What changed

- **Bucket-based operator lookup**: the original `wordTable` was scanned linearly on every token (31 comparisons). Now operators are grouped into 256 buckets indexed by their first character, so most tokens skip the operator table entirely, and operator tokens scan 1-3 entries instead of 31.
- **Character checks inlined**: `isSpace`, `isDigit`, `isAlpha`, `isAlnum` are now pure range comparisons. No `<cctype>` function calls in the hot path, no `static_cast<unsigned char>` noise.
- **Tokenizer reserve tuned**: `reserve(src.size() / 2)` prevents vector reallocation on large inputs.

## Benchmarks

Measured on Termux (Android, ARM64), GCC 14.2.1, `-O2 -std=c++20`.

| Input | Size | Tokens | Speed |
|-------|------|--------|-------|
| C++ code (10K lines) | 255 KB | 70,001 | **164 MB/s** |
| String-heavy | 32 KB | 4,001 | **430 MB/s** |
| Real C++ snippet | 559 B | 184 | 108 MB/s |
| Stress test (100K lines) | 2.62 MB | 700,001 | **152 MB/s** |

Speed went from ~40 MB/s (v1.2.0) to **152-430 MB/s** — a **4x improvement**.

## Memory

- **Zero-copy**: token values are `std::string_view` into the source buffer.
- **Per-token overhead**: ~18 bytes (16 bytes for `string_view` + 4 bytes for type tag + vector slack).
- A 2.62 MB source produces 700K tokens with ~12 MB RSS growth.

## Error handling

`token::tokenizer` is marked `noexcept`. If the internal `std::vector` fails to allocate (i.e. `std::bad_alloc`), the process terminates immediately via `std::terminate`. This is intentional: out-of-memory is a fatal condition that the caller cannot meaningfully recover from.

## Token correctness

A strict test suite of **150 cases** covers:

- All 36 `TokenType` values
- Greedy matching (`<=` vs `<` + `=`, `<<` vs `<=`)
- Negative number context (unary `-` vs binary `-`)
- Real C++ code fragments (`if`, `for`, pointers, `std::cout`)
- Boundary cases (empty input, unclosed strings, long tokens)

All 150 pass.