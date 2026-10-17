//
//  image.h
//  qre
//
//  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
//  SPDX-License-Identifier: BSD-3-Clause-Clear
//

#ifndef QRE_IMAGE_H
#define QRE_IMAGE_H

#include <qre/math/vecmath.h>
#include <iterator>

#define QRE_IMAGE_ASSERT_VALID_DIMS(type, width, height, depth, arrayCount, sampleCount, levelCount)                                                                               \
    do                                                                                                                                                                             \
    {                                                                                                                                                                              \
        QRE_ASSERT_MSG(width >= 1 && height >= 1 && depth >= 1 && arrayCount >= 1 && levelCount >= 1, "Invalid image dimensions.");                                                \
        QRE_ASSERT_MSG((type != qre::ImageType_1D && type != qre::ImageType_1DArray) || (depth == 1 && height == 1), "Invalid 1D image dimensions.");                              \
        QRE_ASSERT_MSG((type != qre::ImageType_2D && type != qre::ImageType_2DArray) || depth == 1, "Invalid 2D image dimensions.");                                               \
        QRE_ASSERT_MSG((type != qre::ImageType_Cube && type != qre::ImageType_CubeArray) || (width == height && depth == 1), "Invalid Cubemap image dimensions.");                 \
        QRE_ASSERT_MSG(sampleCount >= 1 && ((type != qre::ImageType_2DMS && type != qre::ImageType_2DMSArray) || sampleCount == 1), "Invalid image sample count.");                \
    }                                                                                                                                                                              \
    while (0)

namespace qre
{

/**
 * @brief Identifies the high-level dimensionality and array layout of an image.
 */
enum ImageType
{
    ImageType_1D,
    ImageType_1DArray,
    ImageType_2D,
    ImageType_2DArray,
    ImageType_Cube,
    ImageType_CubeArray,
    ImageType_2DMS,
    ImageType_2DMSArray,
    ImageType_3D,
    ImageType_count
};

static constexpr const char* g_imageTypeStrings[] = {
    "1D Texture", "1D Texture Array", "2D Texture", "2D Texture Array", "Cube Texture", "Cube Texture Array", "2D Multisample Texture", "2D Multisample Texture Array", "3D Texture"
};
static_assert(std::size(g_imageTypeStrings) == ImageType_count, "Mismatch in  g_imageTypeStrings array size.");

/**
 * @brief Identifies the pixel or block-compressed format used by an image.
 */
enum ImageFormat
{
    ImageFormat_Unknown,
    ImageFormat_R8Unorm,
    ImageFormat_R8Uint,
    ImageFormat_R16Unorm,
    ImageFormat_R16Uint,
    ImageFormat_R16Float,
    ImageFormat_R32Uint,
    ImageFormat_R32Float,
    ImageFormat_Rg8Unorm,
    ImageFormat_Rg8Uint,
    ImageFormat_Rg16Unorm,
    ImageFormat_Rg16Uint,
    ImageFormat_Rg16Float,
    ImageFormat_Rg32Uint,
    ImageFormat_Rg32Float,
    ImageFormat_Rgb8Unorm,
    ImageFormat_Rgba8Unorm,
    ImageFormat_Rgba8Uint,
    ImageFormat_Rgba8Srgb,
    ImageFormat_Rgba16Unorm,
    ImageFormat_Rgba16Uint,
    ImageFormat_Rgba16Float,
    ImageFormat_Rgba32Uint,
    ImageFormat_Rgba32Float,
    ImageFormat_Bgra8Unorm,
    ImageFormat_Bgra8Srgb,
    ImageFormat_Rgb9E5Float,
    ImageFormat_Rgb10A2Unorm,
    ImageFormat_Rg11B10Float,
    ImageFormat_Bc1Unorm,
    ImageFormat_Bc1Srgb,
    ImageFormat_Bc1aUnorm,
    ImageFormat_Bc1aSrgb,
    ImageFormat_Bc2Unorm,
    ImageFormat_Bc2Srgb,
    ImageFormat_Bc3Unorm,
    ImageFormat_Bc3Srgb,
    ImageFormat_Bc4Unorm,
    ImageFormat_Bc5Unorm,
    ImageFormat_Bc5Snorm,
    ImageFormat_Bc6Ufloat,
    ImageFormat_Bc6Sfloat,
    ImageFormat_Bc7Unorm,
    ImageFormat_Bc7Srgb,
    ImageFormat_Etc2Rgb8Unorm,
    ImageFormat_Etc2Rgb8Srgb,
    ImageFormat_Etc2Rgba8Unorm,
    ImageFormat_Etc2Rgba8Srgb,
    ImageFormat_EacR11Unorm,
    ImageFormat_EacRg11Unorm,
    ImageFormat_Astc4x4Unorm,
    ImageFormat_Astc4x4Srgb,
    ImageFormat_Astc5x4Unorm,
    ImageFormat_Astc5x4Srgb,
    ImageFormat_Astc5x5Unorm,
    ImageFormat_Astc5x5Srgb,
    ImageFormat_Astc6x5Unorm,
    ImageFormat_Astc6x5Srgb,
    ImageFormat_Astc6x6Unorm,
    ImageFormat_Astc6x6Srgb,
    ImageFormat_Astc8x5Unorm,
    ImageFormat_Astc8x5Srgb,
    ImageFormat_Astc8x6Unorm,
    ImageFormat_Astc8x6Srgb,
    ImageFormat_Astc8x8Unorm,
    ImageFormat_Astc8x8Srgb,
    ImageFormat_Astc10x5Unorm,
    ImageFormat_Astc10x5Srgb,
    ImageFormat_Astc10x6Unorm,
    ImageFormat_Astc10x6Srgb,
    ImageFormat_Astc10x8Unorm,
    ImageFormat_Astc10x8Srgb,
    ImageFormat_Astc10x10Unorm,
    ImageFormat_Astc10x10Srgb,
    ImageFormat_Astc12x10Unorm,
    ImageFormat_Astc12x10Srgb,
    ImageFormat_Astc12x12Unorm,
    ImageFormat_Astc12x12Srgb,
    ImageFormat_D16Unorm,
    ImageFormat_D24UnormS8Uint,
    ImageFormat_D32Float,
    ImageFormat_D32FloatS8Uint,

    ImageFormat_count,

    ImageFormat_Dxt1Unorm = ImageFormat_Bc1Unorm,
    ImageFormat_Dxt3Unorm = ImageFormat_Bc2Unorm,
    ImageFormat_Dxt5Unorm = ImageFormat_Bc3Unorm,
    ImageFormat_Dxt1Srgb = ImageFormat_Bc1Srgb,
    ImageFormat_Dxt3Srgb = ImageFormat_Bc2Srgb,
    ImageFormat_Dxt5Srgb = ImageFormat_Bc3Srgb,
};

/**
 * @brief Describes the dimensions, type, format, and array/sample layout of an image.
 */
struct ImageDesc
{
    ImageType type;       ///< Image dimensionality and array layout.
    ImageFormat format;   ///< Pixel or block-compressed format.
    uint32_t width;       ///< Base level width in texels. Must be >= 1.
    uint32_t height;      ///< Base level height in texels. Must be >= 1.
    uint32_t depth;       ///< Base level depth in texels. Must be >= 1.
    uint32_t levelCount;  ///< Number of mip levels. Must be >= 1.
    uint32_t sampleCount; ///< Number of samples per texel. Must be >= 1.
    uint32_t arrayCount;  ///< Number of array elements. For cube arrays, specifies cubes, not faces. Must be >= 1.
};

/**
 * @brief Describes storage characteristics for a single image format.
 */
struct ImageFormatInfo
{
    uint8_t blockW;              ///< Block width in texels.
    uint8_t blockH;              ///< Block height in texels.
    uint8_t blockSize;           ///< Block size in bytes.
    uint8_t colorChannels   : 2; ///< Number of color channels. Range: [0, 3].
    uint8_t alphaChannels   : 1; ///< Number of alpha channels. Range: [0, 1].
    uint8_t depthChannels   : 1; ///< Number of depth channels. Range: [0, 1].
    uint8_t stencilChannels : 1; ///< Number of stencil channels. Range: [0, 1].
    const char* formatString;    ///< Display name for the format.
};

constexpr ImageFormatInfo g_imageInfo[ImageFormat_count] = {
    { 0, 0, 0, 0, 0, 0, 0, "Unknown" },           //ImageFormat_Unknown,
    { 1, 1, 1, 1, 0, 0, 0, "R8Unorm" },           //ImageFormat_R8Unorm,
    { 1, 1, 1, 1, 0, 0, 0, "R8Uint" },            //ImageFormat_R8Uint,
    { 1, 1, 2, 1, 0, 0, 0, "R16Unorm" },          //ImageFormat_R16Unorm,
    { 1, 1, 2, 1, 0, 0, 0, "R16Uint" },           //ImageFormat_R16Uint,
    { 1, 1, 2, 1, 0, 0, 0, "R16Float" },          //ImageFormat_R16Float,
    { 1, 1, 4, 1, 0, 0, 0, "R32Uint" },           //ImageFormat_R32Uint,
    { 1, 1, 4, 1, 0, 0, 0, "R32Float" },          //ImageFormat_R32Float,
    { 1, 1, 2, 2, 0, 0, 0, "Rg8Unorm" },          //ImageFormat_Rg8Unorm,
    { 1, 1, 2, 2, 0, 0, 0, "Rg8Uint" },           //ImageFormat_Rg8Uint,
    { 1, 1, 4, 2, 0, 0, 0, "Rg16Unorm" },         //ImageFormat_Rg16Unorm,
    { 1, 1, 4, 2, 0, 0, 0, "Rg16Uint" },          //ImageFormat_Rg16Uint,
    { 1, 1, 4, 2, 0, 0, 0, "Rg16Float" },         //ImageFormat_Rg16Float,
    { 1, 1, 8, 2, 0, 0, 0, "Rg32Uint" },          //ImageFormat_Rg32Uint,
    { 1, 1, 8, 2, 0, 0, 0, "Rg32Float" },         //ImageFormat_Rg32Float,
    { 1, 1, 3, 3, 0, 0, 0, "Rgb8Unorm" },         //ImageFormat_Rgb8Unorm,
    { 1, 1, 4, 3, 1, 0, 0, "Rgba8Unorm" },        //ImageFormat_Rgba8Unorm,
    { 1, 1, 4, 3, 1, 0, 0, "Rgba8Uint " },        //ImageFormat_Rgba8Uint,
    { 1, 1, 4, 3, 1, 0, 0, "Rgba8Srgb" },         //ImageFormat_Rgba8Srgb,
    { 1, 1, 8, 3, 1, 0, 0, "Rgba16Unorm" },       //ImageFormat_Rgba16Unorm,
    { 1, 1, 8, 3, 1, 0, 0, "Rgba16Uint" },        //ImageFormat_Rgba16Uint,
    { 1, 1, 8, 3, 1, 0, 0, "Rgba16Float" },       //ImageFormat_Rgba16Float,
    { 1, 1, 16, 3, 1, 0, 0, "Rgba32Uint" },       //ImageFormat_Rgba32Uint,
    { 1, 1, 16, 3, 1, 0, 0, "Rgba32Float" },      //ImageFormat_Rgba32Float,
    { 1, 1, 4, 3, 1, 0, 0, "Bgra8Unorm" },        //ImageFormat_Bgra8Unorm,
    { 1, 1, 4, 3, 1, 0, 0, "Bgra8Srgb" },         //ImageFormat_Bgra8Srgb,
    { 1, 1, 4, 3, 1, 0, 0, "Rgb9E5Float" },       //ImageFormat_Rgb9E5Float,
    { 1, 1, 4, 3, 1, 0, 0, "Rgb10A2Unorm" },      //ImageFormat_Rgb10A2Unorm,
    { 1, 1, 4, 3, 0, 0, 0, "Rg11B10Float" },      //ImageFormat_Rg11B10Float,
    { 4, 4, 8, 3, 0, 0, 0, "Bc1Unorm" },          //ImageFormat_Bc1Unorm,
    { 4, 4, 8, 3, 0, 0, 0, "Bc1Srgb" },           //ImageFormat_Bc1Srgb,
    { 4, 4, 8, 3, 1, 0, 0, "Bc1aUnorm" },         //ImageFormat_Bc1aUnorm,
    { 4, 4, 8, 3, 1, 0, 0, "Bc1aSrgb" },          //ImageFormat_Bc1aSrgb,
    { 4, 4, 16, 3, 1, 0, 0, "Bc2Unorm" },         //ImageFormat_Bc2Unorm,
    { 4, 4, 16, 3, 1, 0, 0, "Bc2Srgb" },          //ImageFormat_Bc2Srgb,
    { 4, 4, 16, 3, 1, 0, 0, "Bc3Unorm" },         //ImageFormat_Bc3Unorm,
    { 4, 4, 16, 3, 1, 0, 0, "Bc3Srgb" },          //ImageFormat_Bc3Srgb,
    { 4, 4, 8, 1, 0, 0, 0, "Bc4Unorm" },          //ImageFormat_Bc4Unorm,
    { 4, 4, 16, 2, 0, 0, 0, "Bc5Unorm" },         //ImageFormat_Bc5Unorm,
    { 4, 4, 16, 2, 0, 0, 0, "Bc5Snorm" },         //ImageFormat_Bc5Snorm,
    { 4, 4, 16, 3, 0, 0, 0, "Bc6Ufloat" },        //ImageFormat_Bc6Ufloat,
    { 4, 4, 16, 3, 0, 0, 0, "Bc6Sfloat" },        //ImageFormat_Bc6Sfloat,
    { 4, 4, 16, 3, 1, 0, 0, "Bc7Unorm" },         //ImageFormat_Bc7Unorm,
    { 4, 4, 16, 3, 1, 0, 0, "Bc7Srgb" },          //ImageFormat_Bc7Srgb,
    { 4, 4, 8, 3, 0, 0, 0, "Etc2Rgb8Unorm" },     //ImageFormat_Etc2Rgb8Unorm,
    { 4, 4, 8, 3, 0, 0, 0, "Etc2Rgb8Srgb" },      //ImageFormat_Etc2Rgb8Srgb,
    { 4, 4, 16, 3, 1, 0, 0, "Etc2Rgba8Unorm" },   //ImageFormat_Etc2Rgba8Unorm,
    { 4, 4, 16, 3, 1, 0, 0, "Etc2Rgba8Srgb" },    //ImageFormat_Etc2Rgba8Srgb,
    { 4, 4, 8, 1, 0, 0, 0, "EacR11Unorm" },       //ImageFormat_EacR11Unorm,
    { 4, 4, 16, 2, 0, 0, 0, "EacRg11Unorm" },     //ImageFormat_EacRg11Unorm,
    { 4, 4, 16, 3, 1, 0, 0, "Astc4x4Unorm" },     //ImageFormat_Astc4x4Unorm,
    { 4, 4, 16, 3, 1, 0, 0, "Astc4x4Srgb" },      //ImageFormat_Astc4x4Srgb,
    { 5, 4, 16, 3, 1, 0, 0, "Astc5x4Unorm" },     //ImageFormat_Astc5x4Unorm,
    { 5, 4, 16, 3, 1, 0, 0, "Astc5x4Srgb" },      //ImageFormat_Astc5x4Srgb,
    { 5, 5, 16, 3, 1, 0, 0, "Astc5x5Unorm" },     //ImageFormat_Astc5x5Unorm,
    { 5, 5, 16, 3, 1, 0, 0, "Astc5x5Srgb" },      //ImageFormat_Astc5x5Srgb,
    { 6, 5, 16, 3, 1, 0, 0, "Astc6x5Unorm" },     //ImageFormat_Astc6x5Unorm,
    { 6, 5, 16, 3, 1, 0, 0, "Astc6x5Srgb" },      //ImageFormat_Astc6x5Srgb,
    { 6, 6, 16, 3, 1, 0, 0, "Astc6x6Unorm" },     //ImageFormat_Astc6x6Unorm,
    { 6, 6, 16, 3, 1, 0, 0, "Astc6x6Srgb" },      //ImageFormat_Astc6x6Srgb,
    { 8, 5, 16, 3, 1, 0, 0, "Astc8x5Unorm" },     //ImageFormat_Astc8x5Unorm,
    { 8, 5, 16, 3, 1, 0, 0, "Astc8x5Srgb" },      //ImageFormat_Astc8x5Srgb,
    { 8, 6, 16, 3, 1, 0, 0, "Astc8x6Unorm" },     //ImageFormat_Astc8x6Unorm,
    { 8, 6, 16, 3, 1, 0, 0, "Astc8x6Srgb" },      //ImageFormat_Astc8x6Srgb,
    { 8, 8, 16, 3, 1, 0, 0, "Astc8x8Unorm" },     //ImageFormat_Astc8x8Unorm,
    { 8, 8, 16, 3, 1, 0, 0, "Astc8x8Srgb" },      //ImageFormat_Astc8x8Srgb,
    { 10, 5, 16, 3, 1, 0, 0, "Astc10x5Unorm" },   //ImageFormat_Astc10x5Unorm,
    { 10, 5, 16, 3, 1, 0, 0, "Astc10x5Srgb" },    //ImageFormat_Astc10x5Srgb,
    { 10, 6, 16, 3, 1, 0, 0, "Astc10x6Unorm" },   //ImageFormat_Astc10x6Unorm,
    { 10, 6, 16, 3, 1, 0, 0, "Astc10x6Srgb" },    //ImageFormat_Astc10x6Srgb,
    { 10, 8, 16, 3, 1, 0, 0, "Astc10x8Unorm" },   //ImageFormat_Astc10x8Unorm,
    { 10, 8, 16, 3, 1, 0, 0, "Astc10x8Srgb" },    //ImageFormat_Astc10x8Srgb,
    { 10, 10, 16, 3, 1, 0, 0, "Astc10x10Unorm" }, //ImageFormat_Astc10x10Unorm,
    { 10, 10, 16, 3, 1, 0, 0, "Astc10x10Srgb" },  //ImageFormat_Astc10x10Srgb,
    { 12, 10, 16, 3, 1, 0, 0, "Astc12x10Unorm" }, //ImageFormat_Astc12x10Unorm,
    { 12, 10, 16, 3, 1, 0, 0, "Astc12x10Srgb" },  //ImageFormat_Astc12x10Srgb,
    { 12, 12, 16, 3, 1, 0, 0, "Astc12x12Unorm" }, //ImageFormat_Astc12x12Unorm,
    { 12, 12, 16, 3, 1, 0, 0, "Astc12x12Srgb" },  //ImageFormat_Astc12x12Srgb,
    { 1, 1, 2, 0, 0, 1, 0, "D16Unorm" },          //ImageFormat_D16Unorm,
    { 1, 1, 4, 0, 0, 1, 1, "D24UnormS8Uint" },    //ImageFormat_D24UnormS8Uint,
    { 1, 1, 4, 0, 0, 1, 0, "D32Float" },          //ImageFormat_D32Float,
    { 1, 1, 8, 0, 0, 1, 1, "D32FloatS8Uint" },    //ImageFormat_D32FloatS8Uint,
};
static_assert(std::size(g_imageInfo) == ImageFormat_count, "Mismatch in s_blockInfo size");

/**
 * @brief Converts a linear color value to an sRGB 8-bit value.
 */
[[nodiscard]] uint8_t ImageLinearToSrgb(float lin);

/**
 * @brief Converts an sRGB 8-bit value to a linear float.
 */
[[nodiscard]] float ImageSrgbToLinear(uint8_t srgb);

/**
 * @brief Converts linear RGB to CIE XYZ.
 */
[[nodiscard]] qre::math::Vec3f ImageRgbToXyz(const qre::math::Vec3f& rgb);

/**
 * @brief Converts CIE XYZ to linear RGB.
 */
[[nodiscard]] qre::math::Vec3f ImageXyzToRgb(const qre::math::Vec3f& xyz);

/**
 * @brief Returns the number of mip levels in a complete mip chain.
 *
 * @param width  Base level width in texels. Must be >= 1.
 * @param height Base level height in texels. Must be >= 1.
 * @param depth  Base level depth in texels. Must be >= 1.
 * @return Total number of mip levels.
 *
 * @pre `width >= 1`
 * @pre `height >= 1`
 * @pre `depth >= 1`
 */
[[nodiscard]] uint32_t ImageLevelCount(uint32_t width, uint32_t height, uint32_t depth);

/**
 * @brief Returns the number of bytes required to store an image resource.
 *
 * @param type                  Image resource type.
 * @param fmt                   Image format.
 * @param width                 Base level width in texels. Must be >= 1.
 * @param height                Base level height in texels. Must be >= 1.
 * @param depth                 Base level depth in texels. Must be >= 1.
 * @param levelCount            Number of mip levels. Must be >= 1.
 * @param sampleCount           Number of samples per texel. Must be >= 1.
 * @param arrayCount            Number of array elements. Must be >= 1.
 * @param rowPitchAlignment     Row pitch alignment in bytes. A value of 1 means no extra alignment.
 * @param dataPlacementAlignment Alignment between resource subregions.
 * @return Total number of bytes required to store the image.
 *
 * @pre `width >= 1`
 * @pre `height >= 1`
 * @pre `depth >= 1`
 * @pre `levelCount >= 1`
 * @pre `sampleCount >= 1`
 * @pre `arrayCount >= 1`
 */
[[nodiscard]] size_t ImageByteCount(ImageType type,
                                    ImageFormat fmt,
                                    uint32_t width,
                                    uint32_t height,
                                    uint32_t depth,
                                    uint32_t levelCount,
                                    uint32_t sampleCount,
                                    uint32_t arrayCount,
                                    uint32_t rowPitchAlignment = 1,
                                    uint32_t dataPlacementAlignment = 1);
[[nodiscard]] size_t ImageByteCount(const ImageDesc& image);

/**
 * @brief Returns the minimum row pitch for an image in the given format.
 */
[[nodiscard]] size_t ImageRowPitch(ImageFormat fmt, uint32_t width, uint32_t sampleCount = 1);
[[nodiscard]] size_t ImageRowPitch(const ImageDesc& image);

/**
 * @brief Returns the depth pitch for an image in the given format.
 *
 * @param fmt                  Image format.
 * @param width                Base level width in texels. Must be >= 1.
 * @param height               Base level height in texels. Must be >= 1.
 * @param sampleCount          Number of samples per texel. Must be >= 1.
 * @param rowPitchAlignment    Row pitch alignment in bytes. A value of 1 means no extra alignment.
 * @param dataPlacementAlignment Alignment between resource subregions.
 * @return Depth pitch in bytes.
 */
[[nodiscard]] size_t ImageDepthPitch(ImageFormat fmt,
                                     uint32_t width,
                                     uint32_t height,
                                     uint32_t sampleCount = 1,
                                     uint32_t rowPitchAlignment = 1,
                                     uint32_t dataPlacementAlignment = 1);
[[nodiscard]] size_t ImageDepthPitch(const ImageDesc& image);

/**
 * @brief Returns true if any pixel in the given RGBA8 image has non-opaque alpha.
 *
 * @param width   Image width in texels.
 * @param height  Image height in texels.
 * @param depth   Image depth in texels.
 * @param pixels  Pointer to tightly packed RGBA8 texels.
 * @return True if any pixel has alpha less than 255.
 *
 * @pre `pixels != nullptr`
 */
[[nodiscard]] bool ImageHasAlpha(uint32_t width, uint32_t height, uint32_t depth, const uint8_t* pixels);

/**
 * @brief Loads an image from disk and returns decompressed texels.
 *
 * @param descOut Output descriptor populated with the loaded image metadata.
 * @param fn Path to the file to load.
 * @param numChannels Desired number of output channels.
 * @return Pointer to heap-allocated texels on success.
 *
 * @retval nullptr Returned on failure.
 */
uint8_t* ImageLoad(ImageDesc* descOut, const char* fn, const unsigned int numChannels = 4);

/**
 * @brief Loads an image from memory and returns decompressed texels.
 *
 * @param descOut Output descriptor populated with the loaded image metadata.
 * @param data Input buffer containing encoded image data.
 * @param dataSize Size of the input buffer in bytes.
 * @param numChannels Desired number of output channels.
 * @return Pointer to heap-allocated texels on success.
 *
 * @retval nullptr Returned on failure.
 */
uint8_t* ImageLoadFromMemory(ImageDesc* descOut, const void* data, size_t dataSize, const unsigned int numChannels = 4);

/**
 * @brief Frees memory allocated by ImageLoad or ImageLoadFromMemory.
 *
 * @param texels Pointer previously returned by an image load function.
 */
void ImageFree(void* texels);

/**
 * @brief Stores an image to disk using a format chosen from the output file name.
 *
 * The extension, if any, of fileBaseName will be replaced with the appropriate
 * extension based on the image format.
 *
 * @param desc         Image description.
 * @param pixels       Source texel data.
 * @param fileBaseName File name without the format-specific extension.
 * @param extOpt       Optional output pointer that receives the chosen file extension.
 * @param rowPitch     Row pitch in bytes. A value of 0 indicates tightly packed rows.
 * @return True on success.
 */
bool ImageStore(const ImageDesc& desc, const void* pixels, const char* fileBaseName, const char** extOpt = nullptr, size_t rowPitch = 0);

/**
 * @brief Stores an image to EXR format without color conversion.
 *
 * Supports AIFF texture formats:
 * R8Uint, R8Unorm, R32Uint, R32Float, Rg16Uint, Rg16Float, Rg32Float, Rgba8Unorm, Rgba16Float.
 *
 * @param desc       Image description.
 * @param pixels     Source texel data.
 * @param fileBaseName File name without extension. The extension ".exr" will be appended.
 * @param rowPitch    Row pitch in bytes. A value of 0 indicates tightly packed rows.
 * @return True on success, or false if the format is unsupported or writing fails.
 */
bool ImageStoreRawEXR(const ImageDesc& desc, const void* pixels, const char* fileBaseName, size_t rowPitch = 0);

} //namespace qre

#endif //QRE_IMAGE_H
