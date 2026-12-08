/* Copyright (c) V-Nova International Limited 2026. All rights reserved.
 * This software is licensed under the BSD-3-Clause-Clear License by V-Nova Limited.
 * No patent licenses are granted under this license. For enquiries about patent licenses,
 * please contact legal@v-nova.com.
 * The LCEVCdec software is a stand-alone project and is NOT A CONTRIBUTION to any other project.
 * If the software is incorporated into another project, THE TERMS OF THE BSD-3-CLAUSE-CLEAR LICENSE
 * AND THE ADDITIONAL LICENSING INFORMATION CONTAINED IN THIS FILE MUST BE MAINTAINED, AND THE
 * SOFTWARE DOES NOT AND MUST NOT ADOPT THE LICENSE OF THE INCORPORATING PROJECT. However, the
 * software may be incorporated into a project under a compatible license provided the requirements
 * of the BSD-3-Clause-Clear license are respected, and V-Nova Limited remains
 * licensor of the software ONLY UNDER the BSD-3-Clause-Clear license (not the compatible license).
 * ANY ONWARD DISTRIBUTION, WHETHER STAND-ALONE OR AS PART OF ANY OTHER PROJECT, REMAINS SUBJECT TO
 * THE EXCLUSION OF PATENT LICENSES PROVISION OF THE BSD-3-CLAUSE-CLEAR LICENSE. */

#include "buffer_vulkan_vma.h"
#include "test_utility.h"

#include <LCEVC/pipeline_vulkan/types_vulkan.h>

#include <algorithm>
#include <memory>
#include <random>
#include <vector>

using namespace lcevc_dec::pipeline;
using namespace lcevc_dec::pipeline_vulkan;

namespace {

// Use an image-backed output picture on platforms without Android hardware buffers.
struct StorageImage : BufferVulkanVma
{
    explicit StorageImage(PipelineVulkan& pipeline)
        : BufferVulkanVma(pipeline.backend(), 0, BufferUsageOut, BufferVulkanBinding::Storage)
        , backend(pipeline.backend())
        , picture(pipeline)
    {}

    uint32_t size() const override { return imageBytes; }
    VkImage getVkImage() const override { return image; }
    VkImageView getVkImageView(uint32_t = 0) const override { return view; }
    uint32_t imageBytes{};
    BackendVulkan& backend;
    PictureVulkan picture;
    VkImage image{};
    VkDeviceMemory memory{};
    VkImageView view{};

    bool init(uint32_t width, uint32_t height, VkFormat format)
    {
        imageBytes = width * height * sizeof(uint32_t);
        VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = format;
        info.extent = {width, height, 1};
        info.mipLevels = info.arrayLayers = 1;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.tiling = VK_IMAGE_TILING_OPTIMAL;
        info.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        const VkDevice device = backend.getDevice();
        if (vkCreateImage(device, &info, nullptr, &image) != VK_SUCCESS) {
            return false;
        }
        VkMemoryRequirements requirements{};
        vkGetImageMemoryRequirements(device, image, &requirements);
        VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        allocation.allocationSize = requirements.size;
        if (!backend.findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                    allocation.memoryTypeIndex) ||
            vkAllocateMemory(device, &allocation, nullptr, &memory) != VK_SUCCESS ||
            vkBindImageMemory(device, image, memory, 0) != VK_SUCCESS) {
            return false;
        }
        VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        viewInfo.image = image;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = info.format;
        viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        if (vkCreateImageView(device, &viewInfo, nullptr, &view) != VK_SUCCESS) {
            return false;
        }
        const auto outputFormat =
            format == VK_FORMAT_R8G8B8A8_UNORM ? LdpColorFormatRGBA_8 : LdpColorFormatRGBA_10_2_LE;
        LdpPictureDesc desc{};
        ldpDefaultPictureDesc(&desc, outputFormat, width, height);
        picture.setExternalBuffer(this);
        return picture.setDesc(desc);
    }

    ~StorageImage()
    {
        const VkDevice device = backend.getDevice();
        vkDestroyImageView(device, view, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, memory, nullptr);
    }
};

} // namespace

TEST(PipelineVulkanFrame, FusedRgbaEligibility)
{
    PipelineBuilderVulkan builder(ldcMemoryAllocatorMalloc());
    auto owner = builder.finish(nullptr);
    if (!owner) {
        GTEST_SKIP() << "Vulkan is unavailable";
    }
    auto& pipeline = *static_cast<PipelineVulkan*>(owner.get());
    StorageImage image{pipeline};
    ASSERT_TRUE(image.init(128, 128, VK_FORMAT_R8G8B8A8_UNORM));

    PictureVulkan base{pipeline};
    LdpPictureDesc desc{};
    ldpDefaultPictureDesc(&desc, LdpColorFormatI420_8, 64, 64);
    ASSERT_TRUE(base.setDescAndBind(desc, BufferUsageIn));
    auto* temporal =
        vulkan_test_util::allocateTestPictureAndBuffer(&pipeline, LdpColorFormatI420_16_LE, 128, 128);
    ASSERT_TRUE(temporal && temporal->buffer);

    LdeGlobalConfig global{};
    global.chroma = CT420;
    global.width = 128;
    global.height = 128;
    global.numPlanes = 1;
    global.temporalEnabled = true;
    global.scalingModes[LOQ1] = Scale0D;
    global.scalingModes[LOQ0] = Scale2D;
    FrameVulkan frame(ldcMemoryAllocatorMalloc(), ldcMemoryAllocatorMalloc(), 0);
    frame.globalConfig = &global;
    frame.basePicture = &base;
    frame.baseBitdepth = 8;
    frame.outputPicture = &image.picture;

    std::array<uint32_t, LOQEnhancedCount> commandBufferSizes{};
    const auto canFuse = [&](bool highlightResiduals = false) {
        return frame.canFuseYuvUpscaleToRgba(commandBufferSizes, frame.needsTemporalAdd(temporal),
                                             highlightResiduals);
    };
    EXPECT_TRUE(canFuse()); // History is invalid.
    commandBufferSizes[LOQ0] = 16;
    EXPECT_TRUE(canFuse()); // New commands can populate history.
    EXPECT_FALSE(canFuse(true));
    commandBufferSizes[LOQ1] = 16;
    EXPECT_FALSE(canFuse());
    commandBufferSizes[LOQ1] = 0;
    global.temporalEnabled = false;
    EXPECT_FALSE(canFuse()); // Direct LOQ0 apply.
    global.temporalEnabled = true;
    global.numPlanes = 3;
    EXPECT_FALSE(canFuse());
    global.numPlanes = 1;

    commandBufferSizes[LOQ0] = 0;
    frame.temporalBufferValid = true;
    EXPECT_TRUE(canFuse()); // Retained history without new commands.
    global.numPlanes = 3;
    EXPECT_FALSE(canFuse());
    global.numPlanes = 1;
    frame.config.temporalRefresh = true;
    EXPECT_TRUE(canFuse()); // The refresh has yet to clear storage.
    temporal->temporalBufferState = TemporalBufferState::Empty;
    EXPECT_TRUE(canFuse());

    commandBufferSizes[LOQ0] = 16;
    EXPECT_TRUE(canFuse());
    base.margins.right = 4;
    EXPECT_FALSE(canFuse());
    base.margins.right = 0;
    global.scalingModes[LOQ0] = Scale1D;
    EXPECT_FALSE(canFuse());
    global.scalingModes[LOQ0] = Scale2D;
    frame.baseBitdepth = 12;
    EXPECT_FALSE(canFuse());

    pipeline.freePicture(temporal);
    base.unbindBuffer();
}

struct FusedRgbaCase
{
    const char* name;
    uint32_t width;
    uint32_t height;
    uint8_t inputBits;
    uint8_t outputBits;
    bool predictedAverage;
    LdpMatrixCoefficients matrix = LdpMatrixCoefficientsBT709;
    LdpColorRange range = LdpColorRangeLimited;
    bool temporalLuma = false;
};

class FusedRgbaComparison : public testing::TestWithParam<FusedRgbaCase>
{};

TEST_P(FusedRgbaComparison, MatchesSeparatePasses)
{
    const auto& params = GetParam();
    const uint32_t width = params.width, height = params.height;
    const uint32_t outputWidth = width * 2, outputHeight = height * 2;
    const auto inputFormat = params.inputBits == 8 ? LdpColorFormatI420_8 : LdpColorFormatI420_10_LE;
    const auto imageFormat =
        params.outputBits == 8 ? VK_FORMAT_R8G8B8A8_UNORM : VK_FORMAT_A2B10G10R10_UNORM_PACK32;
    PipelineBuilderVulkan builder(ldcMemoryAllocatorMalloc());
    auto owner = builder.finish(nullptr);
    if (!owner) {
        GTEST_SKIP() << "Vulkan is unavailable";
    }
    auto* pipeline = static_cast<PipelineVulkan*>(owner.get());
    auto& backend = pipeline->backend();
    auto& compute = backend.compute();
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(backend.getPhysicalDevice(), imageFormat, &properties);
    if (!(properties.optimalTilingFeatures & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT)) {
        GTEST_SKIP() << "Requested storage image format is unavailable";
    }

    auto* src = vulkan_test_util::allocateTestPictureAndBuffer(pipeline, inputFormat, width, height);
    auto* base = vulkan_test_util::allocateTestPictureAndBuffer(pipeline, LdpColorFormatI420_16_LE,
                                                                width, height);
    auto* upscaled = vulkan_test_util::allocateTestPictureAndBuffer(pipeline, LdpColorFormatI420_16_LE,
                                                                    outputWidth, outputHeight);
    ASSERT_TRUE(src && base && upscaled);
    // Fill the aligned layout, including padding, with four 8-bit or two 10-bit samples per word.
    ASSERT_EQ(src->layout.size % sizeof(uint32_t), 0u);
    std::mt19937 random(2026);
    const uint32_t sampleMask = params.inputBits == 8 ? 0xffffffffu : 0x03ff03ffu;
    std::vector<uint32_t> input(src->layout.size / sizeof(uint32_t));
    std::generate(input.begin(), input.end(), [&] { return random() & sampleMask; });
    static_cast<BufferVulkan*>(src->buffer)->copyIn(0, input.data(), src->layout.size);

    PictureVulkan* temporal = nullptr;
    if (params.temporalLuma) {
        temporal = vulkan_test_util::allocateTestPictureAndBuffer(pipeline, LdpColorFormatI420_16_LE,
                                                                  outputWidth, outputHeight);
        ASSERT_TRUE(temporal && temporal->buffer);
        std::vector<uint16_t> residuals(temporal->layout.size / sizeof(uint16_t));
        std::generate(residuals.begin(), residuals.end(),
                      [&] { return static_cast<uint16_t>(random()); });
        static_cast<BufferVulkan*>(temporal->buffer)->copyIn(0, residuals.data(), temporal->layout.size);
    }

    StorageImage oldImage{*pipeline}, newImage{*pipeline};
    ASSERT_TRUE(oldImage.init(outputWidth, outputHeight, imageFormat));
    ASSERT_TRUE(newImage.init(outputWidth, outputHeight, imageFormat));
    const uint32_t imageBytes = oldImage.size();
    BufferVulkanVma readback(backend, imageBytes * 2, BufferUsageOut, BufferVulkanBinding::Storage);

    auto* context = compute.acquireFrameContext(nullptr);
    ASSERT_NE(context, nullptr);
    auto cleanup = [&compute](VulkanFrameContext* ptr) {
        ptr->abort();
        compute.releaseFrameContext(ptr);
    };
    std::unique_ptr<VulkanFrameContext, decltype(cleanup)> guard(context, cleanup);
    ASSERT_TRUE(compute.beginCompute(context));
    const VkCommandBuffer cmd = context->getCommandBuffer();
    // Old path: input conversion, separate Y/U/V upscales, then RGBA conversion.
    VulkanConvertInArgs convert{src, base, params.inputBits, CT420, context};
    ASSERT_TRUE(compute.prepareConvertIn(&convert));
    for (uint8_t plane = 0; plane < 3; ++plane)
        ASSERT_TRUE(compute.convertIn(&convert, plane));
    context->insertComputeBarrier("compare_after_convert_in");
    LdeKernel kernel{{1752, 14672, 4049, 585}, 4, false};
    VulkanUpscaleArgs upscale{base,  upscaled, base, LOQ0, Scale2D, params.predictedAverage,
                              CT420, context};
    ASSERT_TRUE(compute.prepareUpscale(&upscale));
    for (uint8_t plane = 0; plane < 3; ++plane)
        ASSERT_TRUE(compute.upscale(&kernel, &upscale, plane));
    context->insertComputeBarrier("compare_after_upscale");

    VulkanConvertOutArgs oldPath{};
    oldPath.src = upscaled;
    oldPath.dst = &oldImage.picture;
    oldPath.bitDepth = params.inputBits;
    oldPath.chroma = CT420;
    oldPath.matrixCoefficients = params.matrix;
    oldPath.colorRange = params.range;
    oldPath.context = context;
    oldPath.temporal = temporal;
    oldPath.addTemporal = params.temporalLuma;
    oldPath.numEnhancedPlanes = 1;
    ASSERT_TRUE(backend.convertOut(&oldPath));

    // New path: the same unsigned base, kernel and colour metadata via the production API.
    VulkanUpscaleToRgbaArgs newPath{
        src,     &newImage.picture, params.inputBits, params.predictedAverage,
        context, params.matrix,     params.range};
    newPath.temporalLuma = temporal;
    ASSERT_TRUE(backend.upscaleToRgba(&kernel, &newPath));

    VkBufferImageCopy copy{};
    copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.imageExtent = {outputWidth, outputHeight, 1};
    for (const auto* image : {&oldImage, &newImage}) {
        BufferVulkan::imageLayoutTransition(
            cmd, image->image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
        vkCmdCopyImageToBuffer(cmd, image->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                               readback.getVkBuffer(), 1, &copy);
        copy.bufferOffset += imageBytes;
    }
    VkMemoryBarrier host{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    host.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    host.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1,
                         &host, 0, nullptr, 0, nullptr);
    ASSERT_TRUE(compute.endCompute(context));
    guard.release();
    pipeline->addCompletionContext(context);
    pipeline->waitCompletionContextIdle();

    std::vector<uint32_t> pixels(imageBytes * 2 / sizeof(uint32_t));
    readback.copyOut(pixels.data(), 0, imageBytes * 2);
    const uint32_t pixelCount = imageBytes / sizeof(uint32_t);
    for (uint32_t i = 0; i < pixelCount; ++i) {
        ASSERT_EQ(pixels[i], pixels[pixelCount + i])
            << "pixel (" << i % outputWidth << ", " << i / outputWidth << ")";
    }
    pipeline->freePicture(src);
    pipeline->freePicture(base);
    pipeline->freePicture(upscaled);
    if (temporal) {
        pipeline->freePicture(temporal);
    }
}

// Exercise all eight shader variants across small, aligned and partial workgroups.
constexpr FusedRgbaCase kFusedRgbaCases[] = {
    {"From8To8", 4, 4, 8, 8, false},
    {"From8To8PA", 66, 34, 8, 8, true, LdpMatrixCoefficientsBT601_NTSC, LdpColorRangeFull},
    {"From8To10", 64, 32, 8, 10, false},
    {"From8To10PA", 66, 34, 8, 10, true},
    {"From10To8", 66, 34, 10, 8, false},
    {"From10To8PA", 64, 32, 10, 8, true},
    {"From10To10", 66, 34, 10, 10, false, LdpMatrixCoefficientsBT601_NTSC, LdpColorRangeFull},
    {"From10To10PA", 1920, 1080, 10, 10, true},
    {"TemporalY8To8", 66, 34, 8, 8, false, LdpMatrixCoefficientsBT709, LdpColorRangeLimited, true},
    {"TemporalY8To10PA", 66, 34, 8, 10, true, LdpMatrixCoefficientsBT709, LdpColorRangeLimited, true},
    {"TemporalY10To8", 66, 34, 10, 8, false, LdpMatrixCoefficientsBT601_NTSC, LdpColorRangeFull, true},
    {"TemporalY10To10PA", 1920, 1080, 10, 10, true, LdpMatrixCoefficientsBT709, LdpColorRangeLimited, true},
};

INSTANTIATE_TEST_SUITE_P(WorkgroupShapes, FusedRgbaComparison, testing::ValuesIn(kFusedRgbaCases),
                         [](const testing::TestParamInfo<FusedRgbaCase>& info) {
                             return info.param.name;
                         });
