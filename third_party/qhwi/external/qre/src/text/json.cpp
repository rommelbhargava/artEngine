//
//  json.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <qre/text/json.h>
#include <qre/memory/BumpAllocator.h>
#include <qre/os/os.h>
#include <qre/text/lexer.h>
#include <qre/text/textutil.h>

#include <cstring>

namespace qre
{

struct JsonParser
{
public:
    JsonParser(BumpAllocator& mem_)
        : m_lex(mem_)
        , m_mem(mem_)
    {
    }

    Json* FromFile(Json::Error* errOpt, const char* fn);
    Json* FromString(Json::Error* errOpt, const char* begin, const char* end = nullptr);

private:
    void syntaxError(const char* message);

    Json* parseArray();
    Json* parseObject();
    Json* parseNumber();
    Json* parseString();
    Json* parseValue();

    Lexer m_lex;
    Json::Error m_err;
    BumpAllocator& m_mem;
};

void JsonParser::syntaxError(const char* message)
{
    m_err.message = message;
    m_err.lineNum = m_lex.CurrentLine();
    m_err.charNum = m_lex.CurrentChar();
}

// Implementation note: parseArray builds a linked list of JSON values by parsing
// comma-separated elements until a closing bracket is found. Since items are prepended
// to the list, it is reversed at the end to preserve document order.
Json* JsonParser::parseArray()
{
    if (!m_lex.AcceptToken(Lexer::Token::LeftBracket))
    {
        return nullptr;
    }

    Json* arr = Json::CreateArray(m_mem);
    if (QRE_COND_UNLIKELY(!arr))
    {
        syntaxError("Out of memory");
        return nullptr;
    }

    while (m_lex.PeekToken() != Lexer::Token::RightBracket)
    {
        Json* val = parseValue();
        if (!val)
        {
            return nullptr;
        }

        arr->AddArrayItem(val);

        if (!m_lex.AcceptToken(Lexer::Token::Comma))
        {
            break;
        }
    }

    if (!m_lex.AcceptToken(Lexer::Token::RightBracket))
    {
        syntaxError("Expected ']'");
        return nullptr;
    }

    arr->ReverseChildren();

    return arr;
}

// Implementation note: parseObject builds a linked list of JSON key-value pairs
// by parsing comma-separated elements until a closing brace is found. Like arrays,
// the children list is reversed before returning to preserve order.
Json* JsonParser::parseObject()
{
    if (!m_lex.AcceptToken(Lexer::Token::LeftBrace))
    {
        return nullptr;
    }

    Json* obj = Json::CreateObject(m_mem);
    if (QRE_COND_UNLIKELY(!obj))
    {
        syntaxError("Out of memory.");
        return nullptr;
    }

    while (m_lex.PeekToken() != Lexer::Token::RightBrace)
    {
        const char* name;
        if (!m_lex.AcceptString(&name))
        {
            return nullptr;
        }

        if (!m_lex.AcceptToken(Lexer::Token::Colon))
        {
            syntaxError("Expected ':'");
            return nullptr;
        }

        Json* val = parseValue();
        if (!val)
        {
            return nullptr;
        }

        obj->AddObjectItem(name, val);

        if (!m_lex.AcceptToken(Lexer::Token::Comma))
        {
            break;
        }
    }

    if (!m_lex.AcceptToken(Lexer::Token::RightBrace))
    {
        syntaxError("Expected '}'");
        return nullptr;
    }

    obj->ReverseChildren();

    return obj;
}

// Parse a JSON number. Accepts an optional leading '-', then tries a decimal (floating-point)
// token first; if that fails, falls back to an integer token and widens it to double.
Json* JsonParser::parseNumber()
{
    double d;
    const bool sign = m_lex.AcceptToken(Lexer::Token::Minus);

    if (!m_lex.AcceptDecimal(&d))
    {
        unsigned long long i;
        if (!m_lex.AcceptInteger(&i))
        {
            if (sign)
            {
                syntaxError("Expected numeric value.");
            }
            return nullptr;
        }

        d = double(i);
    }

    if (sign)
    {
        d = -d;
    }

    Json* obj = Json::CreateNumber(d, m_mem);
    if (QRE_COND_UNLIKELY(!obj))
    {
        syntaxError("Out of memory");
        return nullptr;
    }

    return obj;
}

Json* JsonParser::parseString()
{
    const char* str;
    if (!m_lex.AcceptString(&str))
    {
        return nullptr;
    }

    Json* obj = Json::CreateString(str, m_mem);
    if (QRE_COND_UNLIKELY(!obj))
    {
        syntaxError("Out of memory");
        return nullptr;
    }

    return obj;
}

Json* JsonParser::parseValue()
{
    Json* val = nullptr;

    val = parseString();
    if (m_err || val)
    {
        return val;
    }

    val = parseNumber();
    if (m_err || val)
    {
        return val;
    }

    if (m_lex.AcceptKeyword("true"))
    {
        val = Json::CreateTrue(m_mem);
        if (QRE_COND_UNLIKELY(!val))
        {
            syntaxError("Out of memory");
            return nullptr;
        }

        return val;
    }

    if (m_lex.AcceptKeyword("false"))
    {
        val = Json::CreateFalse(m_mem);
        if (QRE_COND_UNLIKELY(!val))
        {
            syntaxError("Out of memory");
            return nullptr;
        }

        return val;
    }

    if (m_lex.AcceptKeyword("null"))
    {
        val = Json::CreateNull(m_mem);
        if (QRE_COND_UNLIKELY(!val))
        {
            syntaxError("Out of memory");
            return nullptr;
        }

        return val;
    }

    val = parseObject();
    if (m_err || val)
    {
        return val;
    }

    val = parseArray();
    if (m_err || val)
    {
        return val;
    }

    syntaxError("Missing value");
    return nullptr;
}

Json* JsonParser::FromString(Json::Error* errOpt, const char* begin, const char* end)
{
    Lexer::Input lexerInput = {
        .begin = begin,
        .end = end,
    };
    m_lex.LexString(lexerInput);

    Json* doc = parseValue();
    if (errOpt)
    {
        *errOpt = m_err;
    }
    return doc;
}

Json* JsonParser::FromFile(Json::Error* errOpt, const char* fn)
{
    size_t len;
    void* fileData = OsFileMap(fn, &len);
    if (!fileData)
    {
        if (errOpt)
        {
            errOpt->message = "Could not open file";
            errOpt->lineNum = 0;
            errOpt->charNum = 0;
        }
        return nullptr;
    }
    const char* text = static_cast<const char*>(fileData);

    const Lexer::Input lexerInput = {
        .begin = text,
        .end = text + len,
    };
    m_lex.LexString(lexerInput);

    Json* doc = parseValue();
    if (errOpt)
    {
        *errOpt = m_err;
    }

    OsFileUnmap(fileData);
    return doc;
}

/**
 * @brief Recursively formats a JSON value into a string.
 *
 * @param value     The JSON value to format.
 * @param mem       Allocator used for the returned string and intermediate allocations.
 * @param depth     Current indentation depth.
 * @param formatted If true, includes whitespace and newlines for readability.
 * @return Null-terminated string containing the JSON representation.
 */
static char* printValue(const Json* value, BumpAllocator& mem, unsigned int depth, bool formatted);

/**
 * @brief Allocates and copies a string into the provided allocator.
 *
 * @param mem Allocator used for the new string.
 * @param str The source string to copy. Must not be null.
 * @param len Optional length to copy. If 0, uses strlen(str).
 * @return Null-terminated copy of the string.
 */
static char* printChars(BumpAllocator& mem, const char* str, size_t len = 0)
{
    QRE_ASSERT(str != nullptr);

    if (len == 0)
    {
        len = strlen(str);
    }

    char* ret = static_cast<char*>(mem.Alloc(len + 1, 1));
    if (ret)
    {
        memcpy(ret, str, len);
        ret[len] = '\0';
    }
    return ret;
}

/**
 * @brief Escapes a string for JSON output.
 *
 * Handles control characters, quotes, and backslashes. Assumes UTF-8 input
 * and output, so it doesn't handle combining pairs.
 *
 * @param str The string to escape. If null, returns an empty JSON string ("").
 * @param mem Allocator used for the returned string.
 * @return Null-terminated JSON string literal, including enclosing quotes.
 */
static char* formatString(const char* str, BumpAllocator& mem)
{
    static const char* escapedChars = "\\/\"'\b\r\n\t\f";
    static const char* escapeSeq = "\\/\"'brntf";

    if (!str)
    {
        return printChars(mem, "\"\"");
    }

    size_t len = 0;
    for (const unsigned char* c = reinterpret_cast<const unsigned char*>(str); *c; ++c)
    {
        if (strchr(escapedChars, *c))
        {
            len += 2;
        }
        else if (*c < 32)
        {
            len += 6;
        }
        else
        {
            ++len;
        }
    }

    const size_t bufSz = len + 2 + 1;
    char* out = static_cast<char*>(mem.Alloc(bufSz, 1));
    char* dst = out;

    *dst++ = '"';

    for (const unsigned char* c = reinterpret_cast<const unsigned char*>(str); *c; ++c)
    {
        const char* e = strchr(escapedChars, *c);
        if (e)
        {
            *dst++ = '\\';
            *dst++ = escapeSeq[e - escapedChars];
        }
        else if (*c < 32)
        {
            PrintfSafe(dst, bufSz - (dst - out), "\\u%04x", *c);
            dst += 6;
        }
        else
        {
            *dst++ = *c;
        }
    }

    *dst++ = '"';
    *dst++ = '\0';
    return out;
}

/**
 * @brief Formats a JSON object into a string.
 *
 * @param obj       The JSON object to format.
 * @param mem       Allocator used for the returned string and intermediate array.
 * @param depth     Current indentation depth.
 * @param formatted If true, includes whitespace and newlines.
 * @return Null-terminated string containing the formatted object.
 *
 * @pre `obj != nullptr` and `obj->ValueType() == Json::Type::Object`
 */
static char* printObject(const Json* obj, BumpAllocator& mem, unsigned int depth, bool formatted)
{
    // unformatted:
    // {n:v,n:v,n:v}

    // formatted:
    // \t{\n
    // \t\tn:\tv,\n
    // \t\tn:\tv,\n
    // \t\tn:\tv\n
    // \t}

    // commas: numChildren - 1
    // tabs: depth * (numChildren + 2) + 2 * numChildren
    // newlines: 1 + numChildren

    QRE_ASSERT_MSG(obj && obj->ValueType() == Json::Type::Object, "Invalid argument.");

    size_t numChildren = 0;
    for (const Json* child = obj->ChildrenBegin(); child != obj->ChildrenEnd(); child = child->Next())
    {
        ++numChildren;
    }

    if (!numChildren)
    {
        return printChars(mem, "{}");
    }

    char** childVals = static_cast<char**>(mem.Alloc(2 * numChildren * sizeof(char*)));
    char** childNames = childVals + numChildren;

    size_t len = 2;

    {
        char** curChildVal = childVals;
        char** curChildName = childNames;
        for (const Json* child = obj->ChildrenBegin(); child != obj->ChildrenEnd(); child = child->Next())
        {
            *curChildVal = printValue(child, mem, depth + 1, formatted);
            *curChildName = formatString(child->Name(), mem);

            len += strlen(*curChildVal) + strlen(*curChildName) + 1;

            ++curChildVal;
            ++curChildName;
        }

        QRE_ASSERT(curChildVal == childVals + numChildren);
        QRE_ASSERT(curChildName == childNames + numChildren);
    }

    len += numChildren - 1; // commas
    if (formatted)
    {
        len += depth * (numChildren + 2) + 2 * numChildren; // tabs
        len += 1 + numChildren;                             // newlines
    }

    char* out = static_cast<char*>(mem.Alloc(len + 1, 1));
    char* dst = out;

    if (formatted)
    {
        for (unsigned int i = 0; i < depth; ++i)
        {
            *dst++ = '\t';
        }
    }
    *dst++ = '{';
    if (formatted)
    {
        *dst++ = '\n';
    }

    for (unsigned int i = 0; i < numChildren; ++i)
    {
        if (formatted)
        {
            for (unsigned int j = 0; j < depth + 1; ++j)
            {
                *dst++ = '\t';
            }
        }

        char* src = childNames[i];
        while ((*dst = *src++) != 0)
        {
            ++dst;
        }

        *dst++ = ':';
        if (formatted)
        {
            *dst++ = '\t';
        }

        src = childVals[i];
        while ((*dst = *src++) != 0)
        {
            ++dst;
        }

        if (i != numChildren - 1)
        {
            *dst++ = ',';
        }

        if (formatted)
        {
            *dst++ = '\n';
        }
    }

    if (formatted)
    {
        for (unsigned int i = 0; i < depth; ++i)
        {
            *dst++ = '\t';
        }
    }
    *dst++ = '}';
    *dst++ = '\0';

    return out;
}

/**
 * @brief Formats a JSON array into a string.
 *
 * @param arr       The JSON array to format.
 * @param mem       Allocator used for the returned string and intermediate array.
 * @param depth     Current indentation depth.
 * @param formatted If true, includes whitespace and newlines.
 * @return Null-terminated string containing the formatted array.
 *
 * @pre `arr != nullptr` and `arr->ValueType() == Json::Type::Array`
 */
static char* printArray(const Json* arr, BumpAllocator& mem, unsigned int depth, bool formatted)
{
    QRE_ASSERT_MSG(arr && arr->ValueType() == Json::Type::Array, "Invalid argument.");

    unsigned int numChildren = 0;
    for (const Json* i = arr->ChildrenBegin(); i != arr->ChildrenEnd(); i = i->Next())
    {
        ++numChildren;
    }

    if (!numChildren)
    {
        return printChars(mem, "[]");
    }

    char** childVals = static_cast<char**>(mem.Alloc(numChildren * sizeof(char*)));

    size_t len = 2;

    {
        char** curChildVal = childVals;
        for (const Json* child = arr->ChildrenBegin(); child != arr->ChildrenEnd(); child = child->Next())
        {
            *curChildVal = printValue(child, mem, depth, formatted);
            len += strlen(*curChildVal);
            ++curChildVal;
        }
        QRE_ASSERT(curChildVal == childVals + numChildren);
    }

    len += numChildren - 1; // commas
    if (formatted)
    {
        len += numChildren - 1; // spaces
    }

    char* out = static_cast<char*>(mem.Alloc(len + 1, 1));
    char* dst = out;

    *dst++ = '[';
    for (unsigned int i = 0; i < numChildren; ++i)
    {
        char* src = childVals[i];
        while ((*dst = *src++) != 0)
        {
            ++dst;
        }

        if (i != numChildren - 1)
        {
            *dst++ = ',';
            if (formatted)
            {
                *dst++ = ' ';
            }
        }
    }

    *dst++ = ']';
    *dst++ = '\0';

    return out;
}

/**
 * @brief Formats a JSON string value.
 *
 * @param str The JSON string node.
 * @param mem Allocator used for the returned string.
 * @return Null-terminated JSON string literal.
 */
static char* printString(const Json* str, BumpAllocator& mem)
{
    return formatString(str->AsString(), mem);
}

/**
 * @brief Formats a JSON number value.
 *
 * @param num The JSON number node.
 * @param mem Allocator used for the returned string.
 * @return Null-terminated string containing the number representation.
 */
static char* printNumber(const Json* num, BumpAllocator& mem)
{
    char tmp[32];
    PrintfSafe(tmp, "%.17g", num->AsDouble());
    return printChars(mem, tmp);
}

static char* printValue(const Json* value, BumpAllocator& mem, unsigned int depth, bool formatted)
{
    switch (value->ValueType())
    {
    case Json::Type::Object:
        return printObject(value, mem, depth, formatted);
    case Json::Type::Array:
        return printArray(value, mem, depth, formatted);
    case Json::Type::String:
        return printString(value, mem);
    case Json::Type::Number:
        return printNumber(value, mem);
    case Json::Type::True:
        return printChars(mem, "true");
    case Json::Type::False:
        return printChars(mem, "false");
    case Json::Type::Null:
        return printChars(mem, "null");
    }

    QRE_ERROR_MSG("Invalid JSON value type.");
}

Json* Json::FromString(Json::Error* err, BumpAllocator& mem, const char* begin, const char* end)
{
    JsonParser in(mem);
    return in.FromString(err, begin, end);
}

Json* Json::FromFile(Json::Error* err, BumpAllocator& mem, const char* fn)
{
    JsonParser in(mem);
    return in.FromFile(err, fn);
}

Json* Json::FindChildByName(const char* key)
{
    QRE_ASSERT(key != nullptr);
    QRE_ASSERT(m_type == Type::Object);

    for (Json* child = this->ChildrenBegin(); child != this->ChildrenEnd(); child = child->Next())
    {
        if (std::strcmp(key, child->Name()) == 0)
        {
            return child;
        }
    }

    return nullptr;
}

const Json* Json::FindChildByName(const char* key) const
{
    QRE_ASSERT(key != nullptr);
    QRE_ASSERT(m_type == Type::Object);

    for (const Json* child = ChildrenBegin(); child != this->ChildrenEnd(); child = child->Next())
    {
        if (std::strcmp(key, child->Name()) == 0)
        {
            return child;
        }
    }

    return nullptr;
}

char* Json::Print(BumpAllocator& mem, bool minify) const
{
    return printValue(this, mem, 0, !minify);
}

Json* Json::CreateObject(BumpAllocator& mem)
{
    auto node = mem.New<Json>();
    if (node)
    {
        node->m_type = Json::Type::Object;
        node->m_next = nullptr;
        node->m_name = nullptr;
        node->m_children = nullptr;
    }
    return node;
}

Json* Json::CreateArray(BumpAllocator& mem)
{
    auto node = mem.New<Json>();
    if (node)
    {
        node->m_type = Json::Type::Array;
        node->m_next = nullptr;
        node->m_name = nullptr;
        node->m_children = nullptr;
    }
    return node;
}

Json* Json::CreateString(const char* s, BumpAllocator& mem)
{
    if (!s)
    {
        return nullptr;
    }

    auto node = mem.New<Json>();
    if (node)
    {
        node->m_type = Json::Type::String;
        node->m_next = nullptr;
        node->m_name = nullptr;
        node->m_sval = s;
    }

    return node;
}

Json* Json::CreateNumber(double num, BumpAllocator& mem)
{
    auto node = mem.New<Json>();
    if (node)
    {
        node->m_type = Json::Type::Number;
        node->m_next = nullptr;
        node->m_name = nullptr;
        node->m_dval = num;
    }
    return node;
}

Json* Json::CreateTrue(BumpAllocator& mem)
{
    auto node = mem.New<Json>();
    if (node)
    {
        node->m_type = Json::Type::True;
        node->m_next = nullptr;
        node->m_name = nullptr;
        node->m_children = nullptr;
    }
    return node;
}

Json* Json::CreateFalse(BumpAllocator& mem)
{
    auto node = mem.New<Json>();
    if (node)
    {
        node->m_type = Json::Type::False;
        node->m_next = nullptr;
        node->m_name = nullptr;
        node->m_children = nullptr;
    }
    return node;
}

Json* Json::CreateNull(BumpAllocator& mem)
{
    auto node = mem.New<Json>();
    if (node)
    {
        node->m_type = Json::Type::Null;
        node->m_next = nullptr;
        node->m_name = nullptr;
        node->m_children = nullptr;
    }
    return node;
}

void Json::AddObjectItem(const char* itemName, Json* item)
{
    QRE_ASSERT_MSG(item, "Invalid argument");
    QRE_ASSERT_MSG(m_type == Json::Type::Object, "Not a JSON object");
    QRE_ASSERT_MSG((item->m_name && *item->m_name) || (itemName && *itemName), "New item has no name.");

    item->m_name = itemName;
    item->m_next = m_children.Get();
    m_children = item;
}

void Json::AddArrayItem(Json* item)
{
    QRE_ASSERT_MSG(item, "Invalid argument");
    QRE_ASSERT_MSG(m_type == Json::Type::Array, "Not a JSON array");

    item->m_next = m_children.Get();
    m_children = item;
}

// Reverse the singly-linked children list in-place.
// Called after parsing arrays and objects because items are prepended during parsing
// (O(1) per item) and must be reversed to restore document order.
void Json::ReverseChildren()
{
    QRE_ASSERT_MSG(m_type == Json::Type::Array || m_type == Json::Type::Object, "Not a JSON container object.");

    Json* newHead = nullptr;
    for (Json *node = m_children, *next; node != nullptr; node = next)
    {
        next = node->m_next;
        node->m_next = newHead;
        newHead = node;
    }

    m_children = newHead;
}

} //namespace qre
