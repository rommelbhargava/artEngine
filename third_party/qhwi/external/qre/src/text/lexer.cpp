//
//  lexer.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <qre/text/lexer.h>
#include <qre/memory/BumpAllocator.h>
#include <qre/text/textutil.h>
#include <qre/text/unicode.h>

namespace qre
{

static constexpr const char* s_whitespace = " \r\n\t\v\f";

/**
 * @brief Returns the numeric value of a digit character in the given base.
 *
 * @param c    The character to evaluate.
 * @param base The numeric base (2–36).
 * @return The digit value, or -1 if the character is not a valid digit in the given base.
 *
 * @pre `2 <= base && base <= 36`
 */
static inline int digitValue(const char c, const int base)
{
    QRE_ASSERT_MSG(2 <= base && base <= 36, "Invalid base");

    int d;

    if ('0' <= c && c < '0' + (base < 10 ? base : 10))
    {
        d = c - '0';
    }
    else if ('A' <= c && c < 'A' + (base - 10))
    {
        d = 10 + c - 'A';
    }
    else if ('a' <= c && c < 'a' + (base - 10))
    {
        d = 10 + c - 'a';
    }
    else
    {
        d = -1;
    }

    return d;
}

/**
 * @brief Computes base raised to the given exponent using fast exponentiation by squaring.
 *
 * @param base     The base value.
 * @param exponent The non-negative integer exponent.
 * @return `base` raised to the power of `exponent`.
 */
// Implementation note: uses binary exponentiation (exponentiation by squaring) for O(log n) multiplications.
static inline double power(double base, unsigned int exponent)
{
    double result = 1.0;
    for (; exponent; exponent >>= 1)
    {
        if (exponent & 1)
        {
            result *= base;
        }
        base *= base;
    }

    return result;
}

/**
 * @brief Parses a sequence of up to `maxDigitCount` digits in the given base.
 *
 * @param val           Receives the parsed integer value.
 * @param s             Pointer to the first character of the digit sequence.
 * @param base          The numeric base (2–36).
 * @param maxDigitCount Maximum number of digits to consume.
 * @return The number of digits consumed.
 */
static size_t parseIntSeq(char32_t* val, const char* s, const int base, const int maxDigitCount)
{
    char32_t n = 0;
    int i;

    for (i = 0; i < maxDigitCount; ++i)
    {
        char c = s[i];
        int d = digitValue(c, base);
        if (d < 0)
        {
            break;
        }

        n = n * base + d;
    }

    *val = n;
    return i;
}

/**
 * @brief Converts a single escape sequence to its Unicode code point.
 *
 * Supports octal, hex, `\u`, `\U`, and single-character escape sequences.
 *
 * @param val    Receives the decoded code point on success. May be null.
 * @param strIn  Pointer to the leading backslash of the escape sequence.
 * @return Number of bytes consumed including the leading backslash, or 0 if the sequence is invalid.
 */
static size_t convertEscapeSeq(char32_t* val, const char* strIn)
{
    char32_t codePoint = 0;
    size_t len = 0;

    if (strIn[0] != '\\')
    {
        return 0;
    }

    switch (strIn[1])
    {
    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
        // octal sequence
        len = parseIntSeq(&codePoint, strIn + 1, 8, 3);
        if (len > 0)
        {
            len += 1;
        }
        break;
    case 'x':
        // hex sequence
        len = parseIntSeq(&codePoint, strIn + 2, 16, 8);
        if (len > 0)
        {
            len += 2;
        }
        break;
    case 'u':
        // 4-digit unicode code point
        if (parseIntSeq(&codePoint, strIn + 2, 16, 4) != 4 || (0xd800 <= codePoint && codePoint < 0xe000))
        {
            len = 0;
        }
        else
        {
            len = 6;
        }
        break;
    case 'U':
        // 8-digit unicode code point
        if (parseIntSeq(&codePoint, strIn + 2, 16, 8) != 8 || codePoint > 0x10ffffu)
        {
            len = 0;
        }
        else
        {
            len = 10;
        }
        break;
    case '\0':
        // dangling slash
        len = 0;
        break;
    case '"':
        codePoint = '"';
        len = 2;
        break;
    case '\\':
        codePoint = '\\';
        len = 2;
        break;
    case 'a':
        codePoint = '\a';
        len = 2;
        break;
    case 'b':
        codePoint = '\b';
        len = 2;
        break;
    case 'f':
        codePoint = '\f';
        len = 2;
        break;
    case 'n':
        codePoint = '\n';
        len = 2;
        break;
    case 'r':
        codePoint = '\r';
        len = 2;
        break;
    case 't':
        codePoint = '\t';
        len = 2;
        break;
    case 'v':
        codePoint = '\v';
        len = 2;
        break;
    default:
        codePoint = strIn[1];
        len = 2;
        break;
    }

    if (val && len > 0)
    {
        *val = codePoint;
    }
    return len;
}

/**
 * @brief Converts all escape sequences in a raw string token to UTF-8.
 *
 * Unicode escape sequences (`\u`, `\U`) are encoded as UTF-8. The input range
 * `[begin, end)` must start immediately after the opening quotation mark.
 *
 * @param strOut Output buffer. If null, the function performs a dry run and only counts bytes.
 * @param begin  Pointer to the first character after the opening quote.
 * @param end    Pointer one past the last character before the closing quote.
 * @return Number of bytes written (or that would be written), not including the null terminator.
 *         Returns 0 if an invalid escape sequence is encountered.
 */
static size_t convertString(char* strOut, const char* begin, const char* end)
{
    size_t count = 0;

    while (begin < end)
    {
        QRE_ASSERT(*begin != '\0');

        if (*begin == '\\')
        {
            char32_t c;
            size_t sz = convertEscapeSeq(&c, begin);
            if (!sz)
            {
                // invalid escape sequence
                return 0;
            }

            size_t cl = CharEncode(strOut, c);
            if (strOut)
            {
                strOut += cl;
            }
            begin += sz;
            count += cl;
        }
        else
        {
            char c = *begin++;
            if (strOut)
            {
                *strOut++ = c;
            }
            count += 1;
        }
    }

    if (strOut)
    {
        *strOut = '\0';
    }

    return count;
}

static inline bool isLeadingIdentifierChar(const char c)
{
    return ('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') || c == '_';
}

static inline bool isIdentifierChar(const char c)
{
    return isLeadingIdentifierChar(c) || ('0' <= c && c <= '9');
}

void Lexer::syntaxError(const char* msg)
{
    m_err = msg;
}

char Lexer::peekChar() const
{
    return m_at == m_end ? '\0' : *m_at;
}

char Lexer::getChar()
{
    if (m_at == m_end)
    {
        return '\0';
    }

    char c;
    if (m_at[0] == '\n' || (m_at[0] == '\r' && m_at[1] == '\n'))
    {
        ++m_line;
        m_chr = 1;
        m_at += m_at[0] == '\r' ? 2 : 1;
        c = '\n';
    }
    else
    {
        ++m_chr;
        c = *m_at++;
    }

    return c;
}

void Lexer::getChars(size_t n)
{
    while (n-- > 0)
    {
        getChar();
    }
}

bool Lexer::findChar(char c)
{
    for (;;)
    {
        char at = getChar();
        if (at == c)
        {
            return true;
        }
        else if (at == '\0')
        {
            return false;
        }
    }
}

bool Lexer::acceptChar(char c)
{
    if (peekChar() == c)
    {
        getChar();
        return true;
    }

    return false;
}

int Lexer::acceptChars(const char* chars)
{
    int c = peekChar();
    for (; *chars; ++chars)
    {
        if (*chars == c)
        {
            getChar();
            return c;
        }
    }

    return 0;
}

bool Lexer::matchString(const char* s, size_t len)
{
    QRE_ASSERT(s != nullptr);

    if (len == 0)
    {
        len = strlen(s);
    }

    if (!memcmp(m_at, s, len))
    {
        getChars(len);
        return true;
    }

    return false;
}

void Lexer::findString(const char* s)
{
    QRE_ASSERT(s != nullptr);

    while (peekChar() != '\0')
    {
        if (matchString(s))
        {
            return;
        }
        getChar();
    }
}

bool Lexer::getStringValue()
{
    if (!acceptChar('\"'))
    {
        return false;
    }

    int escape = 0;
    const char *begin = m_at, *end = m_at;
    for (;;)
    {
        int c = getChar();

        if (escape)
        {
            escape = 0;
        }
        else if (c == '\\')
        {
            size_t len = convertEscapeSeq(nullptr, m_at - 1);
            if (len == 0)
            {
                syntaxError("Invalid escape sequence.");
                return false;
            }
            getChars(len - 1);
        }
        else if (c == '\0')
        {
            syntaxError("Unterminated string literal.");
            return false;
        }
        else if (c == '\n')
        {
            syntaxError("Newline in string literal.");
            return false;
        }
        else if (c == '\"')
        {
            break;
        }

        ++end;
    }

    m_value.string.begin = begin;
    m_value.string.end = end;
    return true;
}

bool Lexer::getIdentifier()
{
    if (!isLeadingIdentifierChar(peekChar()))
    {
        return false;
    }

    const char* begin = m_at;
    const char* end = begin + 1;
    getChar();

    while (isIdentifierChar(peekChar()))
    {
        getChar();
        ++end;
    }

    m_value.string.begin = begin;
    m_value.string.end = end;

    return true;
}

// Implementation note: getDecimal parses IEEE 754 decimal and hexadecimal float literals,
// including optional exponent suffixes (e/E for decimal, p/P for hex). A plain integer
// without a decimal point or exponent is rejected so getInteger can handle it instead.
bool Lexer::getDecimal()
{
    const char* at = m_at;
    int base = 10;
    size_t mantissaLen = 0;

    if (*at < '0' || '9' < *at)
    {
        return false;
    }

    if (at[0] == '0' && (at[1] == 'x' || at[1] == 'X'))
    {
        mantissaLen += 2;
        base = 16;
        at += 2;
    }

    double result = 0.0;
    int digit;

    const char* begin = at;
    for (; (digit = digitValue(*at, base)) >= 0; ++at)
    {
        ++mantissaLen;
        result = result * base + digit;
    }

    if (at == begin)
    {
        return false;
    }

    bool decimal = *at == '.';

    if (decimal)
    {
        ++mantissaLen;
        double f = 0.0, e = 1.0;
        for (++at; (digit = digitValue(*at, base)) >= 0; ++at)
        {
            ++mantissaLen;
            f = f * base + digit;
            e *= base;
        }
        result += f / e;
    }

    bool exp10 = (*at == 'e' || *at == 'E');
    bool exp2 = (*at == 'p' || *at == 'P');

    if (!decimal && !exp10 && !exp2)
    {
        return false;
    }

    if (base == 16 && !exp2)
    {
        syntaxError("Missing exponent on hex float literal.");
        return false;
    }
    else if (base == 10 && exp2)
    {
        syntaxError("Invalid exponent suffix on float literal.");
        return false;
    }

    getChars(mantissaLen);

    if (exp10 || exp2)
    {
        getChar();
        ++at;

        int esign = 0;
        unsigned int e = 0;
        double factor;

        if (*at == '-')
        {
            getChar();
            esign = 1;
            ++at;
        }
        else if (*at == '+')
        {
            getChar();
            ++at;
        }

        const char* ebegin = at;
        for (; (digit = digitValue(*at, 10)) >= 0; ++at)
        {
            getChar();
            e = e * base + digit;
        }

        if (at == ebegin)
        {
            syntaxError("Missing float exponent.");
            return false;
        }

        if (exp2)
        {
            factor = power(2.0, e);
        }
        else
        {
            factor = power(10.0, e);
        }

        if (esign)
        {
            result /= factor;
        }
        else
        {
            result *= factor;
        }
    }

    // TODO: store type suffixes?
    acceptChars("fFlL");

    if (isIdentifierChar(peekChar()))
    {
        syntaxError("Invalid float suffix.");
        return false;
    }

    m_value.decimal = result;
    return true;
}

// Implementation note: getInteger parses decimal, hexadecimal (0x), binary (0b), and
// octal (0-prefixed) integer literals, consuming optional type suffixes (l, L, u, U).
bool Lexer::getInteger()
{
    const char* at = m_at;
    int base = 10;
    bool trunc = false;

    if (*at < '0' || '9' < *at)
    {
        return false;
    }

    if (*at == '0')
    {
        getChar();
        if (at[1] == 'x' || at[1] == 'X')
        {
            getChar();
            base = 16;
            at += 2;
            trunc = true;
        }
        else if (at[1] == 'b' || at[1] == 'B')
        {
            getChar();
            base = 2;
            at += 2;
            trunc = true;
        }
        else
        {
            base = 8;
            at += 1;
        }
    }

    unsigned long long n = 0;
    for (int d; (d = digitValue(*at, base)) >= 0; ++at)
    {
        getChar();
        n = n * base + d;
        trunc = false;
    }

    // "0" by itself is ok, but "0x" or "0b" by itself is not.
    if (trunc)
    {
        syntaxError("Invalid integer suffix.");
        return false;
    }

    // TODO: store type suffixes?
    if (acceptChars("lL"))
    {
        if (!acceptChars("uU"))
        {
            acceptChars("lL");
        }
    }
    else if (acceptChars("uU"))
    {
        if (acceptChars("lL"))
        {
            acceptChars("lL");
        }
    }

    if (isIdentifierChar(peekChar()))
    {
        syntaxError("Invalid integer suffix.");
        return false;
    }

    m_value.integer = n;
    return true;
}

bool Lexer::getCharacter()
{
    if (!acceptChar('\''))
    {
        return false;
    }

    char32_t c;
    if (peekChar() == '\\')
    {
        size_t len = convertEscapeSeq(&c, m_at);
        if (len == 0)
        {
            syntaxError("Invalid escape sequence in character literal.");
            return false;
        }

        getChars(len);
    }
    else
    {
        c = getChar();
    }

    if (!acceptChar('\''))
    {
        syntaxError("Unterminated character literal.");
        return false;
    }

    m_value.character = c;
    return true;
}

// Implementation note: getToken skips whitespace and comments, then dispatches to the
// appropriate literal parser or performs single/multi-character punctuation matching.
// Multi-character tokens are matched greedily (longest match wins).
Lexer::Token Lexer::getToken()
{
    // consume whitespace and comments
    for (;;)
    {
        while (acceptChars(s_whitespace))
            ;

        if (!m_blockCommentBegin.empty() && matchString(m_blockCommentBegin.data(), m_blockCommentBegin.size()))
        {
            findString(m_blockCommentEnd.data());
        }
        else if (!m_blockCommentEnd.empty() && matchString(m_blockCommentEnd.data(), m_blockCommentEnd.size()))
        {
            syntaxError("Unmatched block comment end marker.");
            return Token::Error;
        }
        else if (!m_eolComment.empty() && matchString(m_eolComment.data(), m_eolComment.size()))
        {
            findChar('\n');
        }
        else
        {
            break;
        }
    }

    if (getStringValue())
    {
        return Token::String;
    }
    else if (!m_err && getIdentifier())
    {
        return Token::Identifier;
    }
    else if (!m_err && getDecimal())
    {
        return Token::Decimal;
    }
    else if (!m_err && getInteger())
    {
        return Token::Integer;
    }
    else if (!m_err && getCharacter())
    {
        return Token::Character;
    }

    if (m_err)
    {
        return Token::Error;
    }

    char c = getChar();
    switch (c)
    {
    case '\0':
        return Token::Eof;
    case '(':
        return Token::LeftParen;
    case ')':
        return Token::RightParen;
    case '[':
        return Token::LeftBracket;
    case ']':
        return Token::RightBracket;
    case '{':
        return Token::LeftBrace;
    case '}':
        return Token::RightBrace;
    case '\\':
        return Token::Backslash;
    case ':':
        if (acceptChar(':'))
        {
            return Token::Scope;
        }
        else
        {
            return Token::Colon;
        }
    case ';':
        return Token::Semicolon;
    case ',':
        return Token::Comma;
    case '#':
        return Token::Hash;
    case '$':
        return Token::Dollar;
    case '@':
        return Token::At;
    case '`':
        return Token::Backtick;
    case '.':
        if (acceptChar('.'))
        {
            if (acceptChar('.'))
            {
                return Token::Ellipsis;
            }
            else if (acceptChar('='))
            {
                return Token::ClosedRange;
            }
            else
            {
                return Token::Range;
            }
        }
        else
        {
            return Token::Dot;
        }
    case '=':
        if (acceptChar('='))
        {
            return Token::Equal;
        }
        else if (acceptChar('>'))
        {
            return Token::Lambda;
        }
        else
        {
            return Token::Assign;
        }
    case '!':
        if (acceptChar('='))
        {
            return Token::NotEqual;
        }
        else
        {
            return Token::Not;
        }
    case '-':
        if (acceptChar('-'))
        {
            return Token::Decrement;
        }
        else if (acceptChar('>'))
        {
            return Token::Arrow;
        }
        else if (acceptChar('='))
        {
            return Token::SubAssign;
        }
        else
        {
            return Token::Minus;
        }
    case '<':
        if (acceptChar('='))
        {
            return Token::LessEqual;
        }
        else if (acceptChar('<'))
        {
            if (acceptChar('='))
            {
                return Token::ShiftLeftAssign;
            }
            else
            {
                return Token::ShiftLeft;
            }
        }
        else
        {
            return Token::LessThan;
        }
    case '>':
        if (acceptChar('='))
        {
            return Token::GreaterEqual;
        }
        else if (acceptChar('>'))
        {
            if (acceptChar('='))
            {
                return Token::ShiftRightAssign;
            }
            else
            {
                return Token::ShiftRight;
            }
        }
        else
        {
            return Token::GreaterThan;
        }
    case '&':
        if (acceptChar('&'))
        {
            return Token::LogicalAnd;
        }
        else if (acceptChar('='))
        {
            return Token::AndAssign;
        }
        else
        {
            return Token::BitwiseAnd;
        }
    case '|':
        if (acceptChar('|'))
        {
            return Token::LogicalOr;
        }
        else if (acceptChar('='))
        {
            return Token::OrAssign;
        }
        else
        {
            return Token::BitwiseOr;
        }
    case '^':
        if (acceptChar('^'))
        {
            return Token::LogicalXor;
        }
        else if (acceptChar('='))
        {
            return Token::XorAssign;
        }
        else
        {
            return Token::BitwiseXor;
        }
    case '+':
        if (acceptChar('+'))
        {
            return Token::Increment;
        }
        else if (acceptChar('='))
        {
            return Token::AddAssign;
        }
        else
        {
            return Token::Plus;
        }
    case '~':
        if (acceptChar('='))
        {
            return Token::NotAssign;
        }
        else
        {
            return Token::BitwiseNot;
        }
    case '*':
        if (acceptChar('='))
        {
            return Token::MulAssign;
        }
        else
        {
            return Token::Star;
        }
    case '/':
        if (acceptChar('='))
        {
            return Token::DivAssign;
        }
        else
        {
            return Token::Slash;
        }
    case '%':
        if (acceptChar('='))
        {
            return Token::ModAssign;
        }
        else
        {
            return Token::Modulus;
        }
    case '?':
        if (acceptChar('?'))
        {
            return Token::NullCoalesce;
        }
        else
        {
            return Token::Conditional;
        }
    }

    return Token::Error;
}

void Lexer::getNextToken()
{
    if (!m_err && m_curToken != Token::Eof)
    {
        m_curToken = getToken();
    }
}

Lexer::Lexer(BumpAllocator& mem_)
    : m_mem(mem_)
    , m_eolComment()
    , m_blockCommentBegin()
    , m_blockCommentEnd()
    , m_strings(mem_)
    , m_curToken(Token::Error)
    , m_line(1)
    , m_chr(1)
    , m_at(nullptr)
    , m_end(nullptr)
    , m_err(nullptr)
    , m_value()
{
}

void Lexer::LexString(const Input& input)
{
    QRE_ASSERT_MSG(input.begin, "begin string is empty");
    QRE_ASSERT_MSG((input.blockCommentBegin == nullptr) == (input.blockCommentEnd == nullptr), "Both nesting comment begin and end must be null or non-null.");
    QRE_ASSERT_MSG(input.eolComment == nullptr || strpbrk(input.eolComment, s_whitespace) == nullptr, "Comment marker cannot contain whitespace.");
    QRE_ASSERT_MSG(input.blockCommentBegin == nullptr || strpbrk(input.blockCommentBegin, s_whitespace) == nullptr, "Comment marker cannot contain whitespace.");
    QRE_ASSERT_MSG(input.blockCommentEnd == nullptr || strpbrk(input.blockCommentEnd, s_whitespace) == nullptr, "Comment marker cannot contain whitespace.");

    if (input.eolComment)
    {
        m_eolComment = input.eolComment;
    }
    if (input.blockCommentBegin)
    {
        m_blockCommentBegin = input.blockCommentBegin;
    }
    if (input.blockCommentEnd)
    {
        m_blockCommentEnd = input.blockCommentEnd;
    }
    m_curToken = Token::Error;
    m_at = input.begin;
    m_end = input.end ? input.end : input.begin + strlen(input.begin);
    m_line = 1;
    m_chr = 1;
    m_err = nullptr;
    m_value.string.begin = m_value.string.end = nullptr;
    getNextToken();
}

bool Lexer::AcceptToken(Token token)
{
    if (m_err)
    {
        return false;
    }

    if (m_curToken == token)
    {
        getNextToken();
        return true;
    }

    return false;
}

Lexer::Token Lexer::AcceptTokens(std::span<const Token> tokens)
{
    if (m_err)
    {
        return Token::Error;
    }

    for (auto token : tokens)
    {
        if (m_curToken == token)
        {
            getNextToken();
            return token;
        }
    }

    return Token::Error;
}

Lexer::Token Lexer::PeekToken() const
{
    if (!m_err)
    {
        return m_curToken;
    }

    return Token::Error;
}

bool Lexer::AcceptIdentifier(const char** value)
{
    if (m_curToken == Token::Identifier)
    {
        if (value)
        {
            // Identifiers are pure ASCII so no escape conversion is needed.
            // We intern the string: if an identical identifier has been seen before,
            // restore the allocator to the mark and return the existing pointer.
            const size_t mark = m_mem.Size();

            const size_t len = m_value.string.end - m_value.string.begin;
            char* strOut = static_cast<char*>(m_mem.Alloc(len + 1, 1));
            memcpy(strOut, m_value.string.begin, len);
            strOut[len] = '\0';

            auto internedString = m_mem.New<InternedString>();
            if (!strOut || !internedString)
            {
                syntaxError("Out of memory.");
                return false;
            }

            const std::string_view key(strOut, len);
            auto existing = m_strings.Get(key);
            if (existing)
            {
                // Already interned: reuse the existing pointer and reclaim the allocation.
                *value = existing->key.data();
                m_mem.Restore(mark);
            }
            else
            {
                m_strings.InsertOrReplace(key, internedString);
                *value = strOut;
            }
        }

        getNextToken();
        return true;
    }

    return false;
}

bool Lexer::AcceptKeyword(const char* keyword)
{
    if (m_curToken == Token::Identifier)
    {
        ptrdiff_t len = m_value.string.end - m_value.string.begin;
        if (!memcmp(m_value.string.begin, keyword, len))
        {
            getNextToken();
            return true;
        }
    }

    return false;
}

bool Lexer::AcceptDecimal(double* value)
{
    if (m_curToken == Token::Decimal)
    {
        if (value)
        {
            *value = m_value.decimal;
        }
        getNextToken();
        return true;
    }

    return false;
}

bool Lexer::AcceptInteger(unsigned long long* value)
{
    if (m_curToken == Token::Integer)
    {
        if (value)
        {
            *value = m_value.integer;
        }
        getNextToken();
        return true;
    }

    return false;
}

bool Lexer::AcceptString(const char** value)
{
    if (m_curToken == Token::String)
    {
        if (value)
        {
            // Two-pass approach: first call convertString with a null output to measure the
            // required buffer size, then allocate and convert in a second pass.
            // Strings are interned: if an identical string has been seen before, restore the
            // allocator to the mark and return the existing pointer.
            const size_t mark = m_mem.Size();

            const size_t len = convertString(nullptr, m_value.string.begin, m_value.string.end);
            char* strOut = static_cast<char*>(m_mem.Alloc(len + 1, 1));
            auto internedString = m_mem.New<InternedString>();
            if (!strOut || !internedString)
            {
                syntaxError("Out of memory.");
                return false;
            }

            convertString(strOut, m_value.string.begin, m_value.string.end);
            const std::string_view key(strOut, len);

            auto existing = m_strings.Get(key);
            if (existing)
            {
                // Already interned: reuse the existing pointer and reclaim the allocation.
                *value = existing->key.data();
                m_mem.Restore(mark);
            }
            else
            {
                m_strings.InsertOrReplace(key, internedString);
                *value = strOut;
            }
        }

        getNextToken();
        return true;
    }

    return false;
}

bool Lexer::AcceptCharacter(uint32_t* value)
{
    if (m_curToken == Token::Character)
    {
        if (value)
        {
            *value = m_value.character;
        }
        getNextToken();
        return true;
    }

    return false;
}

} //namespace qre
