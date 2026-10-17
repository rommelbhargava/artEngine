//
//  configurationfile.h
//  QRE
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_CONFIGURATION_FILE_H
#define QRE_CONFIGURATION_FILE_H

#include <qre/common.h>
#include <qre/math/hash.h>
#include <qre/memory/BumpAllocator.h>
#include <span>
#include <type_traits>
#include <unordered_map>

namespace qre
{

/**
 * @brief Enumerates the parameter value types supported by ConfigurationFile.
 */
enum class ConfigFileParamType
{
    Bool,
    Uint8,
    Int8,
    Uint16,
    Int16,
    Uint32,
    Int32,
    Uint64,
    Int64,
    Float,
    Double,
    String
};

/**
 * @brief Returns the configuration parameter type corresponding to `T`.
 *
 * Maps supported scalar, string-like, and enum types to the runtime type
 * identifier used by ConfigurationFile parameter registration and lookup.
 *
 * @tparam T C++ type to map to a configuration parameter type.
 * @return Matching ConfigFileParamType value for `T`.
 * @note Unsupported types intentionally trigger a build failure through the
 *       error path in this function template.
 */
template <typename T>
static constexpr ConfigFileParamType getConfigFileParamType()
{
    if constexpr (std::is_same_v<T, bool>)
    {
        return ConfigFileParamType::Bool;
    }
    else if constexpr (std::is_same_v<T, uint8_t>)
    {
        return ConfigFileParamType::Uint8;
    }
    else if constexpr (std::is_same_v<T, int8_t>)
    {
        return ConfigFileParamType::Int8;
    }
    else if constexpr (std::is_same_v<T, uint16_t>)
    {
        return ConfigFileParamType::Uint16;
    }
    else if constexpr (std::is_same_v<T, int16_t>)
    {
        return ConfigFileParamType::Int16;
    }
    else if constexpr (std::is_same_v<T, uint32_t>)
    {
        return ConfigFileParamType::Uint32;
    }
    else if constexpr (std::is_same_v<T, int32_t>)
    {
        return ConfigFileParamType::Int32;
    }
    else if constexpr (std::is_same_v<T, uint64_t>)
    {
        return ConfigFileParamType::Uint64;
    }
    else if constexpr (std::is_same_v<T, int64_t>)
    {
        return ConfigFileParamType::Int64;
    }
    else if constexpr (std::is_same_v<T, size_t>)
    {
        return ConfigFileParamType::Uint64;
    }
    else if constexpr (std::is_same_v<T, float>)
    {
        return ConfigFileParamType::Float;
    }
    else if constexpr (std::is_same_v<T, double>)
    {
        return ConfigFileParamType::Double;
    }
    else if constexpr (std::is_convertible_v<T, const char*>)
    {
        return ConfigFileParamType::String;
    }
    else if constexpr (std::is_enum_v<T>)
    {
        if constexpr (std::is_signed<std::underlying_type_t<T>>::value)
        {
            return ConfigFileParamType::Int32;
        }
        else if constexpr (std::is_unsigned<std::underlying_type_t<T>>::value)
        {
            return ConfigFileParamType::Uint32;
        }
        else
        {
            QRE_ERROR_MSG("Unknown config file type.");
        }
    }
    else
    {
        // do return any value so compilation fails
        QRE_ERROR_MSG("Unknown config file type.");
    }
}

/**
 * @brief Stores registered configuration parameters and loads values from text sources.
 *
 * Parameters must be registered before loading or querying them. Registered
 * values are stored in memory obtained from the associated `BumpAllocator`.
 */
class ConfigurationFile
{

public:
    /**
     * @brief Creates an empty configuration file object with no allocator assigned.
     *
     * An allocator must be provided before registering parameters that require
     * backing storage.
     */
    ConfigurationFile() { m_ConfigAllocator = nullptr; }

    /**
     * @brief Creates a configuration file object that uses the given allocator.
     *
     * @param configAllocator Allocator used to store registered parameter data.
     */
    ConfigurationFile(qre::BumpAllocator* configAllocator);

    /**
     * @brief Destroys the configuration file object.
     */
    ~ConfigurationFile();

    /**
     * @brief Registers an array-valued configuration parameter and its default values.
     *
     * The parameter is inserted into the internal registry and initialized with
     * a copy of the supplied default values. String-like values are copied as
     * null-terminated strings into allocator-owned storage.
     *
     * @tparam T Parameter element type.
     * @param paramName Unique parameter name.
     * @param defaultValues Pointer to the default value array.
     * @param valueCount Number of elements in `defaultValues`.
     * @return `true` after the parameter is registered.
     *
     * @pre `paramName != nullptr`
     * @pre `defaultValues != nullptr`
     * @pre `valueCount > 0`
     * @note Storage for registered values is allocated from `m_ConfigAllocator`.
     */
    template <typename T>
    bool RegisterParam(const char* paramName, const T* defaultValues, size_t valueCount)
    {
        QRE_ASSERT(paramName != nullptr);
        QRE_ASSERT(defaultValues != nullptr);
        QRE_ASSERT(valueCount > 0);

        constexpr ConfigFileParamType paramType = getConfigFileParamType<T>();
        ParamDesc paramDesc;
        paramDesc.type = paramType;
        paramDesc.length = valueCount;

        if constexpr (std::is_convertible_v<T, const char*>)
        {
            // alloc size for pointer to string plus the null-terminated string
            char** index = static_cast<char**>(m_ConfigAllocator->Alloc(sizeof(char*) * valueCount, alignof(char**)));

            paramDesc.value = index;
            for (size_t i = 0; i < valueCount; i++)
            {
                size_t len = strlen(defaultValues[i]);
                char* data = static_cast<char*>(m_ConfigAllocator->Alloc(len + 1, 1));
                memcpy(data, defaultValues[i], len + 1);
                *index++ = data;
            }
        }
        else
        {
            const size_t len = valueCount * sizeof(T);
            paramDesc.value = static_cast<T*>(m_ConfigAllocator->Alloc(len, alignof(T)));
            memcpy(paramDesc.value, defaultValues, len);
        }

        // insert to map
        m_ConfigMap.insert({ paramName, paramDesc });

        return true;
    }

    /**
     * @brief Registers a single-valued configuration parameter.
     *
     * @tparam T Parameter type.
     * @param paramName Unique parameter name.
     * @param defaultValue Default parameter value.
     * @return `true` after the parameter is registered.
     */
    template <typename T>
    bool RegisterParam(const char* paramName, const T& defaultValue)
    {
        return RegisterParam(paramName, &defaultValue, 1);
    }

    /**
     * @brief Returns all registered values for a parameter as a typed span.
     *
     * @tparam T Expected parameter element type.
     * @param key Registered parameter name.
     * @return Span view over the stored parameter values.
     *
     * @pre `key` refers to a registered parameter.
     * @pre `T` matches the registered parameter type.
     */
    template <typename T>
    std::span<const T> GetParamSpan(const char* key) const
    {
        auto param = m_ConfigMap.find(key);
        QRE_ASSERT_MSG(param != m_ConfigMap.end(), "Trying to use unregistered param: %s.", key);
        QRE_ASSERT_MSG(getConfigFileParamType<T>() == param->second.type, "Type mismatch for key %s.", key);
        const T* tmp = static_cast<const T*>(param->second.value);
        return std::span<const T>(tmp, param->second.length);
    }

    /**
     * @brief Returns the first value associated with a registered parameter.
     *
     * Use this overload for scalar parameters that were registered with a single
     * default value.
     *
     * @tparam T Expected parameter type.
     * @param key Registered parameter name.
     * @return Reference to the first stored value for the parameter.
     */
    template <typename T>
    const T& GetParam(const char* key) const
    {
        return GetParamSpan<T>(key).front();
    }

    /**
     * @brief Parses and sets a registered parameter from its string representation.
     *
     * @param key Registered parameter name.
     * @param val Parameter value in text form.
     * @return `true` if the value was parsed and applied successfully; otherwise `false`.
     */
    bool SetParam(const char* key, const char* val);

    /**
     * @brief Loads configuration values from a file.
     *
     * @param fileName Path to the configuration file.
     * @return `true` if all parsed values were applied successfully; otherwise `false`.
     */
    bool LoadFromFile(const char* fileName);

    /**
     * @brief Loads configuration values from a null-terminated string.
     *
     * @param configValues Configuration text to parse.
     * @return `true` if all parsed values were applied successfully; otherwise `false`.
     */
    bool LoadFromString(const char* configValues);

    /**
     * @brief Logs registered configuration parameters.
     *
     * @param logAll If `true`, logs all parameters; otherwise only logs parameters
     *        that were touched while loading or setting values.
     */
    void Log(bool logAll) const;

    /**
     * @brief Describes a registered configuration parameter.
     */
    struct ParamDesc
    {
        ConfigFileParamType type = ConfigFileParamType::Int32;
        size_t length = 1;
        bool touched = false;
        void* value = nullptr;
    };

private:
    std::unordered_map<qre::string_key, ParamDesc> m_ConfigMap;
    qre::BumpAllocator* m_ConfigAllocator;

    template <typename T>
    bool SetParam(const char* key, const char* valInStr);
};

} //namespace qre

#endif // H_CONFIGURATION_FILE_H
