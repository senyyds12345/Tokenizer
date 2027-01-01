# READ ME!!!!!
Make sure to use C++20 to compile!!!!
Because i used `std::to_array`

This update includes a lot of API refactoring. Make sure to check out the new docs!

> **Note: The document isn't finished yet**
# Quick Start
`Token.hpp` provides a function for quickly tokenizing strings

Function Prototype
```cpp
std::vector<Token> tokenizer(const std::string& src);
```
It is located in the namespace `token`

To use it, just pass in a string.

```cpp

int main()
{
    std::vector<Token> toks = token::tokenizer("1+1=2");
}
```

Just receive the `std::vector<Token>` returned by the function.

> Before v2.0.0, token::tokenizer required passing in types and values containers

# Parser
Parser is a base class. It comes with a bunch of built-in utility functions to help with syntax analysis.

Just use it by inheriting directly

```cpp
class MyParser : public Parser {
    using Parser::Parser;
    // ...
};
```

> **tips**: The `Parser` **doesn't support passing in r-values**, it can cause **dangling references**!

## Tool List

| Function | Destription |
| :------- | :----------:|
| `void eat()` | Advance cursor |  
| `const Token* match(size_t n, TokenType type, std::string_view val = "")` | Match the type or value of a certain position |
| `static const Token* expect(const Token* tok, const std::string& msg = "Syntax Error")` | Receive the return value of `match`, and if the match fails, throw an exception with the message `msg` |
| `TokenType peekPrev()` | Return to the previous `TokenType` |
| `TokenType getType(size_t n)` | Get the `TokenType` at any position |
| `std::string_view getVal(size_t n)` | Get the `value` at any position |
| `[[nodiscard]] size_t getPos() const` | Get the `pos`, but the return value **can't be ignored** |
| `template <TokenType type> [[nodiscard]] bool peek() const` | Check if the next `TokenType` is equal to `type` |
| `template <typename arr_t> void regex(const arr_t& action_t)` | Iterate through a `Rule` container and execute an `action` |
| `static int prec(TokenType t)` | Return symbol precedence |

## Shunting-Yard
Inside the parser, there are two stack containers, `ops` and `vals`, which are the operator stack and the value stack.
```cpp
protected:
    std::stack<TokenType> ops;
    std::stack<Value> vals;
```
You can use operation functions to do syntax analysis
### Tool List
| Function | Destription |
| :------- | :----------:|
| `void apply()` | Take the symbol from `ops` and the two numbers from `vals` to perform the corresponding operation |
| `void pushVal(Value v)` | Push a number into `vals` |
| `void pushOp(TokenType ty)` | Push a symbol onto `ops` |
| `[[nodiscard]] const Value& topVal() const` | Return the top element of `vals` |
| `[[nodiscard]] TokenType topOp() const` | Return the top element of `ops` |
| `void popVal()` | Pop the top element of `vals` |
| `void popOp()` | Pop the top element of `ops` |
## Other
| Field | Destription |
| :---- | :----------:|
| `cuType` | Current `TokenType` |
| `cuVal` | Current `value` |

# `Token` Struct
The `Token` struct has two members, `type` and `value`.
```cpp
// Token structure
struct Token 
{
    TokenType type{FIN};
    std::string_view value;
};
```
## Operator of `Token`
| Function | Destription |
| :------- | :----------:|
| `inline std::ostream& operator<<(std::ostream& os, const Token& tok)` | Overload `<<` so it can be output with `std::cout` |