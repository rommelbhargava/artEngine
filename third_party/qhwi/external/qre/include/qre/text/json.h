//
//  json.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_JSON_H
#define QRE_JSON_H

#include <qre/memory/RelPtr.h>

namespace qre
{

class BumpAllocator;

/**
 * @brief Represents a JSON value and provides DOM-style traversal and construction.
 *
 * The JSON tree is allocated from a caller-provided BumpAllocator, meaning individual
 * nodes cannot be freed. The entire tree is destroyed when the allocator is reset.
 */
class Json
{
public:
    /**
     * @brief Error information returned by the parsing functions.
     */
    struct Error
    {
        Error()
            : message(nullptr)
            , lineNum(1)
            , charNum(1)
        {
        }

        inline operator bool() const { return message != nullptr; }

        const char* message;
        int lineNum;
        int charNum;
    };

    /**
     * @brief Identifies the underlying JSON type of the node.
     */
    enum class Type
    {
        Object,
        Array,
        String,
        Number,
        True,
        False,
        Null
    };

    Json() = default;
    ~Json() = default;

    /**
     * @brief Creates a JSON Object node.
     * @param mem Allocator used for the node.
     * @return Pointer to the new object node.
     */
    static Json* CreateObject(BumpAllocator& mem);

    /**
     * @brief Creates a JSON Array node.
     * @param mem Allocator used for the node.
     * @return Pointer to the new array node.
     */
    static Json* CreateArray(BumpAllocator& mem);

    /**
     * @brief Creates a JSON String node.
     * @param s   Null-terminated string to associate with the node. Not copied.
     * @param mem Allocator used for the node.
     * @return Pointer to the new string node.
     */
    static Json* CreateString(const char* s, BumpAllocator& mem);

    /**
     * @brief Creates a JSON Number node.
     * @param num The numeric value.
     * @param mem Allocator used for the node.
     * @return Pointer to the new number node.
     */
    static Json* CreateNumber(double num, BumpAllocator& mem);

    /**
     * @brief Creates a JSON True node.
     * @param mem Allocator used for the node.
     * @return Pointer to the new true node.
     */
    static Json* CreateTrue(BumpAllocator& mem);

    /**
     * @brief Creates a JSON False node.
     * @param mem Allocator used for the node.
     * @return Pointer to the new false node.
     */
    static Json* CreateFalse(BumpAllocator& mem);

    /**
     * @brief Creates a JSON Null node.
     * @param mem Allocator used for the node.
     * @return Pointer to the new null node.
     */
    static Json* CreateNull(BumpAllocator& mem);

    /**
     * @brief Parses a JSON document from a file.
     *
     * Only UTF-8 encoded input is supported.
     *
     * @param errOpt Optional pointer to an error structure that receives parse or I/O failure information.
     *               Pass `nullptr` to ignore error details.
     * @param mem    Allocator used for the returned JSON tree and all associated string storage.
     * @param fn     Path to the file to parse.
     * @return Pointer to the root JSON value on success.
     * @retval nullptr Returned on parse or I/O failure. If `errOpt` is non-null, it will be populated.
     *
     * @post On success, the returned tree and all associated strings are allocated from `mem`.
     * @note The lifetime of the returned Json tree is tied to the lifetime of `mem`.
     */
    static Json* FromFile(Error* errOpt, BumpAllocator& mem, const char* fn);

    /**
     * @brief Parses a JSON document from a character range.
     *
     * Only UTF-8 encoded input is supported.
     *
     * @param errOpt Optional pointer to an error structure that receives parse failure information.
     *               Pass `nullptr` to ignore error details.
     * @param mem    Allocator used for the returned JSON tree and all associated string storage.
     * @param begin  Pointer to the first character of the JSON input.
     * @param end    Optional pointer one past the last character of the JSON input.
     *               If `nullptr`, parsing continues until the null terminator.
     * @return Pointer to the root JSON value on success.
     * @retval nullptr Returned on parse failure. If `errOpt` is non-null, it will be populated.
     *
     * @post On success, the returned tree and all associated strings are allocated from `mem`.
     * @note The lifetime of the returned Json tree is tied to the lifetime of `mem`.
     */
    static Json* FromString(Error* errOpt, BumpAllocator& mem, const char* begin, const char* end = nullptr);

    /**
     * @brief Finds a child node by its object key.
     *
     * @param key The null-terminated string key to search for.
     * @return Pointer to the child node, or nullptr if not found.
     *
     * @pre The current node must be of `Type::Object`.
     * @pre `key != nullptr`
     */
    Json* FindChildByName(const char* key);

    /**
     * @brief Finds a child node by its object key.
     * @see FindChildByName(const char*)
     */
    const Json* FindChildByName(const char* key) const;

    /**
     * @brief Serializes the JSON tree to a string.
     *
     * @param mem    Allocator used to allocate the returned string.
     * @param minify If true, suppresses all extraneous whitespace.
     * @return Null-terminated UTF-8 string containing the serialized JSON.
     *
     * @note The current implementation may consume significantly more memory
     *       from the bump allocator than the final string size requires.
     */
    char* Print(BumpAllocator& mem, bool minify = false) const;

    /**
     * @brief Adds a key-value pair to this object.
     *
     * @param itemName The key name for the item. Must not be null unless the item itself already has a name.
     * @param item     The JSON value to add.
     *
     * @pre The current node must be of `Type::Object`.
     * @pre `item != nullptr`
     */
    void AddObjectItem(const char* itemName, Json* item);

    /**
     * @brief Adds an element to this array.
     *
     * @param item The JSON value to append.
     *
     * @pre The current node must be of `Type::Array`.
     * @pre `item != nullptr`
     */
    void AddArrayItem(Json* item);

    /**
     * @brief Reverses the order of children in this object or array.
     *
     * Used internally by the parser to restore document order after building the list.
     *
     * @pre The current node must be of `Type::Object` or `Type::Array`.
     */
    void ReverseChildren();

    Type ValueType() const { return m_type; }

    const char* Name() const { return m_name; }

    // List of child nodes for array and object types. Iterate with e.g.:
    // for (Json* child = arr->ChildrenBegin(); child != arr->ChildrenEnd(); child = child->Next())
    //

    size_t ChildCount() const
    {
        size_t childrenCount = 0;
        for (const Json* child = this->ChildrenBegin(); child != this->ChildrenEnd(); child = child->Next())
        {
            childrenCount++;
        }
        return childrenCount;
    }

    Json* ChildrenBegin()
    {
        QRE_ASSERT(m_type == Type::Object || m_type == Type::Array);
        return m_children;
    }

    const Json* ChildrenBegin() const
    {
        QRE_ASSERT(m_type == Type::Object || m_type == Type::Array);
        return m_children;
    }

    Json* ChildrenEnd()
    {
        QRE_ASSERT(m_type == Type::Object || m_type == Type::Array);
        return nullptr;
    }

    const Json* ChildrenEnd() const
    {
        QRE_ASSERT(m_type == Type::Object || m_type == Type::Array);
        return nullptr;
    }

    Json* Next() { return m_next; }

    const Json* Next() const { return m_next; }

    double AsDouble() const
    {
        QRE_ASSERT(m_type == Type::Number);
        return m_dval;
    }

    const char* AsString() const
    {
        QRE_ASSERT(m_type == Type::String);
        return m_sval;
    }

    bool AsBool() const
    {
        switch (m_type)
        {
        case Type::True:
            return true;
        case Type::False:
            return false;
        default:
            QRE_ERROR_MSG("JSON node not a boolean value.");
        }
    }

private:
    Type m_type;         // value type
    RelPtr<Json> m_next; // next sibling if an object or array item
    const char* m_name;  // associated name of an object entry

    union
    {
        RelPtr<Json> m_children; // list of children for object or array item
        double m_dval;           // value for number item
        const char* m_sval;      // value for string item
    };
};

} //namespace qre

#endif //QRE_JSON_H
