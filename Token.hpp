#ifndef Token_H

#define Token_H

#include <cstddef>
#include <functional>
#include <cstring>
#include <memory>
#include <cstdint>
#include <stack>
#include <cmath>
#include <string>
#include <cctype>
#include <array>
#include <string_view>
#include <ostream>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

struct Token;

using Value = std::variant<
    double,
    std::string,
    bool
>;

namespace {
double num(const Value& v, const char* op) {
    if (auto* p = std::get_if<double>(&v)) return *p;
    throw std::runtime_error(std::string(op) + " 类型不匹配");
}
bool boolean(const Value& v, const char* op) {
    if (auto* p = std::get_if<bool>(&v)) return *p;
    throw std::runtime_error(std::string(op) + " 类型不匹配");
}
}


namespace token {
    std::vector<Token> tokenizer(const std::string& src) noexcept;
}

enum TokenType : std::uint8_t
{
    NUM,  // Numbers (including decimals)
    SUM,  // +
    MIN,  // -
    MUL,  // * or ×
    DEL,    // / or ÷
    LP,    // (
    RP,    // )
    COM,  // ,
    POW,  // ^
    FIN, // End of file
    PUN,   // .
    STR,  // "a"
    ENG,   // hello or _hello or hello123
    NE,   // !=
    GE,   // >=
    LE,   // <=
    EQ,   // ==
    GT,   // >
    LT,    // <
    ASS,   // =
    SEM,    // ;
    NOT,    // !
    E_FLOAT,    // Error float(1.2.3.4)
    COL,  // :
    SCO,  // ::
    LCB,   // {
    RCB,   // }
    PRE,  // #
    SHLE,   // <<
    SHRI,   // >>
    AND,   // &&
    OR,   // ||
    AT,   // @
    BAND,  // &
    BOR,   // |
    UNK   // unknown
};

struct OpEntry
{
    std::string_view sym;
    TokenType type;
};

// Token structure
struct Token 
{
    TokenType type{FIN};
    std::string_view value;
};

// Parser::regex Rule
struct Rule
{
    TokenType type;
    std::function<void()> action;
};

// AST Node
struct ASTNode;

struct Number {
    double val;
    Number() : val(0) {}
    Number(double v) : val(v) {}
};

struct Op {
    TokenType op;
    std::unique_ptr<ASTNode> left;
    std::unique_ptr<ASTNode> right;
    Op(TokenType o, std::unique_ptr<ASTNode> le, std::unique_ptr<ASTNode> ri)
        : op(o), left(std::move(le)), right(std::move(ri)) {}
};

struct Str {
    std::string val;
    Str(std::string v)
        : val(std::move(v)) {}
};

struct Var {
    std::string name;
    Var(std::string n)
        : name(std::move(n)) {}
};

struct ASTNode {
    std::variant<Number, Op, Str, Var> type;
};

class AST {
private:
    std::unordered_map<std::string, Value> env;
    std::unique_ptr<ASTNode> root;
public:

    void setRoot(std::unique_ptr<ASTNode> r) {
        root = std::move(r);
    }

    [[nodiscard]] const ASTNode* getRoot() const {
        return root.get();
    }

    Value& getVar(const std::string& name, const std::string& e_msg = "unknown variable: ") {
        auto it = env.find(name);
        if (it == env.end())
            throw std::runtime_error(e_msg + name);
        return it->second;
    }

    void setVar(std::string name, Value val) {
        if (!name.empty())
            env[std::move(name)] = std::move(val);
    }

    static std::unique_ptr<ASTNode> makeNumber(double val) {
        auto node = std::make_unique<ASTNode>();
        node->type = Number(val);
        return node;
    }

    static std::unique_ptr<ASTNode> makeOp(TokenType op, std::unique_ptr<ASTNode> left, std::unique_ptr<ASTNode> right) {
        auto node = std::make_unique<ASTNode>();
        node->type = Op(op, std::move(left), std::move(right));
        return node;
    }

    static std::unique_ptr<ASTNode> makeStr(std::string s) {
        auto node = std::make_unique<ASTNode>();
        node->type = Str(std::move(s));
        return node;
    }

    static std::unique_ptr<ASTNode> makeVar(std::string name) {
        auto node = std::make_unique<ASTNode>();
        node->type = Var(std::move(name));
        return node;
    }
    
    void clear()
    {
        env.clear();
        root.reset();
    }
};

class Lexer
{
private:
    size_t pos{0};
    Token token;
    const std::string& src;
    static constexpr std::array<char, 8> negCtx = {{
        '+', '-', '*', '/', '^',
        '(', ',', '='
    }};
    static inline const auto buckets = []() {
        static constexpr auto entries = std::to_array<OpEntry>({
            {">=", GE}, {"<=", LE}, {"!=", NE}, {"==", EQ},
            {"::", SCO}, {"<<", SHLE}, {">>", SHRI},
            {"&&", AND}, {"||", OR},
            {"+", SUM}, {"*", MUL}, {"×", MUL}, {"÷", DEL},
            {"|", BOR}, {"^", POW}, {"&", BAND}, {"/", DEL},
            {"(", LP}, {")", RP}, {",", COM}, {".", PUN},
            {"<", LT}, {"#", PRE}, {">", GT}, {"=", ASS},
            {";", SEM}, {":", COL}, {"@", AT}, {"{", LCB},
            {"}", RCB}, {"!", NOT}
        });
        std::array<std::vector<OpEntry>, 256> b;
        for (const auto& e : entries)
            if (!e.sym.empty())
                b[(unsigned char)e.sym[0]].push_back(e);
        return b;
    }();
    // Stop ctype from being slow
    static bool isSpace(char c) {
        return c == ' ' || c == '\t' || c == '\n' ||
               c == '\r' || c == '\f' || c == '\v';
    }
    static bool isDigit(char c) {
        return c >= '0' && c <= '9';
    }
    static bool isAlpha(char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    }
    static bool isAlnum(char c) {
        return isAlpha(c) || isDigit(c);
    }
    
    void parserNumber()
    {
        int count = 0;
        while (pos < src.size() && (isDigit(src[pos]) || src[pos] == '.')) {
            if (src[pos] == '.')
            {
                count++;
            }
            if (count >= 2)
            {
                token.type = E_FLOAT;
            }
            pos++;
        }
    }
    
    [[nodiscard]] bool notEnd() const
    {
        return pos < src.size();
    }
    
    void clearToken()
    {
        token.type = UNK;
        token.value = {};
    }
    
    void skipSpace() 
    {
        while (notEnd() && isSpace(src[pos])) pos++;
    }
    
    [[nodiscard]] bool atEnd() const
    {
        return pos >= src.size();
    }
    
    [[nodiscard]] char cur() const
    {
        return notEnd() ? src[pos] : '\0';
    }
    
    void lexNumber()
    {
        token.type = NUM;
        size_t start = pos;
        parserNumber();
        token.value = std::string_view(src.data() + start, pos - start);
    }
    
    [[nodiscard]] bool isEngStart() const
    {
        return notEnd() && (isAlpha(src[pos]) || src[pos] == '_');
    }
    
    [[nodiscard]] bool isStr() const
    {
        return notEnd() && src[pos] == '"';
    }
    
    void lexEng()
    {
        token.type = ENG;
        size_t start = pos;
        while (notEnd() && (isAlnum(src[pos]) || src[pos] == '_'))
        {
            pos++;
        }
        token.value = std::string_view(src.data() + start, pos - start);
    }
    
    void lexStr()
    {
        token.type = STR;
        size_t start = pos;
        pos++;
        while (pos < src.size() && src[pos] != '"')
        {
            if (src[pos] == '\\' && pos + 1 < src.size())
            {
                pos += 2;
            } else {
                pos++;
            }
        }
        
        if (pos >= src.size())
        {
            token.type = UNK;
            token.value = std::string_view(src.data() + start, pos - start);
            return;
        }
        
        token.value = std::string_view(src.data() + start, pos - start + 1);
        pos++;
    }
    
    [[nodiscard]] bool isNeg() const
    {
        return pos < src.size() && src[pos] == '-';
    }
    
    void lexNeg()
    {
        bool hasDigit = (pos + 1 < src.size()) && isDigit(src[pos + 1]);

        if (!hasDigit) {
            token.type = MIN;
            token.value = "-";
            pos++;
            return;
        }
        
        bool isNegCtx = (pos == 0);
        if (!isNegCtx) {
            size_t prev = pos - 1;
            while (prev > 0 && isSpace(src[prev])) prev--;
            for (const char& ctx : negCtx) {
                if (src[prev] == ctx) { isNegCtx = true; break; }
            }
        }

        if (isNegCtx) {
            token.type = NUM;
            size_t start = pos;
            pos++;
            parserNumber();
            token.value = std::string_view(src.data() + start, pos - start);
            return;
        }

        token.type = MIN;
        token.value = "-";
        pos++;
    }
    
    void lexSymbol()
    {
        const char* data = src.data();
        size_t len = src.size();
        auto c = static_cast<unsigned char>(cur());
        const auto& bucket = buckets[c];
        for (const auto& entry : bucket) {
            size_t symLen = entry.sym.size();
            if (pos + symLen <= len && memcmp(data + pos, entry.sym.data(), symLen) == 0) {
                token.type = entry.type;
                token.value = entry.sym;
                pos += symLen;
                return;
            }
        }
        token.type = UNK;
        token.value = std::string_view(&src[pos], 1);
        pos++;
    }
    
public:
    Lexer(const std::string& src) : src(src)
    {
        token.value = {};
        token.type = UNK;
    }
    Token* nextToken()
    {
        // Code borrowed from my other parser
        clearToken();
        skipSpace();
        if (atEnd()) {
            token.type = FIN;
            return &token;
        }
        if (isDigit(cur())) {
            lexNumber();
            return &token;
        }
        if (isEngStart()) {
            lexEng();
            return &token;
        }
        if (isStr()) {
            lexStr();
            return &token;
        }
        if (isNeg()) {
            lexNeg();
            return &token;
        }
        lexSymbol();
        return &token;
    }
};

// 提供给用户的基类 不是拿来直接用的
class Parser {
private:
    const std::string& src;
    std::vector<Token> toks;
protected:
    std::stack<TokenType> ops;
    std::stack<Value> vals;
    size_t pos{0};
    
    static inline const std::unordered_map<TokenType, std::function<Value(const Value&, const Value&)>> opTable = {
        {SUM, [](const Value& a, const Value& b) -> Value {
            if (auto* x = std::get_if<double>(&a))
                if (auto* y = std::get_if<double>(&b)) return *x + *y;
            if (auto* x = std::get_if<std::string>(&a))
                if (auto* y = std::get_if<std::string>(&b)) return *x + *y;
            throw std::runtime_error("+ 类型不匹配");
        }},
        {MIN, [](const Value& a, const Value& b) -> Value { return num(a,"-")  - num(b,"-"); }},
        {MUL, [](const Value& a, const Value& b) -> Value { return num(a,"*")  * num(b,"*"); }},
        {DEL, [](const Value& a, const Value& b) -> Value { return num(a,"/")  / num(b,"/"); }},
        {POW, [](const Value& a, const Value& b) -> Value { return std::pow(num(a,"^"), num(b,"^")); }},
        {EQ,  [](const Value& a, const Value& b) -> Value { return num(a,"==") == num(b,"=="); }},
        {NE,  [](const Value& a, const Value& b) -> Value { return num(a,"!=") != num(b,"!="); }},
        {GE,  [](const Value& a, const Value& b) -> Value { return num(a,">=") >= num(b,">="); }},
        {LE,  [](const Value& a, const Value& b) -> Value { return num(a,"<=") <= num(b,"<="); }},
        {GT,  [](const Value& a, const Value& b) -> Value { return num(a,">")  >  num(b,">"); }},
        {LT,  [](const Value& a, const Value& b) -> Value { return num(a,"<")  <  num(b,"<"); }},
        {AND, [](const Value& a, const Value& b) -> Value { return boolean(a,"&&") && boolean(b,"&&"); }},
        {OR,  [](const Value& a, const Value& b) -> Value { return boolean(a,"||") || boolean(b,"||"); }},
    };

public:
    TokenType cuTy;
    std::string_view cuVal;
    AST ast;

    Parser(const std::string& s) : src(s)
    {
        toks = token::tokenizer(this->src);
        if (toks.empty()) { cuTy = FIN; cuVal = ""; return; }
        cuTy = toks[pos].type;
        cuVal = toks[pos].value;
    }

    void eat() {
        pos++;
        if (pos >= toks.size()) {
            cuTy = FIN;
            cuVal = "";
            return;
        }
        cuTy = toks[pos].type;
        cuVal = toks[pos].value;
    }

    const Token* match(size_t n, TokenType type, std::string_view val = "")
    {
        if (n >= toks.size() || toks[n].type != type || (!val.empty() && toks[n].value != val)) return nullptr;
        return &toks[n];
    }

    static const Token* expect(const Token* tok, const std::string& msg = "Syntax Error")
    {
        if (!tok)
            throw std::runtime_error(msg);
        return tok;
    }
    
    TokenType peekPrev()
    {
        if (pos >= 1)
        {
            return toks[pos - 1].type;
        }
        return UNK;
    }

    TokenType getType(size_t n)
    {
        if (n >= toks.size()) return UNK;
        return toks[n].type;
    }

    std::string_view getVal(size_t n)
    {
        if (n >= toks.size()) return "";
        return toks[n].value;
    }

    [[nodiscard]] size_t getPos() const
    {
        return pos;
    }

    template <TokenType type>
    [[nodiscard]] bool peek() const
    {
        if (pos + 1 >= toks.size()) return false;
        return toks[pos + 1].type == type;
    }

    template <typename arr_t>
    void regex(const arr_t& action_t)
    {
        for (const auto& table : action_t) {
            if (pos < toks.size() && cuTy == table.type) {
                table.action();
            }
        }
    }
    // 栈操作函数 请在Rule结构体的action函数使用
    void apply() {
        if (vals.size() < 2 || ops.empty()) return;
        TokenType op = ops.top(); ops.pop();
        Value b = std::move(vals.top()); vals.pop();
        Value a = std::move(vals.top()); vals.pop();
        vals.push(opTable.at(op)(a, b));
    }

    void pushVal(Value v) {
        vals.push(std::move(v));
    }

    void pushOp(TokenType ty) {
        ops.push(ty);
    }

    [[nodiscard]] const Value& topVal() const {
        return vals.top();
    }

    [[nodiscard]] TokenType topOp() const {
        return ops.top();
    }

    void popVal() {
        vals.pop();
    }

    void popOp() {
        ops.pop();
    }
    
    static int prec(TokenType t) {
        switch (t) {
            case OR: return 1;
            case AND: return 2;
            case EQ:
            case NE: return 3;
            case LT:
            case GT:
            case LE:
            case GE: return 4;
            case SUM:
            case MIN: return 5;
            case MUL:
            case DEL: return 6;
            case POW: return 7;
            default:  return -1;
        }
    }
    
    Parser(const Parser&) = delete;
    Parser& operator=(const Parser&) = delete;
    Parser(Parser&&) = delete;
    Parser(std::string&&) = delete;
    Parser& operator=(Parser&&) = delete;
};

inline std::ostream& operator<<(std::ostream& os, const Token& tok)
{
    os << "[" << +tok.type << ", ";
    if (tok.value.empty())
    {
        os << "<empty>]";
    } else
    {
        os << tok.value << "]";
    }
    return os;
}

namespace token
{
    // It is recommended to compile with the -O2 parameter
    inline std::vector<Token> tokenizer(const std::string& src) noexcept    // NOLINT(bugprone-exception-escape)
    {
        Lexer lex(src);
        std::vector<Token> toks;
        toks.reserve(src.size());
        while (true)
        {
            Token* tok = lex.nextToken();
            toks.emplace_back(Token{tok->type, tok->value});
            if (tok->type == FIN) return toks;
        }
    }
}
#endif // ! Token_H
