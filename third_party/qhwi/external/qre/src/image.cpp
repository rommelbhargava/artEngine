//
//  image.cpp
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//
#include <qre/image.h>
#include <qre/os/os.h>
#include <qre/math/vecmath.h>
#include <qre/memory/align.h>
#include <qre/text/textutil.h>
#include "DDS.h"

// Disable unused function warnings since we define STB_IMAGE{_WRITE}_STATIC and WUFFS_CONFIG__STATIC_FUNCTIONS
#if defined(__clang__)
#    pragma clang diagnostic push
#    pragma clang diagnostic ignored "-Wunused-function"
#elif defined(__GNUC__)
#    pragma GCC diagnostic push
#    pragma GCC diagnostic ignored "-Wunused-function"
#elif defined(_MSC_VER)
#    pragma warning(push)
#    pragma warning(disable : 4505) // unreferenced function with internal linkage has been removed
#    pragma warning(disable : 4127) // conditional expression is constant
#endif

#define WUFFS_IMPLEMENTATION
#define WUFFS_CONFIG__STATIC_FUNCTIONS
#define WUFFS_CONFIG__MODULES
#define WUFFS_CONFIG__MODULE__ADLER32
#define WUFFS_CONFIG__MODULE__BASE
#define WUFFS_CONFIG__MODULE__CRC32
#define WUFFS_CONFIG__MODULE__DEFLATE
#define WUFFS_CONFIG__MODULE__PNG
#define WUFFS_CONFIG__MODULE__ZLIB

// Enable custom workaround for "wuffs-v0.4.h" MSVC compiler error. To be removed once MSVC fix the issue
// https://developercommunity.visualstudio.com/t/fatal--error-C1001:-Internal-compiler-er/10703305?sort=newest
// https://github.com/google/wuffs/issues/151
#if defined(_MSC_VER)
#    define QCOM_WUFFS_MSVC_WORKAROUND 1
#endif
#include "wuffs-v0.4.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ASSERT QRE_ASSERT
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBIW_ASSERT QRE_ASSERT
#include "stb_image_write.h"

#if defined(__clang__)
#    pragma clang diagnostic pop
#elif defined(__GNUC__)
#    pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#    pragma warning(pop)
#endif

namespace qre
{

constexpr uint32_t PNG_MAGIC = 0x474e5089;

constexpr uint32_t EXR_MAGIC = 0x01312f76;
constexpr uint32_t EXR_VERSION = 2;

// Channel list
#pragma pack(push, 1)

struct chlist
{
    char name;
    char eol;
    int type;
    char pLinear;
    char reserve[3];
    int xsampling;
    int ysampling;
};

#pragma pack(pop)

// Four Channel Chlist (RGBA, ABGR etc)
struct ChList4
{
    chlist C1;
    chlist C2;
    chlist C3;
    chlist C4;
};

// description of each attribute present in header
template <class T>
struct Attribute
{
    const char* name;
    const char* type;
    int size;
    T value;
};

// description of complete EXR Header
template <class C>
struct ExrHeader
{
    int magicNumber;
    short version;
    short flag;
    Attribute<C> channel;
    Attribute<char> compression;
    Attribute<math::Vec4<uint32_t>> dataWindow;
    Attribute<math::Vec4<uint32_t>> displayWindow;
    Attribute<char> lineOrder;
    Attribute<float> pixelAspectRatio;
    Attribute<math::Vec2f> screenWindowCenter;
    Attribute<float> screenWindowWidth;
    char eol;
};

enum exrHeaderAttributes
{
    exrDefault,
    exrChannels,
    exrCompression,
    exrDataWindow,
    exrLineOrder,
    exrPixelAspectRatio,
    exrScreenWindowCenter,
    exrScreenWindowWidth,
    exrMax
};

enum RgbaPosition
{
    exrRedPosition,
    exrGreenPosition,
    exrBluePosition,
    exrAlphaPosition
};

template <class C>
static void writeAttributeToFile(FILE* fout, Attribute<C> e)
{
    fputs(e.name, fout);
    fputc('\0', fout);
    fputs(e.type, fout);
    fputc('\0', fout);
    fwrite(&e.size, sizeof(e.size), 1, fout);
    fwrite(&e.value, sizeof(e.value), 1, fout);
}

static bool exrStoreToFile(const ImageDesc& desc, const void* pixels, const char* fileName, size_t rowPitch = 0)
{
    ExrHeader<ChList4> e;

    // Current Assumption there will always be 4-channels in A B G R sequence
    const int totalInChannels = 4;
    const int totalOutChannels = 4;
    const uint32_t outChannelOrder[4] = { 3, 2, 1, 0 };

    // fixed values
    e.magicNumber = EXR_MAGIC;
    e.version = EXR_VERSION;
    e.flag = 0;

    e.channel.name = "channels";
    e.channel.type = "chlist";

    // chlist is terminated by 0x00 at end hence extra char is allocated
    e.channel.size = sizeof(e.channel.value) + sizeof(char);

    e.channel.value.C1 = { 'A', 0, 1, 0, { 0, 0, 0 }, 1, 1 };
    e.channel.value.C2 = { 'B', 0, 1, 0, { 0, 0, 0 }, 1, 1 };
    e.channel.value.C3 = { 'G', 0, 1, 0, { 0, 0, 0 }, 1, 1 };
    e.channel.value.C4 = { 'R', 0, 1, 0, { 0, 0, 0 }, 1, 1 };

    e.compression.name = "compression";
    e.compression.type = "compression";
    e.compression.size = sizeof(char);
    e.compression.value = 0;

    e.dataWindow.name = "dataWindow";
    e.dataWindow.type = "box2i";
    e.dataWindow.size = sizeof(math::Vec4<uint32_t>);
    e.dataWindow.value = math::Vec4<uint32_t>(static_cast<uint32_t>(0), static_cast<uint32_t>(0), desc.width - 1, desc.height - 1);

    e.displayWindow.name = "displayWindow";
    e.displayWindow.type = "box2i";
    e.displayWindow.size = sizeof(math::Vec4<uint32_t>);
    e.displayWindow.value = math::Vec4<uint32_t>(static_cast<uint32_t>(0), static_cast<uint32_t>(0), desc.width - 1, desc.height - 1);

    e.lineOrder.name = "lineOrder";
    e.lineOrder.type = "lineOrder";
    e.lineOrder.size = sizeof(char);
    e.lineOrder.value = 0;

    e.pixelAspectRatio.name = "pixelAspectRatio";
    e.pixelAspectRatio.type = "float";
    e.pixelAspectRatio.size = sizeof(float);
    e.pixelAspectRatio.value = 1.0;

    e.screenWindowCenter.name = "screenWindowCenter";
    e.screenWindowCenter.type = "v2f";
    e.screenWindowCenter.size = sizeof(math::Vec2f);
    e.screenWindowCenter.value = math::Vec2f(0.0f, 0.0f);

    e.screenWindowWidth.name = "screenWindowWidth";
    e.screenWindowWidth.type = "float";
    e.screenWindowWidth.size = sizeof(float);
    e.screenWindowWidth.value = 1.0;

    e.eol = 0;

    const uint32_t sizeOfScanlineData = desc.width * sizeof(math::Half) * totalOutChannels;
    if (rowPitch == 0)
    {
        rowPitch = sizeOfScanlineData;
    }

    const math::Half* pMappedData = static_cast<const math::Half*>(pixels);
    FILE* fout;
    if (fopen_s(&fout, fileName, "wb") != 0)
    {
        return false;
    }

    // Section 1/3 Header
    fwrite(&e.magicNumber, sizeof(e.magicNumber), 1, fout);
    fwrite(&e.version, sizeof(e.version), 1, fout);
    fwrite(&e.flag, sizeof(e.flag), 1, fout);

    writeAttributeToFile(fout, e.channel);
    fwrite(&e.eol, sizeof(e.eol), 1, fout);
    writeAttributeToFile(fout, e.compression);
    writeAttributeToFile(fout, e.dataWindow);
    writeAttributeToFile(fout, e.displayWindow);
    writeAttributeToFile(fout, e.lineOrder);
    writeAttributeToFile(fout, e.pixelAspectRatio);
    writeAttributeToFile(fout, e.screenWindowCenter);
    writeAttributeToFile(fout, e.screenWindowWidth);
    fwrite(&e.eol, sizeof(e.eol), 1, fout);

    // Compute byte offsets for the scanline offset table (Section 2/3).
    const uint64_t sizeofHeader = ftell(fout);
    const uint64_t sizeofScanLinesHeader = sizeof(uint64_t) * desc.height;
    const uint32_t sizeofEachScanline = sizeof(uint32_t) + sizeof(uint32_t) + (desc.width * sizeof(math::Half) * 4);

    // Section 2/3 Scanlines Offset
    for (unsigned int i = 0; i < desc.height; i++)
    {
        const uint64_t value = sizeofHeader + sizeofScanLinesHeader + (i * sizeofEachScanline);
        fwrite(&value, sizeof(value), 1, fout);
    }

    // Section 3/3 data index, sizeof scanline, Ch1, Ch2, Ch3, Ch4 etc.
    for (uint32_t h = 0; h < desc.height; h++)
    {
        fwrite(&h, sizeof(h), 1, fout);
        fwrite(&sizeOfScanlineData, sizeof(sizeOfScanlineData), 1, fout);

        for (int c = 0; c < totalOutChannels; c++)
        {
            const math::Half* data = pMappedData + outChannelOrder[c];
            math::Half halfPrecisionData;

            // write the scanline
            for (uint32_t w = 0; w < desc.width; w++)
            {
                halfPrecisionData = *data;
                fwrite(&halfPrecisionData, sizeof(halfPrecisionData), 1, fout);
                data += totalInChannels;
            }
        }

        // get new scanline
        pMappedData += (rowPitch / sizeof(math::Half));
    }

    fclose(fout);
    return true;
}

// Raw EXR export - stores data with lossless integer-to-float conversion
// Uses RenderDoc-matching precision: HALF for 1-byte inputs, FLOAT for 4-byte inputs
static bool exrStoreRawToFile(const ImageDesc& desc, const void* pixels, const char* fileName, size_t rowPitch = 0)
{
    // Determine pixel type and channel count based on format
    int pixelType = 0; // 0=UINT, 1=HALF, 2=FLOAT
    int numChannels = 0;
    int inputBytesPerChannel = 0; // Bytes per channel in input data
    const char* channelNames = nullptr;

    switch (desc.format)
    {
    case ImageFormat_R8Uint:
    case ImageFormat_R8Unorm:
        numChannels = 1;
        inputBytesPerChannel = 1; // uint8 input
        channelNames = "R";
        break;
    case ImageFormat_R32Uint:
        numChannels = 1;
        inputBytesPerChannel = 4;
        channelNames = "R";
        break;
    case ImageFormat_R32Float:
        numChannels = 1;
        inputBytesPerChannel = 4;
        channelNames = "R";
        break;
    case ImageFormat_Rg16Uint:
        numChannels = 2;
        inputBytesPerChannel = 2; // uint16/int16 input (handles both via reinterpret_cast)
        channelNames = "RG";
        break;
    case ImageFormat_Rg16Float:
        numChannels = 2;
        inputBytesPerChannel = 2;
        channelNames = "RG";
        break;
    case ImageFormat_Rg32Float:
        numChannels = 2;
        inputBytesPerChannel = 4;
        channelNames = "RG";
        break;
    case ImageFormat_Rgba8Unorm:
        numChannels = 4;
        inputBytesPerChannel = 1; // uint8 input
        channelNames = "RGBA";
        break;
    case ImageFormat_Rgba16Float:
        numChannels = 4;
        inputBytesPerChannel = 2;
        channelNames = "RGBA";
        break;
    default:
        return false; // Unsupported format
    }

    // Apply RenderDoc-matching precision logic
    // RenderDoc uses HALF for compByteWidth == 1, FLOAT for compByteWidth == 4
    if (inputBytesPerChannel == 4)
    {
        pixelType = 2; // FLOAT (32-bit) - for R32Float, Rg32Float, R32Uint
    }
    else
    {
        pixelType = 1; // HALF (16-bit) - for R8Unorm, Rgba8Unorm, Rg16Float, etc.
    }

    FILE* fout;
    if (fopen_s(&fout, fileName, "wb") != 0)
    {
        return false;
    }

    // Write EXR magic and version
    uint32_t magic = EXR_MAGIC;
    uint16_t version = EXR_VERSION;
    uint16_t flag = 0;
    fwrite(&magic, sizeof(magic), 1, fout);
    fwrite(&version, sizeof(version), 1, fout);
    fwrite(&flag, sizeof(flag), 1, fout);

    // Write channel list
    fputs("channels", fout);
    fputc('\0', fout);
    fputs("chlist", fout);
    fputc('\0', fout);

    int channelListSize = numChannels * sizeof(chlist) + 1; // +1 for null terminator
    fwrite(&channelListSize, sizeof(channelListSize), 1, fout);

    for (int c = 0; c < numChannels; c++)
    {
        fputc(channelNames[c], fout);
        fputc('\0', fout);
        fwrite(&pixelType, sizeof(int), 1, fout);
        char pLinear = 0;
        fputc(pLinear, fout);
        char reserve[3] = { 0, 0, 0 };
        fwrite(reserve, 3, 1, fout);
        int sampling = 1;
        fwrite(&sampling, sizeof(int), 1, fout);
        fwrite(&sampling, sizeof(int), 1, fout);
    }
    fputc('\0', fout); // Channel list terminator

    // Write compression (none)
    fputs("compression", fout);
    fputc('\0', fout);
    fputs("compression", fout);
    fputc('\0', fout);
    int compressionSize = 1;
    fwrite(&compressionSize, sizeof(compressionSize), 1, fout);
    char compression = 0;
    fputc(compression, fout);

    // Write dataWindow
    fputs("dataWindow", fout);
    fputc('\0', fout);
    fputs("box2i", fout);
    fputc('\0', fout);
    int boxSize = 16;
    fwrite(&boxSize, sizeof(boxSize), 1, fout);
    uint32_t box[4] = { 0, 0, desc.width - 1, desc.height - 1 };
    fwrite(box, sizeof(box), 1, fout);

    // Write displayWindow
    fputs("displayWindow", fout);
    fputc('\0', fout);
    fputs("box2i", fout);
    fputc('\0', fout);
    fwrite(&boxSize, sizeof(boxSize), 1, fout);
    fwrite(box, sizeof(box), 1, fout);

    // Write lineOrder
    fputs("lineOrder", fout);
    fputc('\0', fout);
    fputs("lineOrder", fout);
    fputc('\0', fout);
    int lineOrderSize = 1;
    fwrite(&lineOrderSize, sizeof(lineOrderSize), 1, fout);
    char lineOrder = 0;
    fputc(lineOrder, fout);

    // Write pixelAspectRatio
    fputs("pixelAspectRatio", fout);
    fputc('\0', fout);
    fputs("float", fout);
    fputc('\0', fout);
    int floatSize = 4;
    fwrite(&floatSize, sizeof(floatSize), 1, fout);
    float pixelAspect = 1.0f;
    fwrite(&pixelAspect, sizeof(pixelAspect), 1, fout);

    // Write screenWindowCenter
    fputs("screenWindowCenter", fout);
    fputc('\0', fout);
    fputs("v2f", fout);
    fputc('\0', fout);
    int v2fSize = 8;
    fwrite(&v2fSize, sizeof(v2fSize), 1, fout);
    float screenCenter[2] = { 0.0f, 0.0f };
    fwrite(screenCenter, sizeof(screenCenter), 1, fout);

    // Write screenWindowWidth
    fputs("screenWindowWidth", fout);
    fputc('\0', fout);
    fputs("float", fout);
    fputc('\0', fout);
    fwrite(&floatSize, sizeof(floatSize), 1, fout);
    float screenWidth = 1.0f;
    fwrite(&screenWidth, sizeof(screenWidth), 1, fout);

    // End of header
    fputc('\0', fout);

    // Calculate scanline info
    uint64_t headerSize = ftell(fout);
    uint64_t scanlineOffsetTableSize = sizeof(uint64_t) * desc.height;

    // Determine output bytes per channel based on pixel type
    int outputBytesPerChannel;
    if (pixelType == 1) // HALF
    {
        outputBytesPerChannel = 2;
    }
    else if (pixelType == 2) // FLOAT
    {
        outputBytesPerChannel = 4;
    }
    else // UINT (legacy, should not be used anymore)
    {
        outputBytesPerChannel = 4;
    }

    uint32_t scanlineDataSize = desc.width * numChannels * outputBytesPerChannel;
    uint32_t scanlineSize = sizeof(uint32_t) + sizeof(uint32_t) + scanlineDataSize;

    // Write scanline offset table
    for (uint32_t y = 0; y < desc.height; y++)
    {
        uint64_t offset = headerSize + scanlineOffsetTableSize + (y * scanlineSize);
        fwrite(&offset, sizeof(offset), 1, fout);
    }

    // Determine input row pitch
    if (rowPitch == 0)
    {
        rowPitch = desc.width * numChannels * inputBytesPerChannel;
    }

    // Write scanline data
    const uint8_t* srcData = static_cast<const uint8_t*>(pixels);

    for (uint32_t y = 0; y < desc.height; y++)
    {
        // Write scanline index
        fwrite(&y, sizeof(y), 1, fout);

        // Write scanline data size
        fwrite(&scanlineDataSize, sizeof(scanlineDataSize), 1, fout);

        // Write pixel data in planar format (all values for channel 0, then channel 1, etc.)
        // This matches EXR scanline format: R0 R1 R2 ... G0 G1 G2 ... B0 B1 B2 ... A0 A1 A2 ...
        for (int c = 0; c < numChannels; c++)
        {
            for (uint32_t x = 0; x < desc.width; x++)
            {
                size_t srcOffset = x * numChannels * inputBytesPerChannel + c * inputBytesPerChannel;

                if (pixelType == 1) // HALF - convert to float first, then to half
                {
                    float floatValue;

                    // Convert to float using the same logic as FLOAT case
                    if (inputBytesPerChannel == 1) // uint8 → float
                    {
                        // Normalize Unorm formats to 0.0-1.0 range
                        if (desc.format == ImageFormat_R8Unorm || desc.format == ImageFormat_Rgba8Unorm)
                        {
                            // Use RenderDoc's exact conversion: float(value) / 255.0f
                            floatValue = static_cast<float>(srcData[srcOffset]) / 255.0f;
                        }
                        else // R8Uint - keep as integer value
                        {
                            floatValue = float(srcData[srcOffset]);
                        }
                    }
                    else if (inputBytesPerChannel == 2) // int16/uint16 → float
                    {
                        // For native half formats, read as half and convert to float, then back to half
                        if (desc.format == ImageFormat_Rg16Float || desc.format == ImageFormat_Rgba16Float)
                        {
                            math::Half halfInput = *reinterpret_cast<const math::Half*>(&srcData[srcOffset]);
                            floatValue = float(halfInput);
                        }
                        else // Rg16Uint - convert as signed to preserve sign bit
                        {
                            int16_t signedValue = *reinterpret_cast<const int16_t*>(&srcData[srcOffset]);
                            floatValue = float(signedValue);
                        }
                    }
                    else if (inputBytesPerChannel == 4) // This shouldn't happen for HALF output, but handle it
                    {
                        if (desc.format == ImageFormat_R32Uint)
                        {
                            uint32_t uintValue = *reinterpret_cast<const uint32_t*>(&srcData[srcOffset]);
                            floatValue = float(uintValue);
                        }
                        else // R32Float, Rg32Float
                        {
                            floatValue = *reinterpret_cast<const float*>(&srcData[srcOffset]);
                        }
                    }
                    else
                    {
                        floatValue = 0.0f; // Fallback
                    }

                    // Convert float to half and write
                    math::Half halfValue = math::Half(floatValue);
                    fwrite(&halfValue, sizeof(math::Half), 1, fout);
                }
                else if (pixelType == 2) // FLOAT
                {
                    float floatValue;

                    // Check if we need to convert from integer to float
                    if (inputBytesPerChannel == 1) // uint8 → float
                    {
                        // Normalize Unorm formats to 0.0-1.0 range
                        if (desc.format == ImageFormat_R8Unorm || desc.format == ImageFormat_Rgba8Unorm)
                        {
                            // Use RenderDoc's exact conversion: float(value) / 255.0f
                            // This matches RenderDoc's formatpacking.cpp: out.floatValue[c] = float(*u8) / 255.0f;
                            floatValue = static_cast<float>(srcData[srcOffset]) / 255.0f;
                        }
                        else // R8Uint - keep as integer value
                        {
                            floatValue = float(srcData[srcOffset]);
                        }
                    }
                    else if (inputBytesPerChannel == 2) // int16/uint16 → float
                    {
                        // Use signed cast to preserve sign bit for int16 data (e.g., Rg16Int via Rg16Uint hack)
                        int16_t signedValue = *reinterpret_cast<const int16_t*>(&srcData[srcOffset]);
                        floatValue = float(signedValue);
                    }
                    else if (inputBytesPerChannel == 4 && desc.format == ImageFormat_R32Uint) // uint32 → float
                    {
                        uint32_t uintValue = *reinterpret_cast<const uint32_t*>(&srcData[srcOffset]);
                        floatValue = float(uintValue);
                    }
                    else // Already float (R32Float, Rg32Float)
                    {
                        floatValue = *reinterpret_cast<const float*>(&srcData[srcOffset]);
                    }

                    fwrite(&floatValue, sizeof(float), 1, fout);
                }
                else // UINT (legacy path, should not be used)
                {
                    uint32_t value = 0;
                    if (inputBytesPerChannel == 1)
                    {
                        value = srcData[srcOffset];
                    }
                    else if (inputBytesPerChannel == 2)
                    {
                        value = *reinterpret_cast<const uint16_t*>(&srcData[srcOffset]);
                    }
                    else if (inputBytesPerChannel == 4)
                    {
                        value = *reinterpret_cast<const uint32_t*>(&srcData[srcOffset]);
                    }
                    fwrite(&value, sizeof(uint32_t), 1, fout);
                }
            }
        }

        srcData += rowPitch;
    }

    fclose(fout);
    return true;
}

template <typename T>
static T getDataPtr(const void** fileData)
{
    T t = static_cast<const T>(*fileData);
    if constexpr (std::is_same_v<T, const char*>)
    {
        *fileData = (char*)*fileData + strlen((char*)*fileData) + 1;
    }
    else
    {
        *fileData = (T)*fileData + 1;
    }
    return t;
}

static uint8_t* loadExrFromMemory(ImageDesc* pDescOut, const void* pDataOffset, size_t fileSize)
{
    uint32_t numInputChannels = 0;
    const uint8_t* pCompression = 0;
    uint32_t outChannelOrder[4];

    const void* pStartOffset = pDataOffset;
    const uint32_t* pMagicnumber = getDataPtr<const uint32_t*>(&pDataOffset);
    const uint8_t* pVersion = getDataPtr<const uint8_t*>(&pDataOffset);
    const uint8_t* pfileType = getDataPtr<const uint8_t*>(&pDataOffset);
    getDataPtr<const short*>(&pDataOffset); //flag

    if (*pMagicnumber != EXR_MAGIC || *pVersion != EXR_VERSION)
    {
        return nullptr;
    }

    if (*pfileType)
    {
        OsLogMessage(LogChannel_System, LogSeverity_Error, "Exr: Currently does not support tiled, deep, multipart files!");
        return nullptr;
    }
    // Assumption: safe to hardcode these since we do not handle tiled, deep, multipart files
    pDescOut->type = ImageType_2D;
    pDescOut->levelCount = 1;
    pDescOut->sampleCount = 1;
    pDescOut->arrayCount = 1;

    // Parse Header
    const char* name;
    while (static_cast<size_t>(static_cast<const char*>(pDataOffset) - static_cast<const char*>(pStartOffset)) < fileSize)
    {
        name = getDataPtr<const char*>(&pDataOffset);
        if (name == nullptr || name[0] == '\0')
        {
            break;
        }

        // get the attribute TYPE
        getDataPtr<const char*>(&pDataOffset);

        // get the attribute SIZE
        const uint32_t* size = getDataPtr<const uint32_t*>(&pDataOffset);

        // get the attribute DATA
        if (strcmp(name, "dataWindow") == 0)
        {
            const math::Vec4<uint32_t>* dimension = getDataPtr<const math::Vec4<uint32_t>*>(&pDataOffset);

            pDescOut->height = dimension->w + 1;
            pDescOut->width = dimension->z + 1;
            pDescOut->depth = 1;
        }
        else if (strcmp(name, "compression") == 0)
        {
            pCompression = getDataPtr<const uint8_t*>(&pDataOffset);
        }
        else if (strcmp(name, "channels") == 0)
        {
            numInputChannels = *size / sizeof(chlist);
            for (uint32_t c = 0; c < numInputChannels; c++)
            {
                const chlist* ch = getDataPtr<const chlist*>(&pDataOffset);

                switch (ch->name)
                {
                case 'A':
                    outChannelOrder[c] = exrAlphaPosition;
                    break;
                case 'B':
                    outChannelOrder[c] = exrBluePosition;
                    break;
                case 'G':
                    outChannelOrder[c] = exrGreenPosition;
                    break;
                case 'R':
                    outChannelOrder[c] = exrRedPosition;
                    break;
                }
            }
            getDataPtr<const uint8_t*>(&pDataOffset);
        }
        else
        {
            pDataOffset = static_cast<const char*>(pDataOffset) + (*size);
        }
    }

    // sanity check for 4-channel and non-compressed exrs
    if ((pCompression == nullptr) || (*pCompression != 0 || numInputChannels != 4))
    {
        OsLogMessage(LogChannel_System, LogSeverity_Error, "Exr: This operation is not currently supported!");
        return nullptr;
    }
    // Assumtion: Current file format is 4 channel Half Float and no compression
    pDescOut->format = ImageFormat_Rgba16Float;

    // locate scanline offsets
    const uint64_t* offsetList = static_cast<const uint64_t*>(pDataOffset);

    const size_t rawDataSize = pDescOut->width * pDescOut->height * numInputChannels * sizeof(math::Half);
    QRE_ASSERT(rawDataSize < fileSize);

    // Allocate space for RawData
    math::Half* rawData = static_cast<math::Half*>(malloc(rawDataSize));

    if (!rawData)
    {
        OsLogMessage(LogChannel_System, LogSeverity_Error, "Exr: Not Enough memory to create Image Data");
        return nullptr;
    }

    // parse Image Data
    uint64_t rawDataIndex = 0;
    const uint64_t totalData = pDescOut->height * pDescOut->width * numInputChannels;
    for (uint32_t h = 0; h < pDescOut->height; h++)
    {
        // get to the begining of scanline and skip two uint32_t
        const math::Half* data = reinterpret_cast<math::Half*>((char*)pStartOffset + (offsetList[h] + sizeof(uint32_t) + sizeof(uint32_t)));
        for (uint32_t w = 0; w < pDescOut->width; w++)
        {
            for (uint32_t c = 0; c < numInputChannels; c++)
            {
                QRE_ASSERT(rawDataIndex <= totalData);
                rawData[rawDataIndex++] = *(const_cast<math::Half*>(data + (pDescOut->width * (outChannelOrder[c]) + w)));
            }
        }
    }

    return reinterpret_cast<uint8_t*>(rawData);
}

static uint8_t* loadDdsFromMemory(ImageDesc* descOut, const void* fileData, size_t fileSize)
{
    struct DdsFile
    {
        uint32_t magic;
        DDS_HEADER header;
        uint8_t bytes[1];
    };

    struct DdsFile10
    {
        uint32_t magic;
        DDS_HEADER header;
        DDS_HEADER_DXT10 header10;
        uint8_t bytes[1];
    };

    const DdsFile* ddsFile = reinterpret_cast<const DdsFile*>(fileData);
    const DdsFile10* ddsFile10 = reinterpret_cast<const DdsFile10*>(fileData);
    if (fileSize < sizeof(DDS_HEADER) + sizeof(uint32_t) || ddsFile->magic != DDS_MAGIC || ddsFile->header.size != sizeof(DDS_HEADER))
    {
        return nullptr;
    }

    descOut->width = math::max(ddsFile->header.width, 1u);
    descOut->height = math::max(ddsFile->header.height, 1u);
    descOut->depth = math::max(ddsFile->header.depth, 1u);
    descOut->levelCount = (ddsFile->header.flags & DDS_HEADER_FLAGS_MIPMAP) ? ddsFile->header.mipMapCount : 1;
    descOut->sampleCount = 1;

    const uint8_t* texels = nullptr;
    if (ddsFile->header.ddspf.fourCC == DDSPF_DX10.fourCC)
    {
        static constexpr ImageFormat s_dxgiFormatToImageFormat[] = {
            ImageFormat_Unknown,        //DXGI_FORMAT_UNKNOWN = 0,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32G32B32A32_TYPELESS = 1,
            ImageFormat_Rgba32Float,    //DXGI_FORMAT_R32G32B32A32_FLOAT = 2,
            ImageFormat_Rgba32Uint,     //DXGI_FORMAT_R32G32B32A32_UINT = 3,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32G32B32A32_SINT = 4,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32G32B32_TYPELESS = 5,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32G32B32_FLOAT = 6,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32G32B32_UINT = 7,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32G32B32_SINT = 8,
            ImageFormat_Unknown,        //DXGI_FORMAT_R16G16B16A16_TYPELESS = 9,
            ImageFormat_Rgba16Float,    //DXGI_FORMAT_R16G16B16A16_FLOAT = 10,
            ImageFormat_Rgba16Unorm,    //DXGI_FORMAT_R16G16B16A16_UNORM = 11,
            ImageFormat_Rgba16Uint,     //DXGI_FORMAT_R16G16B16A16_UINT = 12,
            ImageFormat_Unknown,        //DXGI_FORMAT_R16G16B16A16_SNORM = 13,
            ImageFormat_Unknown,        //DXGI_FORMAT_R16G16B16A16_SINT = 14,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32G32_TYPELESS = 15,
            ImageFormat_Rg32Float,      //DXGI_FORMAT_R32G32_FLOAT = 16,
            ImageFormat_Rg32Uint,       //DXGI_FORMAT_R32G32_UINT = 17,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32G32_SINT = 18,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32G8X24_TYPELESS = 19,
            ImageFormat_D32FloatS8Uint, //DXGI_FORMAT_D32_FLOAT_S8X24_UINT = 20,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS = 21,
            ImageFormat_Unknown,        //DXGI_FORMAT_X32_TYPELESS_G8X24_UINT = 22,
            ImageFormat_Unknown,        //DXGI_FORMAT_R10G10B10A2_TYPELESS = 23,
            ImageFormat_Rgb10A2Unorm,   //DXGI_FORMAT_R10G10B10A2_UNORM = 24,
            ImageFormat_Unknown,        //DXGI_FORMAT_R10G10B10A2_UINT = 25,
            ImageFormat_Rg11B10Float,   //DXGI_FORMAT_R11G11B10_FLOAT = 26,
            ImageFormat_Unknown,        //DXGI_FORMAT_R8G8B8A8_TYPELESS = 27,
            ImageFormat_Rgba8Unorm,     //DXGI_FORMAT_R8G8B8A8_UNORM = 28,
            ImageFormat_Rgba8Srgb,      //DXGI_FORMAT_R8G8B8A8_UNORM_SRGB = 29,
            ImageFormat_Unknown,        //DXGI_FORMAT_R8G8B8A8_UINT = 30,
            ImageFormat_Unknown,        //DXGI_FORMAT_R8G8B8A8_SNORM = 31,
            ImageFormat_Unknown,        //DXGI_FORMAT_R8G8B8A8_SINT = 32,
            ImageFormat_Unknown,        //DXGI_FORMAT_R16G16_TYPELESS = 33,
            ImageFormat_Rg16Float,      //DXGI_FORMAT_R16G16_FLOAT = 34,
            ImageFormat_Rg16Unorm,      //DXGI_FORMAT_R16G16_UNORM = 35,
            ImageFormat_Rg16Uint,       //DXGI_FORMAT_R16G16_UINT = 36,
            ImageFormat_Unknown,        //DXGI_FORMAT_R16G16_SNORM = 37,
            ImageFormat_Unknown,        //DXGI_FORMAT_R16G16_SINT = 38,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32_TYPELESS = 39,
            ImageFormat_D32Float,       //DXGI_FORMAT_D32_FLOAT = 40,
            ImageFormat_R32Float,       //DXGI_FORMAT_R32_FLOAT = 41,
            ImageFormat_R32Uint,        //DXGI_FORMAT_R32_UINT = 42,
            ImageFormat_Unknown,        //DXGI_FORMAT_R32_SINT = 43,
            ImageFormat_Unknown,        //DXGI_FORMAT_R24G8_TYPELESS = 44,
            ImageFormat_D24UnormS8Uint, //DXGI_FORMAT_D24_UNORM_S8_UINT = 45,
            ImageFormat_D24UnormS8Uint, //DXGI_FORMAT_R24_UNORM_X8_TYPELESS = 46,
            ImageFormat_Unknown,        //DXGI_FORMAT_X24_TYPELESS_G8_UINT = 47,
            ImageFormat_Unknown,        //DXGI_FORMAT_R8G8_TYPELESS = 48,
            ImageFormat_Rg8Unorm,       //DXGI_FORMAT_R8G8_UNORM = 49,
            ImageFormat_Rg8Uint,        //DXGI_FORMAT_R8G8_UINT = 50,
            ImageFormat_Unknown,        //DXGI_FORMAT_R8G8_SNORM = 51,
            ImageFormat_Unknown,        //DXGI_FORMAT_R8G8_SINT = 52,
            ImageFormat_Unknown,        //DXGI_FORMAT_R16_TYPELESS = 53,
            ImageFormat_R16Float,       //DXGI_FORMAT_R16_FLOAT = 54,
            ImageFormat_Unknown,        //DXGI_FORMAT_D16_UNORM = 55,
            ImageFormat_R16Unorm,       //DXGI_FORMAT_R16_UNORM = 56,
            ImageFormat_R16Uint,        //DXGI_FORMAT_R16_UINT = 57,
            ImageFormat_Unknown,        //DXGI_FORMAT_R16_SNORM = 58,
            ImageFormat_Unknown,        //DXGI_FORMAT_R16_SINT = 59,
            ImageFormat_Unknown,        //DXGI_FORMAT_R8_TYPELESS = 60,
            ImageFormat_R8Unorm,        //DXGI_FORMAT_R8_UNORM = 61,
            ImageFormat_R8Uint,         //DXGI_FORMAT_R8_UINT = 62,
            ImageFormat_Unknown,        //DXGI_FORMAT_R8_SNORM = 63,
            ImageFormat_Unknown,        //DXGI_FORMAT_R8_SINT = 64,
            ImageFormat_Unknown,        //DXGI_FORMAT_A8_UNORM = 65,
            ImageFormat_Unknown,        //DXGI_FORMAT_R1_UNORM = 66,
            ImageFormat_Unknown,        //DXGI_FORMAT_R9G9B9E5_SHAREDEXP = 67,
            ImageFormat_Unknown,        //DXGI_FORMAT_R8G8_B8G8_UNORM = 68,
            ImageFormat_Unknown,        //DXGI_FORMAT_G8R8_G8B8_UNORM = 69,
            ImageFormat_Unknown,        //DXGI_FORMAT_BC1_TYPELESS = 70,
            ImageFormat_Bc1Unorm,       //DXGI_FORMAT_BC1_UNORM = 71,
            ImageFormat_Bc1Srgb,        //DXGI_FORMAT_BC1_UNORM_SRGB = 72,
            ImageFormat_Unknown,        //DXGI_FORMAT_BC2_TYPELESS = 73,
            ImageFormat_Bc2Unorm,       //DXGI_FORMAT_BC2_UNORM = 74,
            ImageFormat_Bc2Srgb,        //DXGI_FORMAT_BC2_UNORM_SRGB = 75,
            ImageFormat_Unknown,        //DXGI_FORMAT_BC3_TYPELESS = 76,
            ImageFormat_Bc3Unorm,       //DXGI_FORMAT_BC3_UNORM = 77,
            ImageFormat_Bc3Srgb,        //DXGI_FORMAT_BC3_UNORM_SRGB = 78,
            ImageFormat_Unknown,        //DXGI_FORMAT_BC4_TYPELESS = 79,
            ImageFormat_Bc4Unorm,       //DXGI_FORMAT_BC4_UNORM = 80,
            ImageFormat_Unknown,        //DXGI_FORMAT_BC4_SNORM = 81,
            ImageFormat_Unknown,        //DXGI_FORMAT_BC5_TYPELESS = 82,
            ImageFormat_Bc5Unorm,       //DXGI_FORMAT_BC5_UNORM = 83,
            ImageFormat_Bc5Snorm,       //DXGI_FORMAT_BC5_SNORM = 84,
            ImageFormat_Unknown,        //DXGI_FORMAT_B5G6R5_UNORM = 85,
            ImageFormat_Unknown,        //DXGI_FORMAT_B5G5R5A1_UNORM = 86,
            ImageFormat_Bgra8Unorm,     //DXGI_FORMAT_B8G8R8A8_UNORM = 87,
            ImageFormat_Unknown,        //DXGI_FORMAT_B8G8R8X8_UNORM = 88,
            ImageFormat_Unknown,        //DXGI_FORMAT_R10G10B10_XR_BIAS_A2_UNORM = 89,
            ImageFormat_Unknown,        //DXGI_FORMAT_B8G8R8A8_TYPELESS = 90,
            ImageFormat_Bgra8Srgb,      //DXGI_FORMAT_B8G8R8A8_UNORM_SRGB = 91,
            ImageFormat_Unknown,        //DXGI_FORMAT_B8G8R8X8_TYPELESS = 92,
            ImageFormat_Unknown,        //DXGI_FORMAT_B8G8R8X8_UNORM_SRGB = 93,
            ImageFormat_Unknown,        //DXGI_FORMAT_BC6H_TYPELESS = 94,
            ImageFormat_Bc6Ufloat,      //DXGI_FORMAT_BC6H_UF16 = 95,
            ImageFormat_Bc6Sfloat,      //DXGI_FORMAT_BC6H_SF16 = 96,
            ImageFormat_Unknown,        //DXGI_FORMAT_BC7_TYPELESS = 97,
            ImageFormat_Bc7Unorm,       //DXGI_FORMAT_BC7_UNORM = 98,
            ImageFormat_Bc7Srgb,        //DXGI_FORMAT_BC7_UNORM_SRGB = 99,
            ImageFormat_Unknown,        //DXGI_FORMAT_AYUV = 100,
            ImageFormat_Unknown,        //DXGI_FORMAT_Y410 = 101,
            ImageFormat_Unknown,        //DXGI_FORMAT_Y416 = 102,
            ImageFormat_Unknown,        //DXGI_FORMAT_NV12 = 103,
            ImageFormat_Unknown,        //DXGI_FORMAT_P010 = 104,
            ImageFormat_Unknown,        //DXGI_FORMAT_P016 = 105,
            ImageFormat_Unknown,        //DXGI_FORMAT_420_OPAQUE = 106,
            ImageFormat_Unknown,        //DXGI_FORMAT_YUY2 = 107,
            ImageFormat_Unknown,        //DXGI_FORMAT_Y210 = 108,
            ImageFormat_Unknown,        //DXGI_FORMAT_Y216 = 109,
            ImageFormat_Unknown,        //DXGI_FORMAT_NV11 = 110,
            ImageFormat_Unknown,        //DXGI_FORMAT_AI44 = 111,
            ImageFormat_Unknown,        //DXGI_FORMAT_IA44 = 112,
            ImageFormat_Unknown,        //DXGI_FORMAT_P8 = 113,
            ImageFormat_Unknown,        //DXGI_FORMAT_A8P8 = 114,
            ImageFormat_Unknown,        //DXGI_FORMAT_B4G4R4A4_UNORM = 115,
            ImageFormat_Unknown,        //DXGI_FORMAT_P208 = 130,
            ImageFormat_Unknown,        //DXGI_FORMAT_V208 = 131,
            ImageFormat_Unknown,        //DXGI_FORMAT_V408 = 132,
        };

        if (ddsFile10->header10.dxgiFormat > std::size(s_dxgiFormatToImageFormat))
        {
            return nullptr;
        }
        descOut->format = s_dxgiFormatToImageFormat[ddsFile10->header10.dxgiFormat];
        if (descOut->format == ImageFormat_Unknown)
        {
            return nullptr;
        }

        descOut->arrayCount = math::max(ddsFile10->header10.arraySize, 1u);
        bool isArray = descOut->arrayCount > 1;

        if (ddsFile10->header10.miscFlag & DDS_RESOURCE_MISC_TEXTURECUBE)
        {
            descOut->type = ImageType_Cube;
        }
        else
        {
            switch (ddsFile10->header10.resourceDimension)
            {
            case DDS_DIMENSION_TEXTURE1D:
                descOut->type = isArray ? ImageType_1DArray : ImageType_1D;
                break;
            case DDS_DIMENSION_TEXTURE2D:
                descOut->type = isArray ? ImageType_2DArray : ImageType_2D;
                break;
            case DDS_DIMENSION_TEXTURE3D:
                descOut->type = ImageType_3D;
                break;
            default:
                QRE_ERROR_MSG("Invalid texture type.");
            }
        }

        texels = ddsFile10->bytes;
    }
    else
    {
        if (ddsFile->header.caps2 & DDS_CUBEMAP)
        {
            descOut->type = ImageType_Cube;
        }
        else if (ddsFile->header.depth > 1)
        {
            descOut->type = ImageType_3D;
        }
        else
        {
            descOut->type = ImageType_2D;
        }

        // Color space information is not present in pre-dx10 dds files, so we
        // assume all 8-bit-per-channel formats are SRGB.
        if ((ddsFile->header.flags & DDS_FOURCC) != 0 && ddsFile->header.ddspf.fourCC != 0)
        {
            switch (ddsFile->header.ddspf.fourCC)
            {
            case DDSFOURCC_DXT1:
                descOut->format = ImageFormat_Dxt1Srgb;
                break;
            case DDSFOURCC_DXT2:
            case DDSFOURCC_DXT3:
                descOut->format = ImageFormat_Dxt3Srgb;
                break;
            case DDSFOURCC_DXT4:
            case DDSFOURCC_DXT5:
                descOut->format = ImageFormat_Dxt5Srgb;
                break;
            case DDSFOURCC_BC4:
                descOut->format = ImageFormat_Bc4Unorm;
                break;
            case DDSFOURCC_BC5:
                descOut->format = ImageFormat_Bc5Unorm;
                break;
            case DDSFOURCC_R16F:
                descOut->format = ImageFormat_R16Float;
                break;
            case DDSFOURCC_A16B16G16R16F:
                descOut->format = ImageFormat_Rgba16Float;
                break;
            default:
                QRE_ERROR_MSG("Unsupported pixel format.");
            }
        }
        else
        {
            auto& ddspf = ddsFile->header.ddspf;
            if (ddspf.RGBBitCount == 8)
            {
                descOut->format = ImageFormat_R8Unorm;
            }
            else if (ddspf.RGBBitCount == 32)
            {
                if (ddspf.ABitMask == 0xff000000 && ddspf.RBitMask == 0x00ff0000 && ddspf.GBitMask == 0x0000ff00 && ddspf.BBitMask == 0x000000ff)
                {
                    descOut->format = ImageFormat_Bgra8Srgb;
                }
                else if (ddspf.ABitMask == 0xff000000 && ddspf.BBitMask == 0x00ff0000 && ddspf.GBitMask == 0x0000ff00 && ddspf.RBitMask == 0x000000ff)
                {
                    descOut->format = ImageFormat_Rgba8Srgb;
                }
                else if (ddspf.GBitMask == 0xffff0000 && ddspf.RBitMask == 0x0000ffff)
                {
                    descOut->format = ImageFormat_Rg16Unorm;
                }
                else
                {
                    QRE_ERROR_MSG("Unsupported pixel format.");
                }
            }
            else
            {
                QRE_ERROR_MSG("Unsupported pixel format.");
            }
        }

        descOut->arrayCount = 1;
        texels = ddsFile->bytes;
    }

    size_t byteCount = ImageByteCount(*descOut);
    uint8_t* texelsOut = static_cast<uint8_t*>(malloc(byteCount));
    QRE_ASSERT(texelsOut != nullptr);

    memcpy(texelsOut, texels, byteCount);
    return texelsOut;
}

// Decode a PNG file from memory using the Wuffs library.
// The output is always RGBA (non-premultiplied alpha), either 8-bit or 16-bit per channel.
static uint8_t* loadPngFromMemory(ImageDesc* descOut, const void* fileData, size_t fileSize)
{
    wuffs_png__decoder* decoder = wuffs_png__decoder__alloc();
    if (!decoder)
    {
        return nullptr;
    }

    wuffs_base__image_config ic;
    wuffs_base__io_buffer src = wuffs_base__ptr_u8__reader((uint8_t*)fileData, fileSize, true);
    wuffs_base__status status = wuffs_png__decoder__decode_image_config(decoder, &ic, &src);
    if (status.repr)
    {
        free(decoder);
        return nullptr;
    }

    const uint32_t width = ic.pixcfg.width();
    const uint32_t height = ic.pixcfg.height();

    // Force the output pixel format to RGBA_NONPREMUL regardless of the source format.
    ic.pixcfg.set(WUFFS_BASE__PIXEL_FORMAT__RGBA_NONPREMUL, WUFFS_BASE__PIXEL_SUBSAMPLING__NONE, width, height);

    descOut->type = ImageType_2D;
    descOut->width = width;
    descOut->height = height;
    descOut->depth = 1;
    descOut->levelCount = 1;
    descOut->sampleCount = 1;
    descOut->arrayCount = 1;

    const uint32_t bitsPerPixel = ic.pixcfg.pixel_format().bits_per_pixel();
    const uint32_t bitsPerChannel = bitsPerPixel / 4;
    if (bitsPerChannel == 8)
    {
        descOut->format = ImageFormat_Rgba8Unorm;
    }
    else if (bitsPerChannel == 16)
    {
        descOut->format = ImageFormat_Rgba16Unorm;
    }
    else
    {
        free(decoder);
        return nullptr;
    }

    // Create the decoder work buffer
    const size_t workburLength = decoder->workbuf_len().max_incl;
    wuffs_base__slice_u8 workbuf_slice = wuffs_base__make_slice_u8((uint8_t*)malloc(workburLength), workburLength);
    if (!workbuf_slice.ptr)
    {
        free(decoder);
        return nullptr;
    }

    // Cast to size_t before multiplying to avoid uint32_t overflow on large images.
    const size_t imageDataSize = static_cast<size_t>(width) * static_cast<size_t>(height) * g_imageInfo[descOut->format].blockSize;
    wuffs_base__slice_u8 pixbuf_slice = wuffs_base__make_slice_u8((uint8_t*)malloc(imageDataSize), imageDataSize);
    if (!pixbuf_slice.ptr)
    {
        free(workbuf_slice.ptr);
        free(decoder);
        return nullptr;
    }

    wuffs_base__pixel_buffer pb;
    status = wuffs_base__pixel_buffer__set_from_slice(&pb, &ic.pixcfg, pixbuf_slice);
    if (status.repr)
    {
        free(pixbuf_slice.ptr);
        free(workbuf_slice.ptr);
        free(decoder);
        return nullptr;
    }

    // Decode the pixels
    status = wuffs_png__decoder__decode_frame(decoder, &pb, &src, WUFFS_BASE__PIXEL_BLEND__SRC, workbuf_slice, NULL);
    if (status.repr)
    {
        free(pixbuf_slice.ptr);
        free(workbuf_slice.ptr);
        free(decoder);
        return nullptr;
    }

    free(workbuf_slice.ptr);
    free(decoder);

    return pixbuf_slice.ptr;
}

// Swizzle between BGRA8 and RGBA8 and compact to minimal pitch. src and dst may be the same address.
static void swizzleBr(uint8_t* dst, const uint8_t* src, size_t srcPitch, size_t width, size_t height)
{
    QRE_ASSERT(dst != nullptr);
    QRE_ASSERT(src != nullptr);
    QRE_ASSERT(srcPitch > 0);
    QRE_ASSERT(width > 0);
    QRE_ASSERT(height > 0);

    size_t dstPitch = width * 4;

    for (size_t j = 0; j < height; ++j)
    {
        size_t x = 0;

#if QRE_HAS_NEON || QRE_HAS_SSE
        size_t xMax = AlignDown(width, 4);
        for (; x < xMax; x += 4)
        {
            // process 4 pixels at a time
#    if QRE_HAS_SSE
            __m128i src4 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + x * 4));
            src4 = _mm_shuffle_epi8(src4, _mm_setr_epi8(2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15));
            _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + x * 4), src4);
#    else
            uint8x16_t src4 = vld1q_u8(src + x * 4);
            constexpr uint8_t shuffle[] = { 2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15 };
            src4 = vqtbl1q_u8(src4, vld1q_u8(shuffle));
            vst1q_u8(dst + x * 4, src4);
#    endif
        }
#endif

        // handle remaining pixels
        for (; x < width; ++x)
        {
            uint8_t s0 = src[x * 4 + 0];
            uint8_t s1 = src[x * 4 + 1];
            uint8_t s2 = src[x * 4 + 2];
            uint8_t s3 = src[x * 4 + 3];
            dst[x * 4 + 0] = s2;
            dst[x * 4 + 1] = s1;
            dst[x * 4 + 2] = s0;
            dst[x * 4 + 3] = s3;
        }

        dst += dstPitch;
        src += srcPitch;
    }
}

uint8_t ImageLinearToSrgb(float lin)
{
    /*
        linear->sRGB transform:
        if (lin <= 0.0031308f)
        {
            return uint8_t(math::lround(3294.6f * lin));
        }
        else
        {
            return uint8_t(math::lround(269.025f * math::pow(lin, 1.0f / 2.4f) - 14.025f));
        }

        Approximate with a table lookup: one for dark values, and another for the rest.
    */
    static const float s_srgbTabHiBegin = 0.0625f;
    static const uint8_t s_srgbTabLo[] = {
        0,  0,  1,  1,  2,  2,  2,  3,  3,  4,  4,  4,  5,  5,  6,  6,  6,  7,  7,  8,  8,  8,  9,  9,  10, 10, 10, 11, 11, 12, 12, 12, 13, 13, 13, 14, 14, 14, 15, 15, 15, 16, 16,
        16, 16, 17, 17, 17, 18, 18, 18, 18, 19, 19, 19, 19, 20, 20, 20, 20, 21, 21, 21, 21, 22, 22, 22, 22, 23, 23, 23, 23, 23, 24, 24, 24, 24, 24, 25, 25, 25, 25, 25, 26, 26, 26,
        26, 26, 27, 27, 27, 27, 27, 28, 28, 28, 28, 28, 29, 29, 29, 29, 29, 29, 30, 30, 30, 30, 30, 30, 31, 31, 31, 31, 31, 31, 32, 32, 32, 32, 32, 32, 33, 33, 33, 33, 33, 33, 34,
        34, 34, 34, 34, 34, 34, 35, 35, 35, 35, 35, 35, 35, 36, 36, 36, 36, 36, 36, 36, 37, 37, 37, 37, 37, 37, 37, 38, 38, 38, 38, 38, 38, 38, 39, 39, 39, 39, 39, 39, 39, 40, 40,
        40, 40, 40, 40, 40, 40, 41, 41, 41, 41, 41, 41, 41, 41, 42, 42, 42, 42, 42, 42, 42, 42, 43, 43, 43, 43, 43, 43, 43, 43, 43, 44, 44, 44, 44, 44, 44, 44, 44, 45, 45, 45, 45,
        45, 45, 45, 45, 45, 46, 46, 46, 46, 46, 46, 46, 46, 46, 47, 47, 47, 47, 47, 47, 47, 47, 47, 48, 48, 48, 48, 48, 48, 48, 48, 48, 49, 49, 49, 49, 49, 49, 49, 49, 49, 49, 50,
        50, 50, 50, 50, 50, 50, 50, 50, 50, 51, 51, 51, 51, 51, 51, 51, 51, 51, 51, 52, 52, 52, 52, 52, 52, 52, 52, 52, 52, 53, 53, 53, 53, 53, 53, 53, 53, 53, 53, 54, 54, 54, 54,
        54, 54, 54, 54, 54, 54, 54, 55, 55, 55, 55, 55, 55, 55, 55, 55, 55, 55, 56, 56, 56, 56, 56, 56, 56, 56, 56, 56, 56, 57, 57, 57, 57, 57, 57, 57, 57, 57, 57, 57, 58, 58, 58,
        58, 58, 58, 58, 58, 58, 58, 58, 58, 59, 59, 59, 59, 59, 59, 59, 59, 59, 59, 59, 59, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 61, 61, 61, 61, 61, 61, 61, 61, 61, 61,
        61, 61, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 65, 65, 65,
        65, 65, 65, 65, 65, 65, 65, 65, 65, 65, 66, 66, 66, 66, 66, 66, 66, 66, 66, 66, 66, 66, 66, 66, 67, 67, 67, 67, 67, 67, 67, 67, 67, 67, 67, 67, 67, 68, 68, 68, 68, 68, 68,
        68, 68, 68, 68, 68, 68, 68, 68, 69, 69, 69, 69, 69, 69, 69, 69, 69, 69, 69, 69, 69, 69, 70, 70, 70, 70, 70, 70, 70, 70, 70, 70, 70, 70, 70, 70, 71, 71, 71,
    };
    static const uint8_t s_srgbTabHi[] = {
        71,  72,  73,  74,  75,  76,  77,  78,  78,  79,  80,  81,  82,  83,  84,  85,  85,  86,  87,  88,  89,  89,  90,  91,  92,  93,  93,  94,  95,  95,  96,  97,
        98,  98,  99,  100, 100, 101, 102, 102, 103, 104, 104, 105, 106, 106, 107, 108, 108, 109, 109, 110, 111, 111, 112, 112, 113, 114, 114, 115, 115, 116, 116, 117,
        118, 118, 119, 119, 120, 120, 121, 121, 122, 122, 123, 124, 124, 125, 125, 126, 126, 127, 127, 128, 128, 129, 129, 130, 130, 131, 131, 132, 132, 133, 133, 133,
        134, 134, 135, 135, 136, 136, 137, 137, 138, 138, 139, 139, 140, 140, 140, 141, 141, 142, 142, 143, 143, 143, 144, 144, 145, 145, 146, 146, 146, 147, 147, 148,
        148, 149, 149, 149, 150, 150, 151, 151, 151, 152, 152, 153, 153, 153, 154, 154, 155, 155, 155, 156, 156, 157, 157, 157, 158, 158, 159, 159, 159, 160, 160, 160,
        161, 161, 162, 162, 162, 163, 163, 163, 164, 164, 165, 165, 165, 166, 166, 166, 167, 167, 167, 168, 168, 168, 169, 169, 170, 170, 170, 171, 171, 171, 172, 172,
        172, 173, 173, 173, 174, 174, 174, 175, 175, 175, 176, 176, 176, 177, 177, 177, 178, 178, 178, 179, 179, 179, 180, 180, 180, 181, 181, 181, 182, 182, 182, 183,
        183, 183, 183, 184, 184, 184, 185, 185, 185, 186, 186, 186, 187, 187, 187, 188, 188, 188, 188, 189, 189, 189, 190, 190, 190, 191, 191, 191, 191, 192, 192, 192,
        193, 193, 193, 194, 194, 194, 194, 195, 195, 195, 196, 196, 196, 196, 197, 197, 197, 198, 198, 198, 198, 199, 199, 199, 200, 200, 200, 200, 201, 201, 201, 202,
        202, 202, 202, 203, 203, 203, 204, 204, 204, 204, 205, 205, 205, 205, 206, 206, 206, 207, 207, 207, 207, 208, 208, 208, 208, 209, 209, 209, 210, 210, 210, 210,
        211, 211, 211, 211, 212, 212, 212, 212, 213, 213, 213, 213, 214, 214, 214, 214, 215, 215, 215, 216, 216, 216, 216, 217, 217, 217, 217, 218, 218, 218, 218, 219,
        219, 219, 219, 220, 220, 220, 220, 221, 221, 221, 221, 222, 222, 222, 222, 223, 223, 223, 223, 224, 224, 224, 224, 224, 225, 225, 225, 225, 226, 226, 226, 226,
        227, 227, 227, 227, 228, 228, 228, 228, 229, 229, 229, 229, 230, 230, 230, 230, 230, 231, 231, 231, 231, 232, 232, 232, 232, 233, 233, 233, 233, 233, 234, 234,
        234, 234, 235, 235, 235, 235, 236, 236, 236, 236, 236, 237, 237, 237, 237, 238, 238, 238, 238, 238, 239, 239, 239, 239, 240, 240, 240, 240, 240, 241, 241, 241,
        241, 242, 242, 242, 242, 242, 243, 243, 243, 243, 244, 244, 244, 244, 244, 245, 245, 245, 245, 246, 246, 246, 246, 246, 247, 247, 247, 247, 247, 248, 248, 248,
        248, 249, 249, 249, 249, 249, 250, 250, 250, 250, 250, 251, 251, 251, 251, 251, 252, 252, 252, 252, 253, 253, 253, 253, 253, 254, 254, 254, 254, 254, 255, 255,
    };

    if (lin < s_srgbTabHiBegin)
    {
        size_t idx = size_t(lin * ((std::size(s_srgbTabLo) / s_srgbTabHiBegin)));
        idx = math::min(idx, std::size(s_srgbTabLo) - 1);
        return s_srgbTabLo[idx];
    }
    else
    {
        size_t idx = size_t((lin - s_srgbTabHiBegin) * ((std::size(s_srgbTabHi) / (1.0f - s_srgbTabHiBegin))));
        idx = math::min(idx, std::size(s_srgbTabHi) - 1);
        return s_srgbTabHi[idx];
    }
}

float ImageSrgbToLinear(uint8_t srgb)
{
    static const float s_linearTab[256] = {
        0.00000000f, 0.00030353f, 0.00060705f, 0.00091058f, 0.00121411f, 0.00151763f, 0.00182116f, 0.00212469f, 0.00242822f, 0.00273174f, 0.00303527f, 0.00334654f, 0.00367651f,
        0.00402472f, 0.00439144f, 0.00477695f, 0.00518152f, 0.00560539f, 0.00604883f, 0.00651209f, 0.00699541f, 0.00749903f, 0.00802319f, 0.00856812f, 0.00913406f, 0.00972122f,
        0.01032982f, 0.01096009f, 0.01161224f, 0.01228649f, 0.01298303f, 0.01370208f, 0.01444384f, 0.01520851f, 0.01599629f, 0.01680738f, 0.01764195f, 0.01850022f, 0.01938236f,
        0.02028856f, 0.02121901f, 0.02217388f, 0.02315336f, 0.02415763f, 0.02518686f, 0.02624122f, 0.02732089f, 0.02842604f, 0.02955683f, 0.03071344f, 0.03189603f, 0.03310476f,
        0.03433981f, 0.03560131f, 0.03688945f, 0.03820436f, 0.03954624f, 0.04091520f, 0.04231141f, 0.04373503f, 0.04518620f, 0.04666508f, 0.04817182f, 0.04970656f, 0.05126947f,
        0.05286065f, 0.05448028f, 0.05612849f, 0.05780543f, 0.05951124f, 0.06124607f, 0.06301003f, 0.06480328f, 0.06662595f, 0.06847818f, 0.07036011f, 0.07227186f, 0.07421358f,
        0.07618539f, 0.07818743f, 0.08021983f, 0.08228271f, 0.08437622f, 0.08650047f, 0.08865561f, 0.09084173f, 0.09305898f, 0.09530748f, 0.09758736f, 0.09989874f, 0.10224175f,
        0.10461649f, 0.10702311f, 0.10946172f, 0.11193243f, 0.11443538f, 0.11697067f, 0.11953843f, 0.12213880f, 0.12477184f, 0.12743770f, 0.13013649f, 0.13286833f, 0.13563335f,
        0.13843162f, 0.14126331f, 0.14412849f, 0.14702728f, 0.14995980f, 0.15292616f, 0.15592647f, 0.15896086f, 0.16202940f, 0.16513222f, 0.16826940f, 0.17144109f, 0.17464739f,
        0.17788841f, 0.18116423f, 0.18447499f, 0.18782076f, 0.19120167f, 0.19461781f, 0.19806930f, 0.20155624f, 0.20507871f, 0.20863685f, 0.21223073f, 0.21586053f, 0.21952623f,
        0.22322798f, 0.22696589f, 0.23074007f, 0.23455065f, 0.23839766f, 0.24228120f, 0.24620140f, 0.25015837f, 0.25415218f, 0.25818291f, 0.26225072f, 0.26635566f, 0.27049786f,
        0.27467737f, 0.27889434f, 0.28314880f, 0.28744090f, 0.29177070f, 0.29613832f, 0.30054384f, 0.30498737f, 0.30946895f, 0.31398875f, 0.31854683f, 0.32314324f, 0.32777813f,
        0.33245158f, 0.33716366f, 0.34191445f, 0.34670410f, 0.35153270f, 0.35640025f, 0.36130688f, 0.36625269f, 0.37123778f, 0.37626222f, 0.38132611f, 0.38642952f, 0.39157256f,
        0.39675531f, 0.40197787f, 0.40724030f, 0.41254270f, 0.41788515f, 0.42326775f, 0.42869055f, 0.43415371f, 0.43965724f, 0.44520125f, 0.45078585f, 0.45641106f, 0.46207705f,
        0.46778384f, 0.47353154f, 0.47932023f, 0.48514998f, 0.49102089f, 0.49693304f, 0.50288659f, 0.50888145f, 0.51491779f, 0.52099568f, 0.52711523f, 0.53327650f, 0.53947961f,
        0.54572457f, 0.55201149f, 0.55834049f, 0.56471163f, 0.57112491f, 0.57758051f, 0.58407849f, 0.59061891f, 0.59720188f, 0.60382742f, 0.61049563f, 0.61720663f, 0.62396044f,
        0.63075721f, 0.63759696f, 0.64447975f, 0.65140569f, 0.65837485f, 0.66538733f, 0.67244321f, 0.67954254f, 0.68668544f, 0.69387192f, 0.70110202f, 0.70837593f, 0.71569365f,
        0.72305524f, 0.73046088f, 0.73791057f, 0.74540436f, 0.75294232f, 0.76052463f, 0.76815128f, 0.77582234f, 0.78353792f, 0.79129803f, 0.79910284f, 0.80695236f, 0.81484669f,
        0.82278585f, 0.83076996f, 0.83879912f, 0.84687328f, 0.85499269f, 0.86315727f, 0.87136722f, 0.87962234f, 0.88792318f, 0.89626938f, 0.90466136f, 0.91309869f, 0.92158204f,
        0.93011087f, 0.93868589f, 0.94730657f, 0.95597351f, 0.96468627f, 0.97344548f, 0.98225057f, 0.99110222f, 1.00000000f,
    };

    return s_linearTab[srgb];
}

math::Vec3f ImageRgbToXyz(const math::Vec3f& rgb)
{
    static constexpr math::Mat3f s_xyzFromRgb = {
        {
            0.4887180f,
            0.1762044f,
            0.0000000f,
        },
        {
            0.3106803f,
            0.8129847f,
            0.0102048f,
        },
        {
            0.2006017f,
            0.0108109f,
            0.9897852f,
        },
    };

    return s_xyzFromRgb * rgb;
}

math::Vec3f ImageXyzToRgb(const math::Vec3f& xyz)
{
    static constexpr math::Mat3f s_rgbFromXyz = {
        {
            2.3706743f,
            -0.5138850f,
            0.0052982f,
        },
        {
            -0.9000405f,
            1.4253036f,
            -0.0146949f,
        },
        {
            -0.4706338f,
            0.0885814f,
            1.0093968f,
        },
    };

    return s_rgbFromXyz * xyz;
}

uint32_t ImageLevelCount(uint32_t width, uint32_t height, uint32_t depth)
{
    QRE_ASSERT_MSG(width > 0 && height > 0 && depth > 0, "Invalid texture dimensions");

    return math::fls(math::max(width, height, depth));
}

// Compute the total byte count for an image, summing all mip levels.
// Each mip level's dimensions are rounded up to the block size before computing the pitch.
// rowPitchAlignment and dataPlacementAlignment allow callers to match GPU memory layout requirements.
size_t ImageByteCount(ImageType type,
                      ImageFormat fmt,
                      uint32_t width,
                      uint32_t height,
                      uint32_t depth,
                      uint32_t levelCount,
                      uint32_t sampleCount,
                      uint32_t arrayCount,
                      uint32_t rowPitchAlignment,
                      uint32_t dataPlacementAlignment)
{
    QRE_IMAGE_ASSERT_VALID_DIMS(type, width, height, depth, arrayCount, sampleCount, levelCount);
    QRE_ASSERT(rowPitchAlignment);

    // Cube maps are stored as 6 array slices.
    if (type == ImageType_Cube)
    {
        arrayCount *= 6;
    }

    const ImageFormatInfo& blockInfo = g_imageInfo[fmt];

    size_t totalSize = 0;

    while (levelCount-- > 0)
    {
        // Round up to the next block boundary before computing the pitch.
        width = AlignUp(width, blockInfo.blockW);
        height = AlignUp(height, blockInfo.blockH);

        const uint32_t rowPitch = AlignUp((width / blockInfo.blockW) * blockInfo.blockSize, rowPitchAlignment);
        const uint32_t depthPitch = rowPitch * (height / blockInfo.blockH);

        totalSize += AlignUp(depthPitch * depth, dataPlacementAlignment);

        // Halve dimensions for the next mip level, clamping to 1.
        width = math::max(width >> 1u, 1u);
        height = math::max(height >> 1u, 1u);
        depth = math::max(depth >> 1u, 1u);
    }

    return totalSize * arrayCount * sampleCount;
}

size_t ImageByteCount(const ImageDesc& image)
{
    return ImageByteCount(image.type, image.format, image.width, image.height, image.depth, image.levelCount, image.sampleCount, image.arrayCount);
}

size_t ImageRowPitch(ImageFormat fmt, uint32_t width, uint32_t sampleCount)
{
    return ImageByteCount(ImageType_1D, fmt, width, 1, 1, 1, sampleCount, 1);
}

size_t ImageRowPitch(const ImageDesc& image)
{
    return ImageByteCount(ImageType_1D, image.format, image.width, 1, 1, 1, image.sampleCount, 1);
}

size_t ImageDepthPitch(ImageFormat fmt, uint32_t width, uint32_t height, uint32_t sampleCount, uint32_t rowPitchAlignment, uint32_t dataPlacementAlignment)
{
    return ImageByteCount(ImageType_2D, fmt, width, height, 1, 1, sampleCount, 1, rowPitchAlignment, dataPlacementAlignment);
}

size_t ImageDepthPitch(const ImageDesc& image)
{
    return ImageByteCount(ImageType_2D, image.format, image.width, image.height, 1, 1, image.sampleCount, 1);
}

bool ImageHasAlpha(uint32_t width, uint32_t height, uint32_t depth, const uint8_t* pixels)
{
    for (uint32_t y = 0; y < height * depth; ++y)
    {
        uint32_t x = 0;
#if QRE_HAS_SSE || QRE_HAS_NEON
        for (; x < AlignDown(width, 4); x += 4)
        {
#    if QRE_HAS_SSE
            __m128i pix = _mm_loadu_si128(reinterpret_cast<const __m128i*>(pixels + x * 4));
            __m128i alpha = _mm_srli_epi32(pix, 24);
            __m128i cmp = _mm_cmpeq_epi32(alpha, _mm_set1_epi32(255));
            if (_mm_movemask_ps(_mm_castsi128_ps(cmp)) != 0xf)
            {
                return true;
            }
#    elif QRE_HAS_NEON
            uint32x4_t pix = vld1q_u32(reinterpret_cast<const uint32_t*>(pixels + x * 4));
            uint32x4_t alpha = vshrq_n_u32(pix, 24);
            if (vminvq_u32(alpha) != 255)
            {
                return true;
            }
#    endif
        }
#endif //QRE_HAS_SSE || QRE_HAS_NEON

        for (; x < width; ++x)
        {
            if (pixels[x * 4 + 3] < 255)
            {
                return true;
            }
        }
        pixels += width * 4;
    }

    return false;
}

// Map the file into memory and delegate to ImageLoadFromMemory.
uint8_t* ImageLoad(ImageDesc* descOut, const char* fn, const unsigned int numChannels)
{
    QRE_ASSERT(descOut != nullptr);
    QRE_ASSERT(fn != nullptr);

    size_t fileSize = 0;
    void* fileData = OsFileMap(fn, &fileSize);
    if (fileData == nullptr)
    {
        return nullptr;
    }

    uint8_t* texels = ImageLoadFromMemory(descOut, fileData, fileSize, numChannels);

    OsFileUnmap(fileData);
    return texels;
}

// Detect the image format from the file magic number and dispatch to the appropriate loader.
// DDS, EXR, and PNG are handled natively; all other formats fall through to stb_image.
uint8_t* ImageLoadFromMemory(ImageDesc* descOut, const void* data, size_t dataSize, const unsigned int numChannels)
{
    QRE_ASSERT(descOut != nullptr);
    QRE_ASSERT(data != nullptr);

    if (dataSize > 4 && *static_cast<const uint32_t*>(data) == DDS_MAGIC && numChannels == 4)
    {
        return loadDdsFromMemory(descOut, data, dataSize);
    }
    else if (dataSize > 4 && *static_cast<const uint32_t*>(data) == EXR_MAGIC && numChannels == 4)
    {
        return loadExrFromMemory(descOut, data, dataSize);
    }
    else if (dataSize > 4 && *static_cast<const uint32_t*>(data) == PNG_MAGIC && numChannels == 4)
    {
        return loadPngFromMemory(descOut, data, dataSize);
    }

    // Not a format we handle natively. Try stb_image.

    if (dataSize > INT_MAX)
    {
        // stbi can't load images >=2G
        return nullptr;
    }

    int width, height, componentsInFile;
    stbi_uc* texelsOut;

    if (stbi_is_hdr_from_memory(static_cast<const stbi_uc*>(data), int(dataSize)))
    {
        texelsOut = reinterpret_cast<stbi_uc*>(stbi_loadf_from_memory(static_cast<const stbi_uc*>(data), int(dataSize), &width, &height, &componentsInFile, numChannels));
        if (!texelsOut)
        {
            return nullptr;
        }

        switch (numChannels)
        {
        case 1:
            descOut->format = ImageFormat_R32Float;
            break;
        case 2:
            descOut->format = ImageFormat_Rg32Float;
            break;
        case 4:
            descOut->format = ImageFormat_Rgba32Float;
            break;
        default:
            descOut->format = ImageFormat_count;
        }
    }
    else
    {

        texelsOut = stbi_load_from_memory(static_cast<const stbi_uc*>(data), int(dataSize), &width, &height, &componentsInFile, numChannels);
        if (!texelsOut)
        {
            return nullptr;
        }

        if (stbi_is_16_bit_from_memory(static_cast<const stbi_uc*>(data), int(dataSize)))
        {
            switch (numChannels)
            {
            case 1:
                descOut->format = ImageFormat_R16Unorm;
                break;
            case 2:
                descOut->format = ImageFormat_Rg16Unorm;
                break;
            case 4:
                descOut->format = ImageFormat_Rgba16Unorm;
                break;
            default:
                descOut->format = ImageFormat_count;
            }
        }
        else
        {
            switch (numChannels)
            {
            case 1:
                descOut->format = ImageFormat_R8Unorm;
                break;
            case 2:
                descOut->format = ImageFormat_Rg8Unorm;
                break;
            case 3:
                descOut->format = ImageFormat_Rgb8Unorm;
                break;
            case 4:
                descOut->format = ImageFormat_Rgba8Unorm;
                break;
            default:
                descOut->format = ImageFormat_count;
            }
        }
    }

    descOut->type = ImageType_2D;
    descOut->width = width;
    descOut->height = height;
    descOut->depth = 1;
    descOut->levelCount = 1;
    descOut->sampleCount = 1;
    descOut->arrayCount = 1;
    return texelsOut;
}

void ImageFree(void* texels)
{
    // All image loaders, including stbi_load, allocate with malloc
    free(texels);
}

bool ImageStore(const ImageDesc& desc, const void* pixels, const char* fileBaseName, const char** extOpt, size_t rowPitch)
{
    QRE_ASSERT(pixels != nullptr);
    QRE_ASSERT(fileBaseName != nullptr);
    QRE_IMAGE_ASSERT_VALID_DIMS(desc.type, desc.width, desc.height, desc.depth, desc.arrayCount, desc.sampleCount, desc.levelCount);
    QRE_ASSERT_MSG(desc.depth == 1, "3D images not yet supported.");
    QRE_ASSERT_MSG(desc.levelCount == 1 && desc.arrayCount == 1 && desc.sampleCount == 1, "Mipmapped, array, and multisample images not yet supported.");

    const ImageFormatInfo& formatInfo = g_imageInfo[desc.format];
    char fn[1024];
    PrintfSafe(fn, "%.*s", int(OsPathGetExtension(fileBaseName) - fileBaseName), fileBaseName);
    const char* ext = "";
    bool success = false;
    uint8_t* tmpPixels = nullptr;

    switch (desc.format)
    {
    case ImageFormat_Rg16Float:
    {
        // Pad to rgba16Float and fallthrough
        rowPitch *= 2;
        tmpPixels = static_cast<uint8_t*>(malloc(rowPitch * desc.height));
        uint16_t* outPixels = reinterpret_cast<uint16_t*>(tmpPixels);
        const uint16_t* inputPixels = static_cast<const uint16_t*>(pixels);
        QRE_ASSERT(outPixels != nullptr);
        pixels = outPixels;
        size_t w = rowPitch / (4 * sizeof(uint16_t));
        for (size_t i = 0; i < desc.height * w; ++i)
        {
            outPixels[4 * i + 0] = inputPixels[2 * i + 0];
            outPixels[4 * i + 1] = inputPixels[2 * i + 1];
            outPixels[4 * i + 2] = 0;
            outPixels[4 * i + 3] = 0;
        }
    }
        [[fallthrough]];
    case ImageFormat_Rgba16Float:
        ext = ".exr";
        StrCatSafe(fn, ext);
        success = exrStoreToFile(desc, pixels, fn, rowPitch);
        break;

    case ImageFormat_Bgra8Unorm:
    case ImageFormat_Bgra8Srgb:
    {
        size_t byteCount = ImageByteCount(desc);
        tmpPixels = static_cast<uint8_t*>(malloc(byteCount));
        QRE_ASSERT(tmpPixels != nullptr);

        swizzleBr(tmpPixels, static_cast<const uint8_t*>(pixels), rowPitch, desc.width, desc.height);
        pixels = tmpPixels;
        rowPitch = ImageRowPitch(desc);
    }
        [[fallthrough]];

    case ImageFormat_R8Unorm:
    case ImageFormat_Rg8Unorm:
    case ImageFormat_Rgb8Unorm:
    case ImageFormat_Rgba8Unorm:
    case ImageFormat_Rgba8Srgb:
        ext = ".png";
        StrCatSafe(fn, ext);
        success = stbi_write_png(fn, int(desc.width), int(desc.height), formatInfo.colorChannels + formatInfo.alphaChannels, pixels, int(rowPitch)) != 0;
        break;

    case ImageFormat_D32Float:
        ext = ".hdr";
        StrCatSafe(fn, ext);
        success = stbi_write_hdr(fn, int(desc.width), int(desc.height), formatInfo.depthChannels, static_cast<const float*>(pixels)) != 0;
        break;
    case ImageFormat_R32Float:
    case ImageFormat_Rg32Float:
    case ImageFormat_Rgba32Float:
        QRE_ASSERT_MSG(rowPitch == 0 || rowPitch == ImageRowPitch(desc), "Non-minimal row pitch not yet supported for HDR formats.");

        ext = ".hdr";
        StrCatSafe(fn, ext);
        success = stbi_write_hdr(fn, int(desc.width), int(desc.height), formatInfo.colorChannels + formatInfo.alphaChannels, static_cast<const float*>(pixels)) != 0;
        break;

    default:
        QRE_ERROR_MSG("Image format %s not yet supported.", g_imageInfo[desc.format].formatString);
    }

    if (extOpt != nullptr)
    {
        *extOpt = ext;
    }

    free(tmpPixels);
    return success;
}

bool ImageStoreRawEXR(const ImageDesc& desc, const void* pixels, const char* fileBaseName, size_t rowPitch)
{
    QRE_ASSERT(pixels != nullptr);
    QRE_ASSERT(fileBaseName != nullptr);
    QRE_IMAGE_ASSERT_VALID_DIMS(desc.type, desc.width, desc.height, desc.depth, desc.arrayCount, desc.sampleCount, desc.levelCount);
    QRE_ASSERT_MSG(desc.depth == 1, "3D images not yet supported.");
    QRE_ASSERT_MSG(desc.levelCount == 1 && desc.arrayCount == 1 && desc.sampleCount == 1, "Mipmapped, array, and multisample images not yet supported.");

    // Build filename with .exr extension
    char fn[1024];
    PrintfSafe(fn, "%.*s.exr", int(OsPathGetExtension(fileBaseName) - fileBaseName), fileBaseName);

    // Call the raw EXR writer
    return exrStoreRawToFile(desc, pixels, fn, rowPitch);
}

} //namespace qre
