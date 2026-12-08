/* Copyright (c) V-Nova International Limited 2023-2026. All rights reserved.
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

#include "bin_writer.h"
#include "hash.h"

#include <CLI/CLI.hpp> // NOLINT(misc-include-cleaner)
#include <fmt/core.h>
#include <fmt/ostream.h>
#include <LCEVC/api_utility/chrono.h>
#include <LCEVC/build_config.h>
#include <LCEVC/common/constants.h>
#include <LCEVC/common/diagnostics.h>
#include <LCEVC/lcevc_dec.h>
#include <LCEVC/utility/base_decoder.h>
#include <LCEVC/utility/check.h>
#include <LCEVC/utility/configure.h>
#if VN_SDK_FEATURE(TRACING_SYSTEM_SINK)
#include <LCEVC/utility/perfetto_sdk.h>
#endif
#include <LCEVC/utility/picture_functions.h>
#include <LCEVC/utility/raw_writer.h>
#include <LCEVC/utility/timestamp.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <thread>

using namespace lcevc_dec::utility;

struct Config
{
    // Inputs
    std::string inputFile;
    std::string inputFileFormat;
    std::string inputLcevcFile;
    std::string inputBaseFile;
    LCEVC_ColorFormat inputColorFormat{LCEVC_ColorFormat_Unknown};
    bool baseExternal{false};
    bool hardwareBase{false};
    bool readBinLinearly = false;
    bool simulatePadding{false};
    double inputFps{0}; // Zero leaves input admission unpaced
    // Outputs
    std::string outputRawFile;
    std::string outputBaseRawFile;
    std::string outputBinFile;
    std::string outputHashFile;
    std::string outputOplFile;
    std::string hashType;
    LCEVC_ColorFormat outputColorFormat{LCEVC_ColorFormat_Unknown};
    uint32_t outputFrameLimit{0};
    bool outputExternal{false};
    bool outputExternalPlanes{false};
    uint32_t pendingLimit{0};
    // Decoding config. Avoiding adding direct command-line interface for configs that are already
    // available via the JSON.
    std::string configurationJson;
    bool verbose{false};
    bool render{false};
    int64_t repeat{1};
};

struct Stats
{
    uint32_t inputEnhancedCount{0};
    uint32_t outputFrameCount{0};
    MilliSecondF64 latencyTotal{0};
    std::map<uint64_t, TimePoint> frameStartMap;
    std::vector<TimePoint> frameEndTimes;
};

struct OutputPicData
{
    OutputPicData(const LCEVC_DecoderHandle decoder, const LCEVC_ColorFormat colorFormat,
                  const bool outputExternal)
    {
        // Output picture starts with 2x2 as a safe small size. If the output picture is managed,
        // then the decoder will set the right size and format. If the output picture is external,
        // then we simply overwrite this with a valid desc by peeking later.
        LCEVC_DefaultPictureDesc(&desc, colorFormat, 2, 2);
        if (outputExternal) {
            valid = true;
            return;
        }

        VN_LCEVC_CHECK(LCEVC_AllocPicture(decoder, &desc, &handle));
        valid = true;
    }
    // Create an initial output picture, starting with 2x2 as a safe small size. If the output
    // picture is managed, then the decoder will set the right size and format. If the output
    // picture is external, then we simply overwrite this with a valid desc by peeking later.
    LCEVC_PictureHandle handle{};
    LCEVC_PictureBufferDesc bufferDesc = {};
    LCEVC_PictureDesc desc{};
    std::unique_ptr<uint8_t[]> extBuffer = nullptr;
    // Planes-only external output: one allocation per plane, described without a buffer.
    std::unique_ptr<uint8_t[]> extPlanes[PictureLayout::kMaxNumPlanes];
    LCEVC_PicturePlaneDesc planeDescs[PictureLayout::kMaxNumPlanes] = {};
    std::vector<uint64_t> pendingTimestamps;
    bool valid = false;
};

namespace { // anonymous

// Check if an LCEVC handle is null
template <typename H>
inline bool isNull(H handle)
{
    return handle.hdl == 0;
}

int setupConfig(int argc, char** argv, Config& cfgOut)
{
    CLI::App app{"LCEVCdec Test Harness"};
    // Input
    app.add_option("-i,--input", cfgOut.inputFile, "Input file");
    app.add_option("--input-file-format", cfgOut.inputFileFormat,
                   "Override AVInputFormat (e.g. h264, hevc), if using a non-raw stream");
    app.add_option("-l,--lcevc", cfgOut.inputLcevcFile, "Input LCEVC file, BIN");
    app.add_option("-b,--base", cfgOut.inputBaseFile, "Input base file, RAW");
    app.add_option("--input-color-format", cfgOut.inputColorFormat, "Override input color format");
    app.add_flag("--base-external", cfgOut.baseExternal,
                 "Use externally allocated memory for base pictures.");
    app.add_flag("--hardware-base",
                 cfgOut.hardwareBase, "Use hardware decoding for base pictures (MediaCodec on Android, VideoToolbox on macOS, or QSV on Intel Linux/Windows).");
    app.add_flag("--read-bin-linearly",
                 cfgOut.readBinLinearly, "Use this to measure LCEVC Decode performance. If true, then .bin+.yuv streams are decoded in presentation order (rather than decode order, as with encapsulated files)");
    app.add_flag("--simulate-padding", cfgOut.simulatePadding,
                 "Pad input stride rounded to the next power of 2 of the surface width");
    app.add_option("--input-fps", cfgOut.inputFps,
                   "Pace new base frames at this rate (0 disables pacing; default: 0)");
    // Output
    app.add_option("-o,--output", cfgOut.outputRawFile, "Output file, RAW");
    app.add_option("--output-base", cfgOut.outputBaseRawFile, "Output base file, RAW");
    app.add_option("--output-bin", cfgOut.outputBinFile, "Output enhancement file, BIN");
    app.add_option("-x,--output-hash", cfgOut.outputHashFile, "Output json hash file");
    app.add_option("--output-opl", cfgOut.outputOplFile,
                   "Output hashes per frame, per plane as CSV (Conformance OPL format)");
    app.add_option("--output-color-format", cfgOut.outputColorFormat,
                   "Output color format. Not currently implemented by decoder.");
    app.add_option("--output-limit", cfgOut.outputFrameLimit, "Output frame limit");
    app.add_flag("--output-external", cfgOut.outputExternal,
                 "Use externally allocated memory for output pictures via buffers");
    app.add_flag("--output-external-planes", cfgOut.outputExternalPlanes,
                 "Use externally allocated memory for output pictures via plane arrays");
    app.add_option("-t,--hash-type", cfgOut.hashType, "Type of hash to use: xxhash or md5")->default_val("xxhash");
    // Decoding config
    app.add_option("-c,--configuration", cfgOut.configurationJson,
                   "JSON configuration (Inline json, or json filename)");
    app.add_flag("-v,--verbose", cfgOut.verbose, "Enable verbose logging");
    app.add_flag("-r,--render", cfgOut.render, "Render output");
    app.add_option("--repeat", cfgOut.repeat, "Repeat count for decoding task, use -1 to repeat forever");
    app.add_option("--pending-limit", cfgOut.pendingLimit, "Maximum number of frames to keep pending.");

    try {
        app.parse(argc, argv);
    } catch (const CLI::ParseError& e) {
        return app.exit(e);
    }

    // Validate
    if (cfgOut.repeat < -1 || cfgOut.repeat > std::numeric_limits<uint32_t>::max()) {
        fmt::print("repeat must be -1 or a non-negative 32-bit count\n");
        return EXIT_FAILURE;
    }
    if (!std::isfinite(cfgOut.inputFps) || cfgOut.inputFps < 0) {
        fmt::print("input-fps must be finite and non-negative\n");
        return EXIT_FAILURE;
    }
    if (cfgOut.simulatePadding && !cfgOut.baseExternal && !cfgOut.outputExternalPlanes) {
        fmt::print("base-external or output-external-planes must be enabled when using "
                   "simulate-padding\n");
        return EXIT_FAILURE;
    }
    if (cfgOut.outputExternalPlanes) {
        cfgOut.outputExternal = true;
    }

    return EXIT_SUCCESS;
}

static std::unique_ptr<BaseDecoder> createBaseDecoder(const Config& cfg)
{
    if (!cfg.inputFile.empty()) {
        std::unique_ptr<BaseDecoder> baseDecoderLibAV =
            createBaseDecoderLibAV(cfg.inputFile, cfg.inputFileFormat, cfg.inputColorFormat,
                                   cfg.verbose, true, cfg.hardwareBase);
        if (!baseDecoderLibAV) {
            fmt::print("Could not open input {}\n", cfg.inputFile);
        }
        return baseDecoderLibAV;
    }

    if (!cfg.inputLcevcFile.empty() && !cfg.inputBaseFile.empty()) {
        std::unique_ptr<BaseDecoder> baseDecoderBin;
        if (cfg.readBinLinearly) {
            baseDecoderBin = createBaseDecoderBinLinear(cfg.inputBaseFile, cfg.inputLcevcFile);
        } else {
            baseDecoderBin = createBaseDecoderBinNonLinear(cfg.inputBaseFile, cfg.inputLcevcFile);
        }
        if (!baseDecoderBin) {
            fmt::print("Could not open input.\nBase: {}\nLCEVC: {}\n", cfg.inputBaseFile, cfg.inputLcevcFile);
        }
        return baseDecoderBin;
    }

    fmt::print("No input specified\n");
    return nullptr;
}

static int createAndInitDecoder(const std::string_view configurationJson, bool verbose, bool render,
                                LCEVC_DecoderHandle& decoderOut)
{
    VN_LCEVC_CHECK(LCEVC_CreateDecoder(&decoderOut, LCEVC_AccelContextHandle{}));

    // Default to stdout for logs
    LCEVC_ConfigureDecoderBool(decoderOut, "log_stdout", true);

    // Configure LCEVC_Decoder from JSON
    if (!configurationJson.empty() &&
        (configureDecoderFromJson(decoderOut, configurationJson) != LCEVC_Success)) {
        fmt::print("JSON configuration error - invalid parameter name or type in JSON\n");
        return EXIT_FAILURE;
    }

    if (verbose) {
        // Simple command line option for verbose logging
        VN_LCEVC_CHECK(LCEVC_ConfigureDecoderInt(decoderOut, "log_level", LCEVC_LogTrace));
    }

    // Setup backend for rendering (override JSON if present)
    LCEVC_ConfigureDecoderBool(decoderOut, "will_render", render);

    VN_LCEVC_CHECK(LCEVC_InitializeDecoder(decoderOut));
    return EXIT_SUCCESS;
}

// Wrap the current external output storage in a new picture handle
static void allocExternalOutputPic(LCEVC_DecoderHandle decoder, OutputPicData& output, const Config& cfg)
{
    if (cfg.outputExternalPlanes) {
        VN_LCEVC_CHECK(LCEVC_AllocPictureExternal(decoder, &output.desc, nullptr, output.planeDescs,
                                                  &output.handle));
    } else {
        VN_LCEVC_CHECK(LCEVC_AllocPictureExternal(decoder, &output.desc, &output.bufferDesc,
                                                  nullptr, &output.handle));
    }
}

// (Re)allocate external output storage for the current output picture description
static void resizeExternalOutputStorage(OutputPicData& output, const Config& cfg)
{
    if (!cfg.outputExternalPlanes) {
        const PictureLayout layout(output.desc);
        output.bufferDesc.byteSize = layout.size();
        output.extBuffer = std::make_unique<uint8_t[]>(output.bufferDesc.byteSize);
        output.bufferDesc.data = output.extBuffer.get();
        return;
    }

    uint32_t rowStrides[PictureLayout::kMaxNumPlanes] = {0};
    if (cfg.simulatePadding) {
        VN_UTILITY_CHECK(PictureLayout::getPaddedStrides(output.desc, rowStrides));
    } else {
        const PictureLayout defaultLayout(output.desc);
        for (uint32_t plane = 0; plane < defaultLayout.planes(); ++plane) {
            rowStrides[plane] = defaultLayout.rowStride(plane);
        }
    }
    const PictureLayout layout(output.desc, rowStrides);
    for (uint32_t plane = 0; plane < PictureLayout::kMaxNumPlanes; ++plane) {
        output.extPlanes[plane].reset();
        output.planeDescs[plane] = {};
    }
    for (uint32_t plane = 0; plane < layout.planes(); ++plane) {
        const size_t planeSize = static_cast<size_t>(layout.rowStride(plane)) * layout.planeHeight(plane);
        output.extPlanes[plane] = std::make_unique<uint8_t[]>(planeSize);
        output.planeDescs[plane].firstSample = output.extPlanes[plane].get();
        output.planeDescs[plane].rowByteStride = layout.rowStride(plane);
    }
}

static void updateExternalOutputPic(LCEVC_DecoderHandle decoder, OutputPicData& output, const Config& cfg)
{
    // Resize output based on enhancement info
    uint32_t newWidth = 0;
    uint32_t newHeight = 0;
    for (size_t i = 0; i < output.pendingTimestamps.size(); i++) {
        LCEVC_ReturnCode peekRet =
            LCEVC_PeekDecoder(decoder, output.pendingTimestamps[i], &newWidth, &newHeight);
        if (peekRet == LCEVC_Again) {
            continue;
        } else if (peekRet == LCEVC_Success) {
            if (newWidth != output.desc.width || newHeight != output.desc.height) {
                output.desc.width = newWidth;
                output.desc.height = newHeight;
                resizeExternalOutputStorage(output, cfg);
                allocExternalOutputPic(decoder, output, cfg);
            }
            output.pendingTimestamps.erase(output.pendingTimestamps.begin() + i);
            break;
        }
    }
}

// Given a name - add a 'part number' to it
//
// - Strip and count trailing zeros from name (and remember this count as 'minimum width')
// Append a zero padded decimal number to stripped name using the above width
//
static std::string makePartName(const std::string_view name, uint32_t part)
{
    uint32_t width = 0;
    auto end = name.end();
    for (; end != name.begin() && end[-1] == '0'; end--) {
        width++;
    }

    return fmt::format("{}{:0{}}", std::string(name.begin(), end), part, width);
}

static bool receiveDecodedPicture(LCEVC_DecoderHandle decoder, Stats& stats, Hashes& hashes,
                                  std::unique_ptr<RawWriter>& outputRaw, const std::string_view outputRawFile,
                                  uint32_t& part, const Config& cfg, OutputPicData& outputPic)
{
    if (cfg.outputExternal) {
        updateExternalOutputPic(decoder, outputPic, cfg);
    }
    // Has decoder produced a picture?
    LCEVC_PictureHandle decodedPicture;
    LCEVC_DecodeInformation decodeInformation;
    if (!VN_LCEVC_AGAIN(LCEVC_ReceiveDecoderPicture(decoder, &decodedPicture, &decodeInformation))) {
        return false;
    }

    LCEVC_PictureDesc desc{};
    VN_LCEVC_CHECK(LCEVC_GetPictureDesc(decoder, decodedPicture, &desc));

    const TimePoint end = getTimePoint();
    stats.frameEndTimes.push_back(end);
    stats.latencyTotal += (end - stats.frameStartMap[decodeInformation.timestamp]);
    fmt::print("Frame {}: {:#08x} {}x{}\n", stats.outputFrameCount, decodeInformation.timestamp,
               desc.width, desc.height);

    if (cfg.render) {
        LCEVC_RenderSendInformation info{};
        LCEVC_RenderSendPicture(decoder, decodeInformation.timestamp, decodedPicture, &info, 0);
    } else if (!outputRawFile.empty()) {
        if (outputRaw && outputRaw->layout().format() != LCEVC_ColorFormat_Unknown &&
            !outputRaw->layout().isSame(PictureLayout(desc))) {
            // Change of picture layout - close current output, and bump 'part' in file name
            outputRaw.reset();
            part++;
            const std::string partName(makePartName(outputRawFile, part));
            outputRaw = createRawWriter(PictureLayout(desc).makeRawFilename(partName));
        }

        if (!outputRaw) {
            const std::string rawName = PictureLayout(desc).makeRawFilename(outputRawFile);
            outputRaw = createRawWriter(rawName);
            if (!outputRaw) {
                fmt::print("Could not open output raw {}\n", rawName);
            }
        }

        if (outputRaw) {
            VN_UTILITY_CHECK_MSG(outputRaw->write(decoder, decodedPicture),
                                 "Cannot write raw output image, likely a picture format issue");
        }
    }

    hashes.updateHigh(decoder, decodedPicture);
    hashes.updateOpl(decoder, decodedPicture, stats.outputFrameCount, desc.width, desc.height);

    VN_LCEVC_CHECK(LCEVC_FreePicture(decoder, decodedPicture));
    stats.outputFrameCount++;

    return true;
}

bool sendEnhancement(const LCEVC_DecoderHandle decoder, BaseDecoder& baseDecoder, const Config& cfg,
                     BinWriter* outputBin, Stats& stats, OutputPicData& outputPic, uint64_t& timestamp)
{
    // Fetch encoded enhancement data from base decoder
    BaseDecoder::Data enhancementData;
    baseDecoder.getEnhancement(enhancementData);
    uint64_t enhancementTimestamp =
        getUniqueTimestamp(enhancementData.discontinuityCount, enhancementData.pts);

    // Try to send enhancement data into decoder.
    const TimePoint preSendTime = getTimePoint();
    if (VN_LCEVC_AGAIN(LCEVC_SendDecoderEnhancementData(decoder, enhancementTimestamp,
                                                        enhancementData.ptr, enhancementData.size))) {
        if (baseDecoder.getType() == BaseDecoder::Type::BinLinear) {
            enhancementData.baseDecodeStart = preSendTime;
        }
        if (outputBin) {
            outputBin->write(stats.inputEnhancedCount, enhancementData.pts, enhancementData.ptr,
                             enhancementData.size);
        }
        baseDecoder.clearEnhancement();
        stats.inputEnhancedCount++;
        stats.frameStartMap.insert({enhancementTimestamp, enhancementData.baseDecodeStart});

        if (cfg.outputExternal) {
            outputPic.pendingTimestamps.push_back(enhancementTimestamp);
        }

        // Record the successfully written enhancement timestamp
        timestamp = enhancementTimestamp;

        return true;
    }

    return false;
}

} // namespace

static int decode(const Config& cfg)
{
    std::unique_ptr<BaseDecoder> baseDecoder = createBaseDecoder(cfg);
    if (baseDecoder == nullptr) {
        return EXIT_FAILURE;
    }

    // RAW outputs - initialized once picture layouts are known
    std::unique_ptr<RawWriter> outputBaseRaw;
    std::unique_ptr<RawWriter> outputRaw;

    // Overall Hashing
    Hashes hashes(cfg.hashType);
    if (!cfg.outputHashFile.empty()) {
        if (const int res = hashes.initBaseAndHigh(cfg.outputHashFile); res != EXIT_SUCCESS) {
            return EXIT_FAILURE;
        }
    }

    // Per frame per plane hashing
    if (!cfg.outputOplFile.empty()) {
        hashes.initOpl(cfg.outputOplFile);
    }

    // BIN output
    std::unique_ptr<BinWriter> outputBin;
    if (!cfg.outputBinFile.empty()) {
        outputBin = createBinWriter(cfg.outputBinFile);
        if (!outputBin) {
            fmt::print("Could not open output bin {}\n", cfg.outputBinFile);
            return EXIT_FAILURE;
        }
    }

    // Create and initialize LCEVC decoder
    LCEVC_DecoderHandle decoder = {};
    if (const int res = createAndInitDecoder(cfg.configurationJson, cfg.verbose, cfg.render, decoder);
        res != EXIT_SUCCESS) {
        LCEVC_DestroyDecoder(decoder);
        return res;
    }

    // Base picture waiting to be sent to decoder
    LCEVC_PictureHandle basePicture{};
    uint64_t baseTimestamp = kInvalidTimestamp;

    LCEVC_ColorFormat outputColorFormat;
    if (cfg.outputColorFormat == LCEVC_ColorFormat_Unknown) {
        outputColorFormat = baseDecoder->description().colorFormat;
    } else {
        outputColorFormat = cfg.outputColorFormat;
    }

    // Output picture
    OutputPicData outputPic(decoder, outputColorFormat, cfg.outputExternal);
    VN_UTILITY_CHECK(outputPic.valid);

    // Counters and timers
    Stats stats;
    uint32_t pendingCount = 0;
    uint32_t outputRawPart = 0;
    uint64_t enhancementTimestamp = 0;
    bool synchronized = false;

    bool windowSet = false;
    const auto inputStart = std::chrono::steady_clock::now();
    uint64_t inputFrameIndex = 0;

    // Frame loop - consume data from base, keep going whilst there is unread data, or pending decodes
    while (true) {
        if (cfg.render && !windowSet) {
            void* window{};
            VN_LCEVC_CHECK(LCEVC_RenderSetWindow(decoder, window, false));
            windowSet = true;
        }

        bool baseRunning = baseDecoder->update();

        // Stop at end of stream
        if (!baseRunning && pendingCount == 0) {
            break;
        }
        // Stop if requested number of output frames has been generated
        if (cfg.outputFrameLimit > 0 && stats.outputFrameCount >= cfg.outputFrameLimit) {
            break;
        }

        // Make sure LCEVC data is sent before base frame
        if (baseDecoder->hasEnhancement()) {
            sendEnhancement(decoder, *baseDecoder, cfg, outputBin.get(), stats, outputPic,
                            enhancementTimestamp);
        }

        if (baseDecoder->hasImage() && isNull(basePicture)) {
            if (cfg.inputFps > 0) {
                // Absolute deadlines avoid adding decode/copy time to each frame interval.
                // Pace each new picture once; retries and draining keep their existing behaviour.
                const auto deadline =
                    inputStart +
                    std::chrono::duration<double>(static_cast<double>(inputFrameIndex) / cfg.inputFps);
                std::this_thread::sleep_until(deadline);
                ++inputFrameIndex;
            }
            BaseDecoder::Data baseImage;
            baseDecoder->getImage(baseImage);
            if (cfg.baseExternal) {
                // Allocate an external buffer and copy base image into it
                LCEVC_PictureBufferDesc pictureBufferDesc = {nullptr, baseImage.size, {0}, LCEVC_Access_Read};

                if (cfg.simulatePadding) {
                    LCEVC_PicturePlaneDesc picturePlaneDesc[PictureLayout::PictureLayout::kMaxNumPlanes] = {};
                    VN_LCEVC_CHECK(createPaddedDesc(baseDecoder->description(), baseImage.ptr,
                                                    &pictureBufferDesc, picturePlaneDesc));

                    VN_LCEVC_CHECK(LCEVC_AllocPictureExternal(decoder, &baseDecoder->description(),
                                                              &pictureBufferDesc, picturePlaneDesc,
                                                              &basePicture));
                } else {
                    pictureBufferDesc.data = new uint8_t[baseImage.size]; // NOLINT:cppcoreguidelines-owning-memory

                    VN_LCEVC_CHECK(LCEVC_AllocPictureExternal(decoder, &baseDecoder->description(),
                                                              &pictureBufferDesc, nullptr, &basePicture));
                    memcpy(pictureBufferDesc.data, baseImage.ptr, baseImage.size);
                }
            } else {
                VN_LCEVC_CHECK(LCEVC_AllocPicture(decoder, &baseDecoder->description(), &basePicture));
                VN_LCEVC_CHECK(copyPictureFromMemory(decoder, basePicture, baseImage.ptr, baseImage.size));
            }
            baseTimestamp = getUniqueTimestamp(baseImage.discontinuityCount, baseImage.pts);
            baseDecoder->clearImage();

            // Generate output image and hash from the picture
            if (!cfg.outputBaseRawFile.empty()) {
                if (!outputBaseRaw) {
                    outputBaseRaw =
                        createRawWriter(baseDecoder->layout().makeRawFilename(cfg.outputBaseRawFile));
                }
                VN_UTILITY_CHECK_MSG(
                    outputBaseRaw->write(decoder, basePicture),
                    "Cannot write raw base output image, likely a picture format issue");
            }

            hashes.updateBase(decoder, basePicture);
        }

        // Try to send base picture into LCEVC decoder (since this is a testing
        // program, don't ever timeout).
        if (!isNull(basePicture) && /* baseTimestamp <= enhancementTimestamp && */
            VN_LCEVC_AGAIN(LCEVC_SendDecoderBase(decoder, baseTimestamp, basePicture,
                                                 std::numeric_limits<uint32_t>::max(), nullptr))) {
            pendingCount++;
            basePicture = LCEVC_PictureHandle{};
        }

        {
            // Has decoder finished with a base picture?
            LCEVC_PictureHandle doneBasePicture;
            if (VN_LCEVC_AGAIN(LCEVC_ReceiveDecoderBase(decoder, &doneBasePicture))) {
                if (cfg.baseExternal) {
                    // Release external buffer
                    LCEVC_PictureBufferDesc pictureBufferDesc;
                    VN_LCEVC_CHECK(LCEVC_GetPictureBuffer(decoder, doneBasePicture, &pictureBufferDesc));
                    VN_LCEVC_CHECK(LCEVC_FreePicture(decoder, doneBasePicture));
                    delete[] pictureBufferDesc.data; // NOLINT:cppcoreguidelines-owning-memory
                } else {
                    VN_LCEVC_CHECK(LCEVC_FreePicture(decoder, doneBasePicture));
                }
            }
        }

        // Send destination picture into LCEVC decoder
        if (!isNull(outputPic.handle) &&
            VN_LCEVC_AGAIN(LCEVC_SendDecoderPicture(decoder, outputPic.handle))) {
            // Allocate next output
            if (cfg.outputExternal) {
                allocExternalOutputPic(decoder, outputPic, cfg);
            } else {
                VN_LCEVC_CHECK(LCEVC_AllocPicture(decoder, &outputPic.desc, &outputPic.handle));
            }
        }

        // Sync. LCEVC decoder if base is exhausted
        if (!synchronized && !baseRunning) {
            VN_LCEVC_CHECK(LCEVC_SynchronizeDecoder(decoder, false));
            synchronized = true;
        }

        if (synchronized || pendingCount >= cfg.pendingLimit) {
            if (receiveDecodedPicture(decoder, stats, hashes, outputRaw, cfg.outputRawFile,
                                      outputRawPart, cfg, outputPic)) {
                --pendingCount;
            }
        }
    }

    LCEVC_DestroyDecoder(decoder);

    MilliSecondF64 frameTimeTotal{0};
    if (stats.frameEndTimes.size() > 2) {
        for (int32_t i = 0; i < static_cast<int32_t>(stats.frameEndTimes.size()) - 1; i++) {
            frameTimeTotal += stats.frameEndTimes[i + 1] - stats.frameEndTimes[i];
        }
    }
    const auto frameTime = frameTimeTotal.count() / stats.outputFrameCount;
    const auto latency = stats.latencyTotal.count() / stats.outputFrameCount;
    fmt::print("Average frame latency: {:.4}ms, frame time (1 / throughput): {:.4}ms\n", latency, frameTime);

    return EXIT_SUCCESS;
}

int main(int argc, char** argv)
{
    Config cfg;
    if (const int res = setupConfig(argc, argv, cfg); res != EXIT_SUCCESS) {
        return res;
    }

#if VN_SDK_FEATURE(TRACING_SYSTEM_SINK)
    ldcDiagnosticsInitialize(nullptr);
    if (!lcevcPerfettoSdkRegister()) {
        ldcDiagnosticsRelease();
        fmt::print(stderr, "Could not register Perfetto diagnostics handler\n");
        return EXIT_FAILURE;
    }
#endif

    int result = EXIT_SUCCESS;
    int64_t remaining = cfg.repeat;
    while (remaining != 0) {
        if (int ret = decode(cfg); ret != EXIT_SUCCESS) {
            result = ret;
            break;
        }
        if (remaining > 0) {
            --remaining;
        }
    }
#if VN_SDK_FEATURE(TRACING_SYSTEM_SINK)
    lcevcPerfettoSdkUnregister();
    ldcDiagnosticsRelease();
#endif
    return result;
}
