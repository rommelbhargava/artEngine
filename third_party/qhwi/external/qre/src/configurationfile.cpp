//
//  configurationfile.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#include <qre/configurationfile.h>
#include <qre/os/os.h>
#include <qre/text/textutil.h>
#include <algorithm>
#include <fstream>
#include <limits>
#include <sstream>

#if !QRE_PLATFORM_WINDOWS
#    define strtok_s strtok_r
#endif

static constexpr size_t s_keyBufferLength = 1024;

/**
 * Parses a boolean token accepted by ConfigurationFile.
 *
 * Supported true values are "true", "True", "TRUE", and "1".
 * Supported false values are "false", "False", "FALSE", and "0".
 * On success, endptr is advanced to the first character after the parsed token.
 */
static bool StrToBool(const char* str, char** endptr)
{
    QRE_ASSERT((str != nullptr) && (*str != '\0'));
    // REASON: endptr follows the strtod/strtol convention of char** for the end pointer,
    // but str is const; cast is safe because the caller must not write through *endptr.
    *endptr = const_cast<char*>(str);

    if ((strncmp(str, "FALSE", 5) == 0) || (strncmp(str, "False", 5) == 0) || (strncmp(str, "false", 5) == 0))
    {
        *endptr += 5;
        return false;
    }
    else if ((strncmp(str, "TRUE", 4) == 0) || (strncmp(str, "True", 4) == 0) || (strncmp(str, "true", 4) == 0))
    {
        *endptr += 4;
        return true;
    }
    else if (strncmp(str, "1", 1) == 0)
    {
        *endptr += 1;
        return true;
    }
    else if (strncmp(str, "0", 1) == 0)
    {
        *endptr += 1;
        return false;
    }
    else
    {
        return false;
    }
}

template <typename T>
void LogValue(const char* formatSpecifier, const std::pair<const qre::string_key, qre::ConfigurationFile::ParamDesc>& p)
{
    char buffer[s_keyBufferLength] = "";
    PrintfSafe(buffer, s_keyBufferLength, "%s :", p.first);
    for (size_t i = 0; i < p.second.length; i++)
    {
        const size_t bufferSize = strlen(buffer);
        qre::PrintfSafe(buffer + bufferSize, s_keyBufferLength - bufferSize, formatSpecifier, static_cast<T*>(p.second.value)[i]);
    }
    qre::OsLogMessage(qre::LogChannel::LogChannel_System, qre::LogSeverity_Info, "%s", buffer);
}

/**
 * Parses a single scalar configuration token into the requested destination type.
 */
template <typename T>
bool ParseToken(const char* token, T& result)
{
    if constexpr (std::is_same_v<T, bool>)
    {
        char* end;
        result = StrToBool(token, &end);
        return (token != end);
    }
    else if constexpr (std::numeric_limits<T>::is_integer && !std::numeric_limits<T>::is_signed)
    {
        char* end;
        result = (T)strtoull(token, &end, 10);
        return (token != end);
    }
    else if constexpr (std::numeric_limits<T>::is_integer && std::numeric_limits<T>::is_signed)
    {
        char* end;
        result = (T)strtoll(token, &end, 10);
        return (token != end);
    }
    else if constexpr (std::is_same_v<T, float> || std::is_same_v<T, double>)
    {
        char* end;
        result = (T)strtod(token, &end);
        return (token != end);
    }
    else
    {
        return false;
    }
}

namespace qre
{

ConfigurationFile::ConfigurationFile(qre::BumpAllocator* configAllocator)
    : m_ConfigAllocator(configAllocator)
{
}

ConfigurationFile::~ConfigurationFile() {}

// Parse a comma-separated value string and store the results in the config map under `key`.
// For string parameters, the raw value string is copied into the bump allocator and split
// in-place; for numeric/bool parameters, each token is parsed by ParseToken<T>.
template <typename T>
bool ConfigurationFile::SetParam(const char* key, const char* value)
{
    QRE_ASSERT(value != nullptr);
    QRE_ASSERT(m_ConfigAllocator != nullptr);

    // Count comma-separated values and size the copied string buffer, including
    // the terminating null character.
    uint32_t valueCount = 1;
    size_t valueInChars = 1; // include null terminator
    for (const char* ptr = value; *ptr != '\0'; ++ptr, ++valueInChars)
    {
        if (*ptr == ',')
        {
            valueCount++;
        }
    }

    ParamDesc& paramDesc = m_ConfigMap[key];
    paramDesc.length = valueCount;
    if constexpr (std::is_same_v<T, const char*>)
    {
        // alloc size for pointer to string plus the null-terminated string
        char** index = static_cast<char**>(m_ConfigAllocator->Alloc(sizeof(char*) * valueCount));
        char* data = static_cast<char*>(m_ConfigAllocator->Alloc(valueInChars));

        paramDesc.value = index;
        memcpy(data, value, valueInChars);

        char* context = nullptr;
        char* token = strtok_s(data, ",", &context);
        uint32_t strIndex = 0;
        while (token != nullptr)
        {
            index[strIndex++] = token;
            QRE_ASSERT(strIndex <= valueCount);
            token = strtok_s(nullptr, ",", &context);
        }
    }
    else
    {
        paramDesc.value = m_ConfigAllocator->Alloc(sizeof(T) * valueCount, alignof(T));

        // Walk the comma-separated value string. commaOffset skips the leading ','
        // on every iteration after the first so ParseToken sees only the token text.
        const char* tokenIdx = value;

        uint32_t strIndex = 0;
        uint32_t commaOffset = 0;
        T* addr = static_cast<T*>(paramDesc.value);
        QRE_ASSERT(addr != nullptr);
        while (tokenIdx != nullptr)
        {
            T ret;
            if (!ParseToken(tokenIdx + commaOffset, ret))
            {
                OsLogMessage(LogChannel::LogChannel_System, LogSeverity_Warning, "Failed to parse key: %s", key);
                return false;
            }
            tokenIdx = strchr(tokenIdx + 1, ',');
            addr[strIndex++] = ret;
            QRE_ASSERT(strIndex <= valueCount);
            commaOffset = 1;
        }
    }
    return true;
}

bool ConfigurationFile::SetParam(const char* key, const char* valInStr)
{
    QRE_ASSERT((key != nullptr) && (valInStr != nullptr));

    //return false if the key is not the map
    auto it = m_ConfigMap.find(key);
    if (it == m_ConfigMap.end())
    {
        return false;
    }
    const ConfigFileParamType type = it->second.type;
    it->second.touched = true;

    bool success = false;
    if (type == ConfigFileParamType::Bool)
    {
        success = SetParam<bool>(key, valInStr);
    }
    else if (type == ConfigFileParamType::Uint8)
    {
        success = SetParam<uint8_t>(key, valInStr);
    }
    else if (type == ConfigFileParamType::Uint16)
    {
        success = SetParam<uint16_t>(key, valInStr);
    }
    else if (type == ConfigFileParamType::Uint32)
    {
        success = SetParam<uint32_t>(key, valInStr);
    }
    else if (type == ConfigFileParamType::Uint64)
    {
        success = SetParam<uint64_t>(key, valInStr);
    }
    else if (type == ConfigFileParamType::Int8)
    {
        success = SetParam<int8_t>(key, valInStr);
    }
    else if (type == ConfigFileParamType::Int16)
    {
        success = SetParam<int16_t>(key, valInStr);
    }
    else if (type == ConfigFileParamType::Int32)
    {
        success = SetParam<int32_t>(key, valInStr);
    }
    else if (type == ConfigFileParamType::Int64)
    {
        success = SetParam<int64_t>(key, valInStr);
    }
    else if (type == ConfigFileParamType::Float)
    {
        success = SetParam<float>(key, valInStr);
    }
    else if (type == ConfigFileParamType::Double)
    {
        success = SetParam<double>(key, valInStr);
    }
    else if (type == ConfigFileParamType::String)
    {
        success = SetParam<const char*>(key, valInStr);
    }
    else
    {
        OsLogMessage(LogChannel::LogChannel_System, LogSeverity_Error, "Unknown parameter type for key: %s", key);
    }
    return success;
}

// Read the entire file into memory and delegate to LoadFromString.
bool ConfigurationFile::LoadFromFile(const char* fileName)
{
    std::ifstream fin(fileName);
    if (!fin)
    {
        OsLogMessage(LogChannel::LogChannel_System, LogSeverity_Error, "Config filename or path %s not found.", fileName);
        return false;
    }

    // Determine file size, allocate a string, and read all bytes in one shot.
    fin.seekg(0, std::ios::end);
    const size_t size = static_cast<size_t>(fin.tellg());
    std::string configFileString(size, ' ');
    fin.seekg(0);
    fin.read(&configFileString[0], size);

    return LoadFromString(configFileString.c_str());
}

// Parse a newline-separated config string.
// Each non-empty, non-comment line must be of the form "key=value".
// Whitespace is stripped from each line before parsing.
// Lines beginning with '#' are treated as comments and skipped.
bool ConfigurationFile::LoadFromString(const char* configValues)
{
    QRE_ASSERT(configValues != nullptr);

    std::stringstream stringStream(configValues);

    for (std::string line; std::getline(stringStream, line);)
    {
        // Strip all whitespace so "key = value" and "key=value" are equivalent.
        line.erase(std::remove_if(line.begin(), line.end(), ::isspace), line.end());
        if (line.empty() || line[0] == '#')
        {
            continue; // Skip blank lines and comments.
        }

        std::istringstream streamline(line);
        std::string key;
        std::string value;

        if (!std::getline(streamline, key, '='))
        {
            OsLogMessage(LogChannel::LogChannel_System, LogSeverity_Error, "Error: Unknown value, '%s'", streamline.str().c_str());
            return false;
        }
        if (!std::getline(streamline, value))
        {
            OsLogMessage(LogChannel::LogChannel_System, LogSeverity_Error, "Error, no value found for key: %s ", key.c_str());
            return false;
        }
        if (!SetParam(key.c_str(), value.c_str()))
        {
            OsLogMessage(LogChannel::LogChannel_System, LogSeverity_Error, "Failed to add key: %s and value: %s", key.c_str(), value.c_str());
            return false;
        }
    }
    return true;
}

void ConfigurationFile::Log(bool logAll) const
{
    bool entryFound = false;
    OsLogMessage(LogChannel::LogChannel_System, LogSeverity_Info, "\nConfigurationFile Settings:");

    for (const auto& value : m_ConfigMap)
    {
        if ((!logAll) && (!value.second.touched))
        {
            continue;
        }
        entryFound = true;
        switch (value.second.type)
        {
        case ConfigFileParamType::Bool:
        case ConfigFileParamType::Uint8:
            LogValue<uint8_t>(" %hu", value);
            break;
        case ConfigFileParamType::Uint16:
            LogValue<uint16_t>(" %u", value);
            break;
        case ConfigFileParamType::Uint32:
            LogValue<uint32_t>(" %u", value);
            break;
        case ConfigFileParamType::Uint64:
            LogValue<uint64_t>(" %lu", value);
            break;
        case ConfigFileParamType::Int8:
            LogValue<int8_t>(" %hd", value);
            break;
        case ConfigFileParamType::Int16:
            LogValue<int16_t>(" %d", value);
            break;
        case ConfigFileParamType::Int32:
            LogValue<int32_t>(" %d", value);
            break;
        case ConfigFileParamType::Int64:
            LogValue<int64_t>(" %ld", value);
            break;
        case ConfigFileParamType::Float:
            LogValue<float>(" %f", value);
            break;
        case ConfigFileParamType::Double:
            LogValue<double>(" %f", value);
            break;
        case ConfigFileParamType::String:
            LogValue<const char*>(" %s", value);
            break;
        default:
            QRE_ERROR_MSG("Error: Entry, \"%s\" has unknown type.", value.first);
        }
    }
    if (!entryFound)
    {
        OsLogMessage(LogChannel::LogChannel_System, LogSeverity_Info, "[No modified entries found]");
    }
}

} //namespace qre
