/* Copyright (c) V-Nova International Limited 2025-2026. All rights reserved.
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

#include "temporal_buffer_cpu.h"

#include <LCEVC/common/acceleration.h>
#include <LCEVC/common/diagnostics.h>
#include <LCEVC/pipeline/frame_base.h>
#include <LCEVC/pipeline/pipeline.h>
#include <LCEVC/pipeline/pipeline_base.h>
#include <LCEVC/pipeline/types.h>
#include <LCEVC/pipeline_cpu/create_pipeline.h>
//
#include <gtest/gtest.h>
//
#include <algorithm>
#include <cstring>
#include <memory>

using namespace lcevc_dec::pipeline;

TEST(PipelineCPU, Create)
{
    auto pipelineBuilder =
        CREATE_PIPELINE_CPU_BUILDER_NAME(ldcDiagnosticsStateGet(), (void*)ldcAccelerationGet());
    ASSERT_TRUE(pipelineBuilder);

    auto pipeline = pipelineBuilder->finish(EventSink::nullSink());
    ASSERT_TRUE(pipeline);
}

class PipelineCPUFixture : public testing::Test
{
public:
    PipelineCPUFixture() noexcept {}

    std::unique_ptr<Pipeline> mPipeline;

    void SetUp() override
    {
        auto pipelineBuilder =
            CREATE_PIPELINE_CPU_BUILDER_NAME(ldcDiagnosticsStateGet(), (void*)ldcAccelerationGet());
        ASSERT_TRUE(pipelineBuilder);

        mPipeline = pipelineBuilder->finish(EventSink::nullSink());
        ASSERT_TRUE(mPipeline);
    }

    void TearDown() override { mPipeline.reset(); }
};

TEST_F(PipelineCPUFixture, AllocatePicturesManaged)
{
    const LdpPictureDesc pictureDesc{1920, 1080, LdpColorFormatI420_8};

    LdpPicture* picture = nullptr;
    ASSERT_EQ(LdcReturnCodeSuccess, mPipeline->allocPicture(pictureDesc, picture));
    ASSERT_TRUE(picture);
}

TEST_F(PipelineCPUFixture, LumaDirectUpscaleWithoutTemporal)
{
    auto* pipeline = static_cast<PipelineBase*>(mPipeline.get());
    FrameBase* frame = pipeline->allocateFrame(0);
    ASSERT_NE(frame, nullptr);
    LdeGlobalConfig global{};
    global.initialized = true;
    global.numPlanes = 3;
    global.baseDepth = Depth10;
    global.enhancedDepth = Depth10;
    global.scalingModes[LOQ0] = Scale2D;
    global.scalingModes[LOQ1] = Scale0D;
    frame->globalConfig = &global;
    frame->config.frameConfigSet = true;

    EXPECT_TRUE(pipeline->directUpscaleEligible(*frame, 0));

    global.temporalEnabled = true;
    frame->config.temporalRefresh = true;
    EXPECT_TRUE(pipeline->directUpscaleEligible(*frame, 0));

    frame->config.temporalRefresh = false;
    frame->config.entropyEnabled = true;
    frame->config.loqEnabled[LOQ0] = true;
    EXPECT_FALSE(pipeline->directUpscaleEligible(*frame, 0));
    pipeline->freeFrame(frame);
}

TEST_F(PipelineCPUFixture, FullFlushClearsTemporalBuffersAfterTasksFinish)
{
    auto* pipeline = static_cast<PipelineBase*>(mPipeline.get());
    LdeGlobalConfig global{};
    global.width = 16;
    global.height = 16;
    global.chroma = CT420;
    global.numPlanes = RCMaxPlanes;
    global.temporalEnabled = true;

    FrameBase* oldFrame = pipeline->allocateFrame(10);
    ASSERT_NE(oldFrame, nullptr);
    oldFrame->globalConfig = &global;
    oldFrame->config.temporalRefresh = true;
    ASSERT_TRUE(oldFrame->initialize(pipeline->configuration(), pipeline->taskPool(),
                                     pipeline->ditherGlobal()));
    oldFrame->setState(FrameStateProcessing);
    for (uint32_t plane = 0; plane < RCMaxPlanes; ++plane) {
        oldFrame->needsTemporalBuffer(kInvalidTimestamp, plane);
        ASSERT_NE(pipeline->findTemporalBuffer(oldFrame, plane), nullptr);
    }

    // Flushing unblocks this task. Its writes and buffer handoff must finish
    // before flush clears the buffers, otherwise old residuals could reappear.
    struct TaskData
    {
        FrameBase* frame;
        bool* completed;
    };
    bool completed = false;
    const TaskData data{oldFrame, &completed};
    const LdcTaskDependency output = oldFrame->depOutputPicture();
    oldFrame->taskAddSink(
        &output, 1,
        [](LdcTask* task, const LdcTaskPart*) -> void* {
            const auto& taskData = VNTaskData(task, TaskData);
            for (uint32_t plane = 0; plane < RCMaxPlanes; ++plane) {
                auto* buffer = static_cast<lcevc_dec::pipeline_cpu::TemporalBufferCPU*>(
                    taskData.frame->detachTemporalBuffer(plane));
                memset(buffer->planeDesc.firstSample, 0x55,
                       buffer->planeDesc.rowByteStride * buffer->desc.height);
                buffer->temporalBufferEmpty = false;
            }
            *taskData.completed = true;
            return nullptr;
        },
        &data, sizeof(data), "WriteOldTemporal");

    // Establish the send limit so a full flush includes the old frame.
    ASSERT_EQ(pipeline->sendDecoderEnhancementData(11, nullptr, 0), LdcReturnCodeSuccess);
    ASSERT_EQ(pipeline->flush(kInvalidTimestamp), LdcReturnCodeSuccess);
    EXPECT_TRUE(completed);
    for (uint32_t plane = 0; plane < RCMaxPlanes; ++plane) {
        auto* buffer =
            static_cast<lcevc_dec::pipeline_cpu::TemporalBufferCPU*>(pipeline->getTemporalBuffer(plane));
        const auto* begin = buffer->planeDesc.firstSample;
        EXPECT_TRUE(std::all_of(begin, begin + buffer->planeDesc.rowByteStride * buffer->desc.height,
                                [](uint8_t value) { return value == 0; }));
        EXPECT_TRUE(buffer->temporalBufferEmpty);
        EXPECT_EQ(buffer->desc.timestamp, kInvalidTimestamp);
        EXPECT_EQ(buffer->frame, nullptr);
    }
    pipeline->freeFrame(oldFrame);

    // The first non-IDR frame after flush can attach the cleared history using
    // the normal initial timestamp, without forcing bitstream refresh flags.
    FrameBase* next = pipeline->allocateFrame(20);
    ASSERT_NE(next, nullptr);
    next->globalConfig = &global;
    next->config.nalType = NTNonIDR;
    ASSERT_TRUE(ldcTaskGroupInitialize(next->taskGroup(), pipeline->taskPool(), 16, 20));
    for (uint32_t plane = 0; plane < RCMaxPlanes; ++plane) {
        next->needsTemporalBuffer(kInvalidTimestamp, plane);
        ASSERT_NE(pipeline->findTemporalBuffer(next, plane), nullptr);
        ASSERT_NE(next->detachTemporalBuffer(plane), nullptr);
    }
    EXPECT_FALSE(next->config.temporalRefresh);
    pipeline->freeFrame(next);

    // Empty and repeated full flushes are also valid.
    ASSERT_EQ(pipeline->flush(kInvalidTimestamp), LdcReturnCodeSuccess);
    ASSERT_EQ(pipeline->flush(kInvalidTimestamp), LdcReturnCodeSuccess);
}

TEST_F(PipelineCPUFixture, PartialFlushAndSkipPreserveTemporalHistory)
{
    auto* pipeline = static_cast<PipelineBase*>(mPipeline.get());
    auto* buffer =
        static_cast<lcevc_dec::pipeline_cpu::TemporalBufferCPU*>(pipeline->getTemporalBuffer(0));
    TemporalBufferDesc desc{};
    desc.timestamp = 5;
    desc.width = desc.height = 16;
    desc.clear = true;
    buffer->update(desc);
    buffer->planeDesc.firstSample[0] = 0x55;
    buffer->temporalBufferEmpty = false;
    ASSERT_EQ(pipeline->skip(kInvalidTimestamp), LdcReturnCodeSuccess);
    ASSERT_EQ(pipeline->flush(10), LdcReturnCodeSuccess);
    EXPECT_EQ(buffer->planeDesc.firstSample[0], 0x55);
    EXPECT_FALSE(buffer->temporalBufferEmpty);
    EXPECT_EQ(buffer->desc.timestamp, 5);
}
