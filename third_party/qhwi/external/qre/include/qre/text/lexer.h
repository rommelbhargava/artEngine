//
//  lexer.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_LEXER_H
#define QRE_LEXER_H

#include <qre/memory/IntrusiveList.h>
#include <span>
#include <string_view>

namespace qre
{

/**
 * @brief Tokenizes a character stream for use by parsers.
 *
 * Supports identifiers, string and numeric literals, and a broad set of
 * single- and multi-character punctuation tokens. Comment styles and the
 * input range are configured via the `Input` struct passed to `LexString`.
 */
class Lexer
{
public:
    /**
     * @brief Identifies the type of the current token.
     */
    enum class Token
    {
        Error,

        // Literals
        Identifier, // [A-Za-z_][A-Za-z0-9_]*
        String,
        Integer,
        Decimal,
        Character,

        LeftParen,        // '('
        RightParen,       // ')'
        LeftBracket,      // '['
        RightBracket,     // ']'
        LeftBrace,        // '{'
        RightBrace,       // '}'
        LessThan,         // '<'
        GreaterThan,      // '>'
        Plus,             // '+'
        Minus,            // '-'
        Star,             // '*'
        Slash,            // '/'
        Backslash,        // '\\'
        Modulus,          // '%'
        BitwiseNot,       // '~'
        BitwiseAnd,       // '&'
        BitwiseOr,        // '|'
        BitwiseXor,       // '^'
        Conditional,      // '?'
        Not,              // '!'
        Colon,            // ':'
        Semicolon,        // ';'
        Comma,            // ','
        Dot,              // '.'
        Assign,           // '='
        Hash,             // '#'
        Dollar,           // '$'
        At,               // '@'
        Backtick,         // '`'
        Equal,            // "=="
        NotEqual,         // "!="
        LessEqual,        // "<="
        GreaterEqual,     // ">="
        LogicalAnd,       // "&&"
        LogicalOr,        // "||"
        LogicalXor,       // "^^"
        ShiftLeft,        // "<<"
        ShiftRight,       // ">>"
        Increment,        // "++"
        Decrement,        // "--"
        Scope,            // "::"
        Arrow,            // "->"
        NotAssign,        // "~=",
        AndAssign,        // "&="
        OrAssign,         // "|="
        XorAssign,        // "^="
        AddAssign,        // "+="
        SubAssign,        // "-="
        MulAssign,        // "*="
        DivAssign,        // "/="
        ModAssign,        // "%="
        ShiftLeftAssign,  // "<<="
        ShiftRightAssign, //">>="
        Lambda,           // "=>"
        NullCoalesce,     // "??"
        Range,            // ".."
        ClosedRange,      // "..="
        Ellipsis,         // "..."

        Eof,
    };

    /**
     * @brief Describes the input range and comment style for a lexer session.
     */
    struct Input
    {
        const char* begin;                       ///< Pointer to the first character of the input.
        const char* end = nullptr;               ///< Pointer one past the last character. If null, lexes until the null terminator.
        const char* eolComment = nullptr;        ///< Optional end-of-line comment marker (e.g. "//"). Takes precedence over tokens.
        const char* blockCommentBegin = nullptr; ///< Optional block comment open marker (e.g. "/*"). Does not nest.
        const char* blockCommentEnd = nullptr;   ///< Optional block comment close marker (e.g. "*/").
    };

    explicit Lexer(BumpAllocator& mem);

    /**
     * @brief Initializes the lexer and begins tokenizing the given input.
     *
     * @param input Describes the character range and comment style to use.
     */
    void LexString(const Input& input);

    /**
     * @brief Returns the type of the next token without consuming it.
     *
     * @return The current lookahead token type.
     */
    Token PeekToken() const;

    /**
     * @brief Consumes the next token if it matches the given type.
     *
     * @param token The expected token type.
     * @return `true` if the token matched and was consumed; `false` otherwise.
     */
    bool AcceptToken(Token token);

    /**
     * @brief Consumes the next token if it matches any of the given types.
     *
     * @param tokens Span of acceptable token types.
     * @return The matched token type, or `Token::Error` if no match.
     */
    Token AcceptTokens(std::span<const Token> tokens);

    /**
     * @brief Consumes the next token if it is a decimal literal.
     *
     * @param value Receives the parsed value on success.
     * @return `true` if a decimal literal was consumed.
     */
    bool AcceptDecimal(double* value);

    /**
     * @brief Consumes the next token if it is an integer literal.
     *
     * @param value Receives the parsed value on success.
     * @return `true` if an integer literal was consumed.
     */
    bool AcceptInteger(unsigned long long* value);

    /**
     * @brief Consumes the next token if it is a string literal.
     *
     * @param value Receives a pointer to the interned string on success.
     *              The string is allocated from the lexer's BumpAllocator.
     * @return `true` if a string literal was consumed.
     */
    bool AcceptString(const char** value);

    /**
     * @brief Consumes the next token if it is a character literal.
     *
     * @param value Receives the Unicode code point on success.
     * @return `true` if a character literal was consumed.
     */
    bool AcceptCharacter(uint32_t* value);

    /**
     * @brief Consumes the next token if it is an identifier.
     *
     * @param value Receives a pointer to the interned identifier string on success.
     * @return `true` if an identifier was consumed.
     */
    bool AcceptIdentifier(const char** value);

    /**
     * @brief Consumes the next token if it is an identifier matching the given keyword.
     *
     * @param keyword The exact keyword string to match.
     * @return `true` if the keyword was matched and consumed.
     */
    bool AcceptKeyword(const char* keyword);

    /** @brief Returns the 1-based line number of the current token. */
    int CurrentLine() const { return m_line; }

    /** @brief Returns the 1-based character offset of the current token. */
    int CurrentChar() const { return m_chr; }

private:
    using StringTable = IntrusiveHashTable<std::string_view>;

    struct InternedString : public StringTable::Entry
    {
    };

    void syntaxError(const char* msg);
    char peekChar() const;
    char getChar();
    bool findChar(char c);
    void getChars(size_t n);
    bool acceptChar(char c);
    int acceptChars(const char* chars);
    bool matchString(const char* s, size_t len = 0);
    void findString(const char* s);
    bool getStringValue();
    bool getIdentifier();
    bool getDecimal();
    bool getInteger();
    bool getCharacter();
    Token getToken();
    void getNextToken();

    BumpAllocator& m_mem;
    std::string_view m_eolComment;
    std::string_view m_blockCommentBegin;
    std::string_view m_blockCommentEnd;
    StringTable m_strings;

    Token m_curToken;

    // current lexer position
    int m_line, m_chr;
    const char* m_at;
    const char* m_end;

    // error message, if the current token is LexerToken_Error
    const char* m_err;

    // value of the current token if it's a literal
    union
    {
        double decimal;
        unsigned long long integer;
        uint32_t character;

        struct
        {
            const char* begin;
            const char* end;
        } string;
    } m_value;
};

} //namespace qre

#endif // QRE_LEXER_H
