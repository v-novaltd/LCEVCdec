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

#include <gtest/gtest.h>
#include <LCEVC/extract/extract.h>

#include <algorithm>
#include <array>
#include <memory>

// Fixture conventions used throughout these tests:
// - Dedicated headers 79 FF and 7B FF encode LCEVC types 28 and 29 with nine reserved
//   one bits (ISO/IEC 23094-2:2021, 7.3.2, Table 6 and 7.4.2.2, Table 17).
// - Annex-B fixtures use the three-byte start code, optionally preceded by zero_byte
//   (ISO/IEC 23094-2:2021, B.2.1, Table B.1 and B.2.2).
// - The embedded-metadata fixtures use SEI type 4 and the registration B4 00 50 00.
TEST(Extract, ExtractFailures)
{
    std::array<uint8_t, 100> output = {0};
    uint32_t outputSize = 0;

    // Have some LCEVC data
    std::vector<uint8_t> nalu = {0x00, 0x00, 0x01, 0x06, 0x04, 0x0b, 0xb4, 0x00, 0x50, 0x00,
                                 'p',  'a',  'y',  'l',  'o',  'a',  'd',  0x00, 0x00, 0x01};

    // No output store
    {
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264, nullptr,
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  -1);
    }
    // Bad output store size
    {
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(), 0, &outputSize),
                  -1);
    }
    // No output size store
    {
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), nullptr),
                  -1);
    }
}

TEST(Extract, ExtractEmpty)
{
    std::array<uint8_t, 100> output = {0};
    uint32_t outputSize = 0;

    // Empty NAL
    {
        std::vector<uint8_t> nalu;
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  0);
        EXPECT_EQ(outputSize, 0);
    }
    // No NAL data
    {
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nullptr, 0, LCEVC_NALFormat_AnnexB,
                                                  LCEVC_CodecType_H264, output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  0);
        EXPECT_EQ(outputSize, 0);
    }
    // 0 length NAL
    {
        std::vector<uint8_t> nalu = {0, 0, 0, 0};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), 0, LCEVC_NALFormat_AnnexB,
                                                  LCEVC_CodecType_H264, output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  0);
        EXPECT_EQ(outputSize, 0);
    }
}

TEST(Extract, ExtractH264_SEI)
{
    std::array<uint8_t, 100> output = {0};
    uint32_t outputSize = 0;

    // Non LCEVC NAL
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x01, 0x01, 'p',  'a', 'y',
                                     'l',  'o',  'a',  'd',  0x00, 0x00, 0x01};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  0);
        EXPECT_EQ(outputSize, 0);
    }
    // The seven ASCII bytes are opaque test data for SEI extraction.
    // LCEVC SEI Annex B prefix 3-byte
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x01, 0x06, 0x04, 0x0b, 0xb4, 0x00, 0x50, 0x00,
                                     'p',  'a',  'y',  'l',  'o',  'a',  'd',  0x00, 0x00, 0x01};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 7);
        EXPECT_EQ(memcmp(output.data(), "payload", 7), 0);
    }
    // LCEVC SEI Annex B prefix 4-byte
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x01, 0x06, 0x04, 0x0b, 0xb4,
                                     0x00, 0x50, 0x00, 'p',  'a',  'y',  'l',  'o',
                                     'a',  'd',  0x00, 0x00, 0x00, 0x01};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 7);
        EXPECT_EQ(memcmp(output.data(), "payload", 7), 0);
    }
    // LCEVC SEI Length prefix 4-byte
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x0e, 0x06, 0x04, 0x0b, 0xb4, 0x00,
                                     0x50, 0x00, 'p',  'a',  'y',  'l',  'o',  'a',  'd'};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_LengthPrefix,
                                                  LCEVC_CodecType_H264, output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 7);
        EXPECT_EQ(memcmp(output.data(), "payload", 7), 0);
    }
    // LCEVC SEI Length prefix 4-byte, following empty NAL
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x0e, 0x06, 0x04, 0x0b, 0xb4,
                                     0x00, 0x50, 0x00, 'p',  'a',  'y',  'l',  'o',
                                     'a',  'd',  0x00, 0x00, 0x00, 0x00};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_LengthPrefix,
                                                  LCEVC_CodecType_H264, output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 7);
        EXPECT_EQ(memcmp(output.data(), "payload", 7), 0);
    }
    // LCEVC SEI Annex B prefix 3-byte, offset
    {
        std::vector<uint8_t> nalu = {0xaa, 0x55, 0x00, 0x00, 0x01, 0x06, 0x04, 0x0b,
                                     0xb4, 0x00, 0x50, 0x00, 'p',  'a',  'y',  'l',
                                     'o',  'a',  'd',  0x00, 0x00, 0x01};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 7);
        EXPECT_EQ(memcmp(output.data(), "payload", 7), 0);
    }
    // LCEVC SEI Annex B prefix 4-byte, tail
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x01, 0x06, 0x04, 0x0b, 0xb4,
                                     0x00, 0x50, 0x00, 'p',  'a',  'y',  'l',  'o',
                                     'a',  'd',  0xab, 0x00, 0x00, 0x00, 0x01};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 7);
        EXPECT_EQ(memcmp(output.data(), "payload", 7), 0);
    }
    // LCEVC SEI Annex B prefix 4-byte, no following start code
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x01, 0x06, 0x04, 0x0b, 0xb4, 0x00,
                                     0x50, 0x00, 'p',  'a',  'y',  'l',  'o',  'a',  'd'};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 7);
        EXPECT_EQ(memcmp(output.data(), "payload", 7), 0);
    }
    // Extraction removes the outer SEI escape.
    // Inner LCEVC NAL escaping is defined in ISO/IEC 23094-2:2021, 7.3.2, Table 5 and 7.4.2.1.
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x01, 0x06, 0x04, 0x0e, 0xb4, 0x00,
                                     0x50, 0x00, 'p',  'a',  'y',  0x00, 0x00, 0x03,
                                     0x01, 'l',  'o',  'a',  'd',  0x00, 0x00, 0x01};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(memcmp(output.data(), "pay\x00\x00\x01load", 10), 0);
        EXPECT_EQ(outputSize, 10);
    }
}

TEST(Extract, ExtractH264_Remove_SEI)
{
    std::array<uint8_t, 100> output = {0};
    uint32_t outputSize = 0;

    // LCEVC SEI Annex B prefix 4-byte, tail
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x01, 0x06, 0x04, 0x0b, 0xb4,
                                     0x00, 0x50, 0x00, 'p',  'a',  'y',  'l',  'o',
                                     'a',  'd',  0xab, 0x00, 0x00, 0x00, 0x01};
        EXPECT_EQ(LCEVC_extractAndRemoveEnhancementFromNAL(
                      nalu.data(), static_cast<uint32_t>(nalu.size()), LCEVC_NALFormat_AnnexB,
                      LCEVC_CodecType_H264, output.data(), static_cast<uint32_t>(output.size()),
                      &outputSize, nullptr, nullptr),
                  1);
        EXPECT_EQ(outputSize, 7);
        EXPECT_EQ(memcmp(output.data(), "payload", 7), 0);
    }
}

TEST(Extract, ExtractH264_Remove_OnlyLcevc)
{
    std::array<uint8_t, 100> output = {0};
    uint32_t outputSize = 0;
    uint32_t strippedOffset = 0;
    uint32_t strippedSize = 0;

    // Non-LCEVC SEI (unregistered user data), CC-style T.35 SEI with a foreign provider code,
    // and a base IDR slice must all survive removal; only the LCEVC NAL unit is stripped.
    const std::vector<uint8_t> foreignSei = {0x00, 0x00, 0x00, 0x01, 0x06, 0x05,
                                             0x04, 'i',  'n',  'f',  'o',  0x80};
    const std::vector<uint8_t> ccSei = {0x00, 0x00, 0x01, 0x06, 0x04, 0x06, 0xb5,
                                        0x00, 0x31, 'G',  'A',  '9',  0x80};
    const std::vector<uint8_t> idrSlice = {0x00, 0x00, 0x00, 0x01, 0x65, 0x88, 0x84, 0x10};
    const std::vector<uint8_t> lcevcNal = {0x00, 0x00, 0x00, 0x01, 0x79, 'p',
                                           'a',  'y',  'l',  'o',  'a',  'd'};

    std::vector<uint8_t> nalu;
    nalu.reserve(foreignSei.size() + ccSei.size() + idrSlice.size() + lcevcNal.size() + 8);
    nalu.insert(nalu.end(), foreignSei.begin(), foreignSei.end());
    nalu.insert(nalu.end(), ccSei.begin(), ccSei.end());
    nalu.insert(nalu.end(), idrSlice.begin(), idrSlice.end());
    nalu.insert(nalu.end(), lcevcNal.begin(), lcevcNal.end());
    const size_t accessUnitSize = nalu.size();
    constexpr std::array<uint8_t, 8> guard = {0xa5, 0xa5, 0xa5, 0xa5, 0xa5, 0xa5, 0xa5, 0xa5};
    nalu.insert(nalu.end(), guard.begin(), guard.end());

    EXPECT_EQ(LCEVC_extractAndRemoveEnhancementFromNAL(
                  nalu.data(), static_cast<uint32_t>(accessUnitSize), LCEVC_NALFormat_AnnexB,
                  LCEVC_CodecType_H264, output.data(), static_cast<uint32_t>(output.size()),
                  &outputSize, &strippedOffset, &strippedSize),
              1);
    EXPECT_EQ(outputSize, lcevcNal.size());
    EXPECT_EQ(memcmp(output.data(), lcevcNal.data(), lcevcNal.size()), 0);
    EXPECT_EQ(strippedOffset, 0u);
    EXPECT_EQ(strippedSize, accessUnitSize - lcevcNal.size());
    EXPECT_EQ(memcmp(nalu.data(), foreignSei.data(), foreignSei.size()), 0);
    EXPECT_EQ(memcmp(nalu.data() + foreignSei.size(), ccSei.data(), ccSei.size()), 0);
    EXPECT_EQ(memcmp(nalu.data() + foreignSei.size() + ccSei.size(), idrSlice.data(), idrSlice.size()), 0);
    EXPECT_TRUE(std::equal(guard.begin(), guard.end(), nalu.begin() + accessUnitSize));

    // An AU with no LCEVC at all must come back untouched in remove mode.
    std::vector<uint8_t> baseOnly;
    baseOnly.insert(baseOnly.end(), foreignSei.begin(), foreignSei.end());
    baseOnly.insert(baseOnly.end(), idrSlice.begin(), idrSlice.end());
    const std::vector<uint8_t> baseOnlyCopy = baseOnly;

    EXPECT_EQ(LCEVC_extractAndRemoveEnhancementFromNAL(
                  baseOnly.data(), static_cast<uint32_t>(baseOnly.size()), LCEVC_NALFormat_AnnexB,
                  LCEVC_CodecType_H264, output.data(), static_cast<uint32_t>(output.size()),
                  &outputSize, &strippedOffset, &strippedSize),
              0);
    EXPECT_EQ(outputSize, 0u);
    EXPECT_EQ(strippedOffset, 0u);
    EXPECT_EQ(strippedSize, baseOnly.size());
    EXPECT_EQ(baseOnly, baseOnlyCopy);
}

TEST(Extract, ExtractH264_InterleavedNAL)
{
    std::array<uint8_t, 100> output = {0};
    uint32_t outputSize = 0;

    // LCEVC NAL Annex B prefix 3-byte
    {
        std::vector<uint8_t> nalu = {
            0x00, 0x00, 0x01, // start_code_prefix_one_3bytes
            0x79, // First byte of type 28 (ISO/IEC 23094-2:2021, 7.3.2, Table 6 and 7.4.2.2, Table
                  // 17). H.264 reads type 25. The following ASCII byte is synthetic.
            'p', 'a', 'y', 'l', 'o', 'a', 'd', 0x00, 0x00, 0x01};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 11);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x01\x79payload", 11), 0);
    }
    // LCEVC NAL Annex B prefix 3-byte, no following start code
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x01, 0x79, 'p', 'a', 'y', 'l', 'o', 'a', 'd'};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 11);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x01\x79payload", 11), 0);
    }
    // LCEVC NAL Annex B prefix 4-byte
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x01, // zero_byte + start_code_prefix_one_3bytes
                                     0x79, 'p',  'a',  'y',  'l',  'o',
                                     'a',  'd',  0x00, 0x00, 0x00, 0x01};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 12);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x00\x01\x79payload", 12), 0);
    }
    // LCEVC NAL Annex B prefix 4-byte, no following start code
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x01, 0x79, 'p',
                                     'a',  'y',  'l',  'o',  'a',  'd'};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H264,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 12);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x00\x01\x79payload", 12), 0);
    }
    // LCEVC NAL Length prefix 4-byte
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x08, // length_prefix
                                     0x79, 'p',  'a',  'y',  'l', 'o', 'a', 'd'};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_LengthPrefix,
                                                  LCEVC_CodecType_H264, output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 12);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x00\x01\x79payload", 12), 0);
    }
    // LCEVC NAL Length prefix 4-byte, following empty NAL
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x08, 0x79, 'p',  'a',  'y',
                                     'l',  'o',  'a',  'd',  0x00, 0x00, 0x00, 0x00};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_LengthPrefix,
                                                  LCEVC_CodecType_H264, output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 12);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x00\x01\x79payload", 12), 0);
    }
}

TEST(Extract, ExtractH265_InterleavedNAL)
{
    std::array<uint8_t, 100> output = {0};
    uint32_t outputSize = 0;

    // LCEVC NAL Annex B prefix 3-byte
    {
        std::vector<uint8_t> nalu = {
            0x00, 0x00, 0x01,
            0x79, // First byte of type 28 (ISO/IEC 23094-2:2021, 7.3.2, Table 6 and 7.4.2.2, Table
                  // 17). H.265 reads type 60. The following ASCII byte is synthetic.
            'p', 'a', 'y', 'l', 'o', 'a', 'd', 0x00, 0x00, 0x01};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H265,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 11);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x01\x79payload", 11), 0);
    }
    // LCEVC NAL Annex B prefix 3-byte, no following start code
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x01, 0x79, 'p', 'a', 'y', 'l', 'o', 'a', 'd'};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H265,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 11);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x01\x79payload", 11), 0);
    }
    // LCEVC NAL Annex B prefix 4-byte
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x01, 0x79, 'p',  'a',  'y',
                                     'l',  'o',  'a',  'd',  0x00, 0x00, 0x00, 0x01};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H265,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 12);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x00\x01\x79payload", 12), 0);
    }
    // LCEVC NAL Annex B prefix 4-byte, no following start code
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x01, 0x79, 'p',
                                     'a',  'y',  'l',  'o',  'a',  'd'};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_AnnexB, LCEVC_CodecType_H265,
                                                  output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 12);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x00\x01\x79payload", 12), 0);
    }
    // LCEVC NAL Length prefix 4-byte
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x08, 0x79, 'p',
                                     'a',  'y',  'l',  'o',  'a',  'd'};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_LengthPrefix,
                                                  LCEVC_CodecType_H265, output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 12);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x00\x01\x79payload", 12), 0);
    }
    // LCEVC NAL Length prefix 4-byte, following empty NAL
    {
        std::vector<uint8_t> nalu = {0x00, 0x00, 0x00, 0x08, 0x79, 'p',  'a',  'y',
                                     'l',  'o',  'a',  'd',  0x00, 0x00, 0x00, 0x00};
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(nalu.data(), static_cast<uint32_t>(nalu.size()),
                                                  LCEVC_NALFormat_LengthPrefix,
                                                  LCEVC_CodecType_H265, output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, 12);
        EXPECT_EQ(memcmp(output.data(), "\x00\x00\x00\x01\x79payload", 12), 0);
    }
}

namespace {
// Allocate the final size before copying to avoid range-insert reallocation warnings in GCC 11.
std::vector<uint8_t> joinTestBytes(const std::vector<uint8_t>& first, const std::vector<uint8_t>& second)
{
    std::vector<uint8_t> joined(first.size() + second.size());
    auto next = std::copy(first.begin(), first.end(), joined.begin());
    std::copy(second.begin(), second.end(), next);
    return joined;
}

// Frame a complete NAL for the additional public-API tests below.
std::vector<uint8_t> frameCoverageNal(const std::vector<uint8_t>& nal, LCEVC_NALFormat format)
{
    const uint32_t size = static_cast<uint32_t>(nal.size());
    std::vector<uint8_t> framed(4 + nal.size());
    if (format == LCEVC_NALFormat_AnnexB) {
        framed[3] = 1;
    } else {
        framed[0] = static_cast<uint8_t>(size >> 24);
        framed[1] = static_cast<uint8_t>(size >> 16);
        framed[2] = static_cast<uint8_t>(size >> 8);
        framed[3] = static_cast<uint8_t>(size);
    }
    std::copy(nal.begin(), nal.end(), framed.begin() + 4);
    return framed;
}
} // namespace

TEST(Extract, KeyframeGatedExtractionAndRemoval)
{
    const std::vector<uint8_t> enhancementNal = {0x79, 0x80, 'p', 'a', 'y', 'l', 'o', 'a', 'd'};
    const auto expected = frameCoverageNal(enhancementNal, LCEVC_NALFormat_AnnexB);
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        for (bool enhancementFirst : {true, false}) {
            SCOPED_TRACE(::testing::Message()
                         << "format=" << format << " enhancementFirst=" << enhancementFirst);
            const auto enhancement = frameCoverageNal(enhancementNal, format);
            const auto base = frameCoverageNal({0x65, 0x80, 0x11, 0x22}, format); // H.264 IDR
            auto input = enhancementFirst ? enhancement : base;
            const auto& second = enhancementFirst ? base : enhancement;
            input = joinTestBytes(input, second);
            const auto original = input;
            std::array<uint8_t, 128> output{};
            uint32_t outputSize = 0;
            ASSERT_EQ(LCEVC_extractEnhancementFromNALIfKeyframe(
                          input.data(), static_cast<uint32_t>(input.size()), format, LCEVC_CodecType_H264,
                          output.data(), static_cast<uint32_t>(output.size()), &outputSize),
                      1);
            ASSERT_EQ(outputSize, expected.size());
            EXPECT_TRUE(std::equal(expected.begin(), expected.end(), output.begin()));

            // Extraction must preserve the entire mixed base/enhancement input.
            EXPECT_EQ(input, original);
            output.fill(0);
            outputSize = 0;
            uint32_t strippedOffset = 0, strippedSize = 0;
            ASSERT_EQ(LCEVC_extractAndRemoveEnhancementFromNALIfKeyframe(
                          input.data(), static_cast<uint32_t>(input.size()), format,
                          LCEVC_CodecType_H264, output.data(), static_cast<uint32_t>(output.size()),
                          &outputSize, &strippedOffset, &strippedSize),
                      1);
            ASSERT_EQ(outputSize, expected.size());
            EXPECT_TRUE(std::equal(expected.begin(), expected.end(), output.begin()));
            ASSERT_EQ(strippedSize, base.size());
            ASSERT_LE(static_cast<size_t>(strippedOffset) + strippedSize, input.size());
            EXPECT_TRUE(std::equal(base.begin(), base.end(), input.begin() + strippedOffset));
        }
    }
}

TEST(Extract, KeyframeGatedCallsLeaveNonKeyframeInputUntouched)
{
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        SCOPED_TRACE(::testing::Message() << "format=" << format);
        auto input = frameCoverageNal({0x79, 0x80, 0x11, 0x22}, format);
        const auto base = frameCoverageNal({0x61, 0x80, 0x33, 0x44}, format); // non-IDR
        input = joinTestBytes(input, base);
        const auto original = input;
        std::array<uint8_t, 64> output;
        output.fill(0xa5);
        uint32_t outputSize = 0, strippedOffset = 0, strippedSize = 0;
        EXPECT_EQ(LCEVC_extractEnhancementFromNALIfKeyframe(
                      input.data(), static_cast<uint32_t>(input.size()), format, LCEVC_CodecType_H264,
                      output.data(), static_cast<uint32_t>(output.size()), &outputSize),
                  0);
        EXPECT_EQ(LCEVC_extractAndRemoveEnhancementFromNALIfKeyframe(
                      input.data(), static_cast<uint32_t>(input.size()), format,
                      LCEVC_CodecType_H264, output.data(), static_cast<uint32_t>(output.size()),
                      &outputSize, &strippedOffset, &strippedSize),
                  0);
        EXPECT_EQ(outputSize, 0u);
        EXPECT_EQ(input, original);
        EXPECT_TRUE(std::all_of(output.begin(), output.end(), [](uint8_t b) { return b == 0xa5; }));
    }
}

TEST(Extract, KeyframeGatedCallsAcceptNullInput)
{
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        SCOPED_TRACE(::testing::Message() << "format=" << format);
        std::array<uint8_t, 64> output{};
        uint32_t outputSize = 0, strippedOffset = 0, strippedSize = 0;
        EXPECT_EQ(LCEVC_extractEnhancementFromNALIfKeyframe(
                      nullptr, 0, format, LCEVC_CodecType_H264, output.data(),
                      static_cast<uint32_t>(output.size()), &outputSize),
                  0);
        EXPECT_EQ(LCEVC_extractAndRemoveEnhancementFromNALIfKeyframe(
                      nullptr, 0, format, LCEVC_CodecType_H264, output.data(),
                      static_cast<uint32_t>(output.size()), &outputSize, &strippedOffset, &strippedSize),
                  0);
        EXPECT_EQ(outputSize, 0u);
    }
}

TEST(Extract, ExtractSeiWithExtendedPayloadSize)
{
    // SEI size includes the four-byte ITU identifier: 604 = 255 + 255 + 94.
    const std::vector<uint8_t> payload(600, 0x55);
    const std::array<uint8_t, 9> header = {0x06, 0x04, 0xff, 0xff, 94, 0xb4, 0, 0x50, 0};
    std::vector<uint8_t> sei(header.size() + payload.size(), 0x55);
    std::copy(header.begin(), header.end(), sei.begin());
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        SCOPED_TRACE(::testing::Message() << "format=" << format);
        auto input = frameCoverageNal(sei, format);
        std::vector<uint8_t> output(payload.size() + 1, 0xa5);
        uint32_t outputSize = 0;
        ASSERT_EQ(LCEVC_extractEnhancementFromNAL(input.data(), static_cast<uint32_t>(input.size()),
                                                  format, LCEVC_CodecType_H264, output.data(),
                                                  static_cast<uint32_t>(payload.size()), &outputSize),
                  1);
        ASSERT_EQ(outputSize, payload.size());
        EXPECT_TRUE(std::equal(payload.begin(), payload.end(), output.begin()));
        EXPECT_EQ(output.back(), 0xa5); // guard outside the advertised output capacity
    }
}

TEST(Extract, UnknownCodecReturnsNoEnhancement)
{
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        SCOPED_TRACE(::testing::Message() << "format=" << format);
        auto input = frameCoverageNal({0x79, 0x80, 0x11, 0x22}, format);
        const auto original = input;
        std::array<uint8_t, 64> output{};
        uint32_t outputSize = 123;
        EXPECT_EQ(LCEVC_extractEnhancementFromNAL(input.data(), static_cast<uint32_t>(input.size()),
                                                  format, LCEVC_CodecType_Unknown, output.data(),
                                                  static_cast<uint32_t>(output.size()), &outputSize),
                  0);
        EXPECT_EQ(outputSize, 0u);
        EXPECT_EQ(input, original);
    }
}

TEST(Extract, UnknownNalFormatReturnsNoEnhancement)
{
    auto input = frameCoverageNal({0x79, 0x80, 0x11, 0x22}, LCEVC_NALFormat_AnnexB);
    const auto original = input;
    std::array<uint8_t, 64> output{};
    uint32_t outputSize = 123;
    EXPECT_EQ(LCEVC_extractEnhancementFromNAL(input.data(), static_cast<uint32_t>(input.size()),
                                              LCEVC_NALFormat_Unknown, LCEVC_CodecType_H264, output.data(),
                                              static_cast<uint32_t>(output.size()), &outputSize),
              0);
    EXPECT_EQ(outputSize, 0u);
    EXPECT_EQ(input, original);
}

TEST(Extract, ClassifyNalTypes)
{
    bool lcevc = true;
    struct Sample
    {
        LCEVC_CodecType codec;
        std::vector<uint8_t> nal;
        int expected;
    };
    const Sample samples[] = {
        {LCEVC_CodecType_H264, {0x79, 0xff}, 1}, {LCEVC_CodecType_H264, {0x7b, 0xff}, 1},
        {LCEVC_CodecType_H264, {0x65, 0x80}, 0}, {LCEVC_CodecType_H265, {0x79, 0xff}, 1},
        {LCEVC_CodecType_H265, {0x7b, 0xff}, 1}, {LCEVC_CodecType_H265, {0x26, 1}, 0},
        {LCEVC_CodecType_H266, {0x79, 0xff}, 1}, {LCEVC_CodecType_H266, {0, 0x39}, 0},
    };
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        for (const auto& sample : samples) {
            auto input = frameCoverageNal(sample.nal, format);
            const auto original = input;
            EXPECT_FALSE(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                                    format, 4, sample.codec, &lcevc, nullptr));
            EXPECT_EQ(lcevc, sample.expected != 0);
            EXPECT_EQ(input, original);
        }
    }
}

TEST(Extract, ClassifySeiAsBase)
{
    bool lcevc = true;
    for (auto codec : {LCEVC_CodecType_H264, LCEVC_CodecType_H265, LCEVC_CodecType_H266}) {
        const std::vector<uint8_t> header = codec == LCEVC_CodecType_H264 ? std::vector<uint8_t>{6}
                                            : codec == LCEVC_CodecType_H265
                                                ? std::vector<uint8_t>{0x4e, 1}
                                                : std::vector<uint8_t>{0, 0xb9};
        for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
            // Neither an absent payload nor an LCEVC registration identifier affects classification.
            for (const auto& payload :
                 {std::vector<uint8_t>{}, std::vector<uint8_t>{4, 4, 0xb4, 0, 0x50, 0, 0x80}}) {
                auto nal = header;
                nal = joinTestBytes(nal, payload);
                const auto input = frameCoverageNal(nal, format);
                EXPECT_FALSE(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                                        format, 4, codec, &lcevc, nullptr));
                EXPECT_EQ(lcevc, false);
            }
        }
    }
}

TEST(Extract, ClassifyOnlyFirstNal)
{
    bool lcevc = true;
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        auto input = frameCoverageNal({0x65, 0x80}, format);
        auto enhancement = frameCoverageNal({0x79, 0xff}, format);
        input = joinTestBytes(input, enhancement);
        EXPECT_FALSE(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                                format, 4, LCEVC_CodecType_H264, &lcevc, nullptr));
        EXPECT_EQ(lcevc, false);
        input = frameCoverageNal({6, 4, 4, 0xb4}, format);
        input = joinTestBytes(input, enhancement);
        EXPECT_FALSE(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                                format, 4, LCEVC_CodecType_H264, &lcevc, nullptr));
        EXPECT_EQ(lcevc, false);
    }
    const uint8_t shortPrefix[] = {0, 0, 1, 0x79, 0xff};
    EXPECT_FALSE(LCEVC_identifyLcevcNalUnit(shortPrefix, sizeof(shortPrefix), LCEVC_NALFormat_AnnexB,
                                            4, LCEVC_CodecType_H264, &lcevc, nullptr));
    EXPECT_EQ(lcevc, true);
}

TEST(Extract, ClassifyRejectsIncompleteFraming)
{
    bool lcevc = true;
    const uint8_t input[] = {0, 0, 0, 2, 0x79, 0x80};
    EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(nullptr, 0, LCEVC_NALFormat_AnnexB, 4,
                                           LCEVC_CodecType_H264, &lcevc, nullptr));
    EXPECT_FALSE(lcevc);
    for (uint32_t size = 0; size < sizeof(input); size++) {
        EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(input, size, LCEVC_NALFormat_LengthPrefix, 4,
                                               LCEVC_CodecType_H264, &lcevc, nullptr));
        EXPECT_FALSE(lcevc);
    }
    EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(input, sizeof(input), LCEVC_NALFormat_AnnexB, 4,
                                           LCEVC_CodecType_H264, &lcevc, nullptr));
    EXPECT_FALSE(lcevc);
    EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(input, sizeof(input), LCEVC_NALFormat_Unknown, 4,
                                           LCEVC_CodecType_H264, &lcevc, nullptr));
    EXPECT_FALSE(lcevc);
    EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(input, sizeof(input), LCEVC_NALFormat_LengthPrefix, 4,
                                           LCEVC_CodecType_Unknown, &lcevc, nullptr));
    EXPECT_FALSE(lcevc);
    for (auto codec : {LCEVC_CodecType_H265, LCEVC_CodecType_H266}) {
        const auto shortHeader = frameCoverageNal({0}, LCEVC_NALFormat_LengthPrefix);
        EXPECT_TRUE(
            LCEVC_identifyLcevcNalUnit(shortHeader.data(), static_cast<uint32_t>(shortHeader.size()),
                                       LCEVC_NALFormat_LengthPrefix, 4, codec, &lcevc, nullptr));
        EXPECT_FALSE(lcevc);
    }
}

TEST(Extract, ClassifyIdrStatus)
{
    bool lcevc = true;
    struct Sample
    {
        LCEVC_CodecType codec;
        std::vector<uint8_t> nal;
        bool idr;
    };
    const Sample baseSamples[] = {
        {LCEVC_CodecType_H264, {0x65, 0x80}, true},
        {LCEVC_CodecType_H264, {0x61, 0x80}, false},
        {LCEVC_CodecType_H264, {0x67, 0x80}, false},
        {LCEVC_CodecType_H265, {0x26, 1}, true},  // IDR_W_RADL
        {LCEVC_CodecType_H265, {0x28, 1}, true},  // IDR_N_LP
        {LCEVC_CodecType_H265, {0x2a, 1}, false}, // CRA
        {LCEVC_CodecType_H265, {0x02, 1}, false},
        {LCEVC_CodecType_H266, {0, 0x39}, true},  // IDR_W_RADL
        {LCEVC_CodecType_H266, {0, 0x41}, true},  // IDR_N_LP
        {LCEVC_CodecType_H266, {0, 0x49}, false}, // CRA
        {LCEVC_CodecType_H266, {0, 0x51}, false}, // GDR
        {LCEVC_CodecType_H266, {0, 1}, false},
    };
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        for (const auto& sample : baseSamples) {
            const auto input = frameCoverageNal(sample.nal, format);
            bool idr = !sample.idr;
            EXPECT_FALSE(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                                    format, 4, sample.codec, &lcevc, &idr));
            EXPECT_EQ(lcevc, false);
            EXPECT_EQ(idr, sample.idr);
        }
        for (auto codec : {LCEVC_CodecType_H264, LCEVC_CodecType_H265, LCEVC_CodecType_H266}) {
            for (bool expectedIdr : {false, true}) {
                // ISO/IEC 23094-2:2021, 7.3.2 (Table 6) and 7.4.2.2 (Table 17):
                // types 28/29 and nine reserved bits set to one.
                const auto input =
                    frameCoverageNal({static_cast<uint8_t>(expectedIdr ? 0x7b : 0x79), 0xff}, format);
                bool idr = !expectedIdr;
                EXPECT_FALSE(LCEVC_identifyLcevcNalUnit(
                    input.data(), static_cast<uint32_t>(input.size()), format, 4, codec, &lcevc, &idr));
                EXPECT_EQ(lcevc, true);
                EXPECT_EQ(idr, expectedIdr);
            }
        }
    }
}

TEST(Extract, ClassifyIdrErrorsAndFirstNal)
{
    bool lcevc = true;
    bool idr = true;
    EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(nullptr, 0, LCEVC_NALFormat_AnnexB, 4,
                                           LCEVC_CodecType_H264, &lcevc, &idr));
    EXPECT_FALSE(lcevc);
    EXPECT_FALSE(idr);
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        for (auto codec : {LCEVC_CodecType_H264, LCEVC_CodecType_H265, LCEVC_CodecType_H266}) {
            const auto shortHeader = frameCoverageNal({0x7b}, format);
            idr = true;
            EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(shortHeader.data(),
                                                   static_cast<uint32_t>(shortHeader.size()),
                                                   format, 4, codec, &lcevc, &idr));
            EXPECT_FALSE(lcevc);
            EXPECT_FALSE(idr);
        }
        auto input = frameCoverageNal({0x61, 0x80}, format);
        const auto next = frameCoverageNal({0x7b, 0xff}, format);
        input = joinTestBytes(input, next);
        idr = true;
        EXPECT_FALSE(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                                format, 4, LCEVC_CodecType_H264, &lcevc, &idr));
        EXPECT_EQ(lcevc, false);
        EXPECT_FALSE(idr);
    }
}

TEST(Extract, ClassifyValidatesCompleteLcevcHeader)
{
    // Mutate the header fields defined in ISO/IEC 23094-2:2021, 7.3.2 (Table 6) and 7.4.2.2.
    bool lcevc = true;
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        for (auto codec : {LCEVC_CodecType_H264, LCEVC_CodecType_H265, LCEVC_CodecType_H266}) {
            for (uint8_t first : {uint8_t{0x79}, uint8_t{0x7b}}) {
                for (unsigned bit = 0; bit < 16; bit++) {
                    if (bit == 1) {
                        continue; // This bit switches between the two valid LCEVC types.
                    }
                    std::vector<uint8_t> header = {first, 0xff};
                    header[bit / 8] ^= static_cast<uint8_t>(1u << (bit % 8));
                    const auto input = frameCoverageNal(header, format);
                    bool idr = true;
                    const bool result =
                        LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                                   format, 4, codec, &lcevc, &idr);
                    // A changed codec type can become base data, but must never be accepted as LCEVC.
                    EXPECT_FALSE(lcevc);
                    if (result) {
                        EXPECT_FALSE(idr);
                    }
                    EXPECT_EQ(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                                         format, 4, codec, &lcevc, nullptr),
                              result);
                }
            }
            // The forbidden-zero bit does not change any codec's LCEVC type field.
            const auto invalid = frameCoverageNal({0xfb, 0xff}, format);
            bool idr = true;
            EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(invalid.data(), static_cast<uint32_t>(invalid.size()),
                                                   format, 4, codec, &lcevc, &idr));
            EXPECT_FALSE(lcevc);
            EXPECT_FALSE(idr);
        }
    }
}

TEST(Extract, IdentifyOptionalOutputs)
{
    const auto input = frameCoverageNal({0x7b, 0xff}, LCEVC_NALFormat_AnnexB);
    bool idr = false;
    EXPECT_FALSE(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                            LCEVC_NALFormat_AnnexB, 4, LCEVC_CodecType_H264,
                                            nullptr, &idr));
    EXPECT_TRUE(idr);
    EXPECT_FALSE(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                            LCEVC_NALFormat_AnnexB, 4, LCEVC_CodecType_H264,
                                            nullptr, nullptr));
    EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(nullptr, 0, LCEVC_NALFormat_AnnexB, 4,
                                           LCEVC_CodecType_H264, nullptr, nullptr));
    bool lcevc = true;
    idr = true;
    EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(nullptr, 0, LCEVC_NALFormat_AnnexB, 4,
                                           LCEVC_CodecType_H264, &lcevc, &idr));
    EXPECT_FALSE(lcevc);
    EXPECT_FALSE(idr);
}

TEST(Extract, LengthPrefixScannerRejectsNalBeyondInput)
{
    // The prefix declares three bytes, but only the two-byte LCEVC header is present.
    // The scanner must reject the span before extraction could copy past the buffer.
    std::array<uint8_t, 6> input = {0, 0, 0, 3, 0x79, 0xff};
    const uint8_t nalTypes[] = {25}; // H.264 interpretation of LCEVC_NON_IDR
    ExtractState state{};
    state.codecType = LCEVC_CodecType_H264;
    state.nalFormat = LCEVC_NALFormat_LengthPrefix;
    state.nalTypes = nalTypes;
    state.data = input.data();
    state.size = static_cast<uint32_t>(input.size());
    state.numNalTypes = 1;
    NalUnitSpan span{};

    // Test the scanner directly so failure is deterministic without an out-of-bounds copy.
    EXPECT_FALSE(LCEVC_extractFindNextNalUnit(&state, &span, false));
    EXPECT_LE(state.offset, state.size);
}

TEST(Extract, LengthPrefixScannerRejectsMalformedInput)
{
    struct Sample
    {
        LCEVC_CodecType codec;
        std::vector<uint8_t> data;
    };
    const Sample samples[] = {
        {LCEVC_CodecType_H264, {0}},
        {LCEVC_CodecType_H264, {0, 0}},
        {LCEVC_CodecType_H264, {0, 0, 0}},
        {LCEVC_CodecType_H264, {0, 0, 0, 0}},
        {LCEVC_CodecType_H264, {0xff, 0xff, 0xff, 0xfc, 0x79, 0xff}},
        {LCEVC_CodecType_H264, {0xff, 0xff, 0xff, 0xff, 0x79, 0xff}},
        {LCEVC_CodecType_H264, {0, 0, 0, 1, 0x79}},
        {LCEVC_CodecType_H265, {0, 0, 0, 1, 0x79}},
        {LCEVC_CodecType_H266, {0, 0, 0, 1, 0}},
        // A following NAL must not supply the missing second header byte.
        {LCEVC_CodecType_H266, {0, 0, 0, 1, 0, 0, 0, 0, 2, 0, 1}},
    };
    const uint8_t nalTypes[] = {0, 25, 60};
    for (const auto& sample : samples) {
        SCOPED_TRACE(::testing::Message() << "codec=" << sample.codec << " size=" << sample.data.size());
        auto input = sample.data;
        ExtractState state{};
        state.codecType = sample.codec;
        state.nalFormat = LCEVC_NALFormat_LengthPrefix;
        state.nalTypes = nalTypes;
        state.numNalTypes = 3;
        state.data = input.data();
        state.size = static_cast<uint32_t>(input.size());
        NalUnitSpan span{};
        EXPECT_FALSE(LCEVC_extractFindNextNalUnit(&state, &span, false));
        EXPECT_EQ(state.offset, 0u);
        EXPECT_EQ(span.data, nullptr);
        EXPECT_EQ(span.payload, nullptr);
        EXPECT_EQ(span.size, 0u);
    }
}

TEST(Extract, LengthPrefixScannerChecksTrailingPrefixAfterSkippedNal)
{
    for (uint32_t trailingSize = 0; trailingSize < 4; trailingSize++) {
        // A complete, unselected base NAL followed by an incomplete prefix.
        std::vector<uint8_t> input(5 + trailingSize, 0);
        input[3] = 1;
        input[4] = 0x61;
        const uint8_t nalTypes[] = {25};
        ExtractState state{};
        state.codecType = LCEVC_CodecType_H264;
        state.nalFormat = LCEVC_NALFormat_LengthPrefix;
        state.nalTypes = nalTypes;
        state.numNalTypes = 1;
        state.data = input.data();
        state.size = static_cast<uint32_t>(input.size());
        NalUnitSpan span{};
        EXPECT_FALSE(LCEVC_extractFindNextNalUnit(&state, &span, false));
        EXPECT_EQ(state.offset, 5u);
        EXPECT_EQ(span.data, nullptr);
    }
}

TEST(Extract, ExtractLengthPrefixedLcevcFromReadOnlyInput)
{
    // Static const storage exercises extraction from a read-only source, including its prefix.
    static const std::array<uint8_t, 7> input = {0, 0, 0, 3, 0x7b, 0xff, 0x55};
    const std::array<uint8_t, 7> expected = {0, 0, 0, 1, 0x7b, 0xff, 0x55};
    const auto original = input;
    for (auto codec : {LCEVC_CodecType_H264, LCEVC_CodecType_H265, LCEVC_CodecType_H266}) {
        std::array<uint8_t, 8> output{};
        output.back() = 0xa5;
        uint32_t outputSize = 0;
        ASSERT_EQ(LCEVC_extractEnhancementFromNAL(input.data(), static_cast<uint32_t>(input.size()),
                                                  LCEVC_NALFormat_LengthPrefix, codec, output.data(),
                                                  static_cast<uint32_t>(expected.size()), &outputSize),
                  1);
        EXPECT_EQ(outputSize, expected.size());
        EXPECT_TRUE(std::equal(expected.begin(), expected.end(), output.begin()));
        EXPECT_EQ(output.back(), 0xa5);
        EXPECT_EQ(input, original);
    }
}

TEST(Extract, ScannerReportsPayloadSize)
{
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        for (auto codec : {LCEVC_CodecType_H264, LCEVC_CodecType_H265, LCEVC_CodecType_H266}) {
            for (uint32_t payloadSize : {0u, 3u}) {
                std::vector<uint8_t> nal(2 + payloadSize, 0x55);
                nal[0] = 0x79;
                nal[1] = 0xff;
                auto input = frameCoverageNal(nal, format);
                const auto next = frameCoverageNal({0x79, 0xff, 0x66}, format);
                input = joinTestBytes(input, next);
                const uint8_t types[] = {25, 60, 31};
                ExtractState state{};
                state.codecType = codec;
                state.nalFormat = format;
                state.nalTypes = types;
                state.numNalTypes = 3;
                state.data = input.data();
                state.size = static_cast<uint32_t>(input.size());
                NalUnitSpan span{};
                ASSERT_TRUE(LCEVC_extractFindNextNalUnit(&state, &span, false));
                EXPECT_EQ(span.payloadSize, payloadSize);
                EXPECT_EQ(span.payload, input.data() + 6);
                EXPECT_EQ(span.payload + span.payloadSize, span.data + span.size);
                ASSERT_TRUE(LCEVC_extractFindNextNalUnit(&state, &span, false));
                EXPECT_EQ(span.payloadSize, 1u);
                EXPECT_EQ(span.payload[0], 0x66);
                EXPECT_FALSE(LCEVC_extractFindNextNalUnit(&state, &span, false));
                EXPECT_EQ(span.payloadSize, 0u);
            }
        }
    }
}

TEST(Extract, RejectTruncatedSeiFields)
{
    const std::vector<uint8_t> samples[] = {{6}, {6, 4}, {6, 4, 0xff}, {6, 4, 4, 0xb4, 0, 0x50}};
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        for (const auto& nal : samples) {
            auto input = frameCoverageNal(nal, format);
            std::array<uint8_t, 32> output{};
            uint32_t size = 0;
            EXPECT_EQ(LCEVC_extractEnhancementFromNAL(input.data(), static_cast<uint32_t>(input.size()),
                                                      format, LCEVC_CodecType_H264, output.data(),
                                                      static_cast<uint32_t>(output.size()), &size),
                      -1);
        }
    }
}

TEST(Extract, AnnexBScannerBoundsPayloadAtNextStartCode)
{
    const uint8_t types[] = {6, 25, 31};
    // Three-byte start codes and a one-byte H.264 SEI header.
    std::array<uint8_t, 10> input = {0, 0, 1, 6, 0x55, 0, 0, 1, 6, 0x66};
    ExtractState state{};
    state.codecType = LCEVC_CodecType_H264;
    state.nalFormat = LCEVC_NALFormat_AnnexB;
    state.nalTypes = types;
    state.numNalTypes = 3;
    state.data = input.data();
    state.size = static_cast<uint32_t>(input.size());
    NalUnitSpan span{};
    ASSERT_TRUE(LCEVC_extractFindNextNalUnit(&state, &span, false));
    EXPECT_EQ(span.payload, input.data() + 4);
    EXPECT_EQ(span.payloadSize, 1u);
    EXPECT_EQ(span.size, 5u);

    // Neither an H.264 LCEVC nor an H.266 header can use bytes of the following NAL.
    std::array<uint8_t, 9> truncated = {0, 0, 1, 0x79, 0, 0, 1, 0x79, 0xff};
    for (auto codec : {LCEVC_CodecType_H264, LCEVC_CodecType_H266}) {
        state.codecType = codec;
        state.data = truncated.data();
        state.size = static_cast<uint32_t>(truncated.size());
        state.offset = 0;
        EXPECT_FALSE(LCEVC_extractFindNextNalUnit(&state, &span, false));
        EXPECT_EQ(span.payload, nullptr);
        EXPECT_EQ(span.payloadSize, 0u);
    }
}

TEST(Extract, KeyframeExtractionAcceptsReadOnlyInput)
{
    static const std::array<uint8_t, 13> input = {
        0, 0, 0, 2, 0x65, 0x80,      // base IDR
        0, 0, 0, 3, 0x7b, 0xff, 0x55 // LCEVC IDR
    };
    const auto original = input;
    const std::array<uint8_t, 7> expected = {0, 0, 0, 1, 0x7b, 0xff, 0x55};
    std::array<uint8_t, 7> output{};
    uint32_t outputSize = 0;
    EXPECT_TRUE(LCEVC_extractSearchForBaseKeyframe(input.data(), static_cast<uint32_t>(input.size()),
                                                   LCEVC_NALFormat_LengthPrefix,
                                                   LCEVC_CodecType_H264, false));
    ASSERT_EQ(LCEVC_extractEnhancementFromNALIfKeyframe(
                  input.data(), static_cast<uint32_t>(input.size()), LCEVC_NALFormat_LengthPrefix,
                  LCEVC_CodecType_H264, output.data(), static_cast<uint32_t>(output.size()), &outputSize),
              1);
    EXPECT_EQ(outputSize, expected.size());
    EXPECT_EQ(output, expected);
    EXPECT_EQ(input, original);
}

TEST(Extract, RemovalRequiresMatchingWritableAlias)
{
    std::array<uint8_t, 6> input = {0, 0, 0, 2, 0x79, 0xff};
    auto other = input;
    const uint8_t types[] = {25};
    ExtractState state{};
    state.codecType = LCEVC_CodecType_H264;
    state.nalFormat = LCEVC_NALFormat_LengthPrefix;
    state.nalTypes = types;
    state.numNalTypes = 1;
    state.data = input.data();
    state.size = static_cast<uint32_t>(input.size());
    NalUnitSpan span{};
    ASSERT_TRUE(LCEVC_extractFindNextNalUnit(&state, &span, false));
    EXPECT_FALSE(LCEVC_extractRemoveNalUnit(&state, &span, nullptr, false));
    EXPECT_FALSE(LCEVC_extractRemoveNalUnit(&state, &span, other.data(), false));
    EXPECT_EQ(state.size, input.size());
    EXPECT_EQ(state.offset, input.size());
    EXPECT_EQ(input, other);
    EXPECT_TRUE(LCEVC_extractRemoveNalUnit(&state, &span, input.data(), false));
    EXPECT_EQ(state.size, 0u);
    EXPECT_EQ(state.offset, 0u);
}

TEST(Extract, RemovalDoesNotRequireStrippedOutputs)
{
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        const auto base = frameCoverageNal({0x65, 0x80}, format);
        const auto enhancement = frameCoverageNal({0x79, 0xff, 0x55}, format);
        const auto expectedBase = joinTestBytes(base, base);
        for (unsigned outputs = 0; outputs < 4; outputs++) {
            auto input = joinTestBytes(joinTestBytes(base, enhancement), base);
            std::array<uint8_t, 7> output{};
            uint32_t outputSize = 0, strippedOffset = 123, strippedSize = 123;
            ASSERT_EQ(LCEVC_extractAndRemoveEnhancementFromNAL(
                          input.data(), static_cast<uint32_t>(input.size()), format,
                          LCEVC_CodecType_H264, output.data(), static_cast<uint32_t>(output.size()),
                          &outputSize, (outputs & 1) ? &strippedOffset : nullptr,
                          (outputs & 2) ? &strippedSize : nullptr),
                      1);
            EXPECT_TRUE(std::equal(expectedBase.begin(), expectedBase.end(), input.begin()));
            EXPECT_EQ(outputSize, output.size());
            if (outputs & 1) {
                EXPECT_EQ(strippedOffset, 0u);
            }
            if (outputs & 2) {
                EXPECT_EQ(strippedSize, expectedBase.size());
            }
        }
    }
}

namespace {
std::vector<uint8_t> frameIteratorNal(const std::vector<uint8_t>& nal, LCEVC_NALFormat format, uint8_t width)
{
    std::vector<uint8_t> framed(width + nal.size());
    uint32_t prefix = format == LCEVC_NALFormat_AnnexB ? 1u : static_cast<uint32_t>(nal.size());
    for (uint32_t i = width; i != 0; i--) {
        framed[i - 1] = static_cast<uint8_t>(prefix & 0xff);
        prefix >>= 8;
    }
    std::copy(nal.begin(), nal.end(), framed.begin() + width);
    return framed;
}
} // namespace

TEST(Extract, FramedIteratorReturnsEveryNalIncludingTypeZero)
{
    for (auto codec : {LCEVC_CodecType_H264, LCEVC_CodecType_H265, LCEVC_CodecType_H266}) {
        const std::vector<uint8_t> zeroNal = codec == LCEVC_CodecType_H264
                                                 ? std::vector<uint8_t>{0, 0x55}
                                                 : std::vector<uint8_t>{0, 1, 0x55};
        const std::vector<uint8_t> baseNal =
            codec == LCEVC_CodecType_H264   ? std::vector<uint8_t>{0x65, 0x55}
            : codec == LCEVC_CodecType_H265 ? std::vector<uint8_t>{0x26, 1, 0x55}
                                            : std::vector<uint8_t>{0, 0x39, 0x55};
        const uint8_t baseType = codec == LCEVC_CodecType_H264   ? 5
                                 : codec == LCEVC_CodecType_H265 ? 19
                                                                 : 7;
        const uint8_t enhancementType = codec == LCEVC_CodecType_H264   ? 27
                                        : codec == LCEVC_CodecType_H265 ? 61
                                                                        : 31;
        for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
            for (uint8_t width : {uint8_t{1}, uint8_t{2}, uint8_t{3}, uint8_t{4}}) {
                if ((format == LCEVC_NALFormat_AnnexB && width < 3) ||
                    (format == LCEVC_NALFormat_LengthPrefix && width == 3)) {
                    continue;
                }
                const auto first = frameIteratorNal(zeroNal, format, width);
                const auto second = frameIteratorNal(baseNal, format, width);
                const auto third = frameIteratorNal({0x7b, 0xff, 0x66}, format, width);
                const auto input = joinTestBytes(joinTestBytes(first, second), third);
                ExtractState state{};
                state.codecType = codec;
                state.nalFormat = format;
                state.data = input.data();
                state.size = static_cast<uint32_t>(input.size());
                // An unrelated selection must not affect the all-NAL iterator.
                state.nalTypes = &enhancementType;
                state.numNalTypes = 1;
                const uint8_t expectedTypes[] = {0, baseType, enhancementType};
                const uint32_t expectedSizes[] = {static_cast<uint32_t>(first.size()),
                                                  static_cast<uint32_t>(second.size()),
                                                  static_cast<uint32_t>(third.size())};
                NalUnitSpan span{};
                uint32_t offset = 0;
                for (unsigned i = 0; i < 3; i++) {
                    ASSERT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, width, false),
                              LCEVC_NAL_FOUND);
                    EXPECT_EQ(span.type, expectedTypes[i]);
                    EXPECT_EQ(span.data, input.data() + offset);
                    EXPECT_EQ(span.size, expectedSizes[i]);
                    EXPECT_EQ(span.payloadSize, 1u);
                    EXPECT_EQ(span.payload[0], i == 2 ? 0x66 : 0x55);
                    offset += expectedSizes[i];
                    EXPECT_EQ(state.offset, offset);
                }
                EXPECT_EQ(offset, input.size());
                EXPECT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, width, false),
                          LCEVC_END_OF_INPUT);
                EXPECT_EQ(span.data, nullptr);
                EXPECT_EQ(span.payloadSize, 0u);
            }
        }
    }
}

TEST(Extract, FramedIteratorRejectsMalformedLengthsWithoutAdvancing)
{
    for (uint8_t width : {uint8_t{1}, uint8_t{2}, uint8_t{4}}) {
        const auto good = frameIteratorNal({0x79, 0xff}, LCEVC_NALFormat_LengthPrefix, width);
        const std::vector<uint8_t> bad[] = {
            std::vector<uint8_t>(width - 1, 0), // incomplete prefix, except empty when width is one
            std::vector<uint8_t>(width, 0),     // zero NAL length
            std::vector<uint8_t>(width, 0xff),  // length exceeds input (also tests UINT32_MAX)
            frameIteratorNal({0x79}, LCEVC_NALFormat_LengthPrefix, width) // short LCEVC header
        };
        for (const auto& tail : bad) {
            const auto input = joinTestBytes(good, tail);
            ExtractState state{};
            state.codecType = LCEVC_CodecType_H264;
            state.nalFormat = LCEVC_NALFormat_LengthPrefix;
            state.data = input.data();
            state.size = static_cast<uint32_t>(input.size());
            NalUnitSpan span{};
            ASSERT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, width, false), LCEVC_NAL_FOUND);
            const uint32_t offset = state.offset;
            const auto expected = tail.empty() ? LCEVC_END_OF_INPUT : LCEVC_MALFORMED_INPUT;
            EXPECT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, width, false), expected);
            EXPECT_EQ(state.offset, offset);
            EXPECT_EQ(span.data, nullptr);
            EXPECT_EQ(span.size, 0u);
        }
    }
}

TEST(Extract, FramedIteratorRejectsMalformedAnnexB)
{
    const std::vector<uint8_t> samples[] = {
        {0},
        {0, 0},
        {0, 0, 1},
        {0, 0, 0, 1},
        {0xaa, 0, 0, 1, 0x79, 0xff},
        {0, 0, 1, 0, 0, 1, 0x79, 0xff},      // empty NAL before next prefix
        {0, 0, 1, 0x79, 0, 0, 1, 0x79, 0xff} // header crosses boundary
    };
    for (const auto& input : samples) {
        ExtractState state{};
        state.codecType = LCEVC_CodecType_H264;
        state.nalFormat = LCEVC_NALFormat_AnnexB;
        state.data = input.data();
        state.size = static_cast<uint32_t>(input.size());
        NalUnitSpan span{};
        EXPECT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, 0, false), LCEVC_MALFORMED_INPUT);
        EXPECT_EQ(state.offset, 0u);
        EXPECT_EQ(span.data, nullptr);
    }
}

TEST(Extract, FramedIteratorValidatesArgumentsAndEmptyInput)
{
    ExtractState state{};
    state.codecType = LCEVC_CodecType_H265;
    state.nalFormat = LCEVC_NALFormat_LengthPrefix;
    NalUnitSpan span{};
    EXPECT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, 4, false), LCEVC_END_OF_INPUT);
    EXPECT_EQ(LCEVC_extractFindNextFramedNalUnit(nullptr, &span, 4, false), LCEVC_MALFORMED_INPUT);
    EXPECT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, nullptr, 4, false), LCEVC_MALFORMED_INPUT);
    for (uint8_t width : {uint8_t{0}, uint8_t{3}, uint8_t{5}}) {
        EXPECT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, width, false), LCEVC_MALFORMED_INPUT);
    }
    state.size = 1;
    EXPECT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, 4, false), LCEVC_MALFORMED_INPUT);
    state.size = 0;
    state.offset = 1;
    EXPECT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, 4, false), LCEVC_MALFORMED_INPUT);
    state.offset = 0;
    state.codecType = LCEVC_CodecType_Unknown;
    EXPECT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, 4, false), LCEVC_MALFORMED_INPUT);
    state.codecType = LCEVC_CodecType_H265;
    state.nalFormat = LCEVC_NALFormat_Unknown;
    EXPECT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, 4, false), LCEVC_MALFORMED_INPUT);
}

TEST(Extract, SelectedScannerReturnsActualTypeZeroInBothFormats)
{
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        const auto input =
            joinTestBytes(frameCoverageNal({0x26, 1}, format), frameCoverageNal({0, 1, 0x55}, format));
        const uint8_t selected = 0;
        ExtractState state{};
        state.codecType = LCEVC_CodecType_H265;
        state.nalFormat = format;
        state.nalTypes = &selected;
        state.numNalTypes = 1;
        state.data = input.data();
        state.size = static_cast<uint32_t>(input.size());
        NalUnitSpan span{};
        ASSERT_TRUE(LCEVC_extractFindNextNalUnit(&state, &span, false));
        EXPECT_EQ(span.type, 0);
        EXPECT_EQ(span.payloadSize, 1u);
        EXPECT_EQ(span.payload[0], 0x55);
        EXPECT_FALSE(LCEVC_extractFindNextNalUnit(&state, &span, false));
    }
}

TEST(Extract, LeadingRemovalWithoutOffsetCompactsBuffer)
{
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        const auto base = frameCoverageNal({0x65, 0x80}, format);
        const auto enhancement = frameCoverageNal({0x79, 0xff, 0x55}, format);
        for (auto remove : {LCEVC_extractAndRemoveEnhancementFromNAL,
                            LCEVC_extractAndRemoveEnhancementFromNALIfKeyframe}) {
            for (bool reportSize : {false, true}) {
                auto input = joinTestBytes(enhancement, base);
                std::array<uint8_t, 7> output{};
                uint32_t outputSize = 0, strippedSize = 123;
                ASSERT_EQ(remove(input.data(), static_cast<uint32_t>(input.size()), format, LCEVC_CodecType_H264,
                                 output.data(), static_cast<uint32_t>(output.size()), &outputSize,
                                 nullptr, reportSize ? &strippedSize : nullptr),
                          1);
                EXPECT_TRUE(std::equal(base.begin(), base.end(), input.begin()));
                EXPECT_EQ(outputSize, output.size());
                if (reportSize) {
                    EXPECT_EQ(strippedSize, base.size());
                }
            }
        }
    }
}

TEST(Extract, NullStrippedOffsetPreservesRemainingNals)
{
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        const auto base = frameCoverageNal({0x65, 0x80}, format);
        const auto expectedBase = joinTestBytes(base, base);
        for (bool sei : {false, true}) {
            const std::vector<uint8_t> payload = {0x55, 0x66};
            const auto enhancement = frameCoverageNal(
                sei ? std::vector<uint8_t>{0x06, 0x04, 0x06, 0xb4, 0x00, 0x50, 0x00, 0x55, 0x66, 0x80}
                    : std::vector<uint8_t>{0x79, 0xff, 0x55, 0x66},
                format);
            const auto expected =
                sei ? payload : frameCoverageNal({0x79, 0xff, 0x55, 0x66}, LCEVC_NALFormat_AnnexB);
            for (unsigned position = 0; position < 3; ++position) {
                SCOPED_TRACE(::testing::Message()
                             << "format=" << format << " sei=" << sei << " position=" << position);
                for (auto remove : {LCEVC_extractAndRemoveEnhancementFromNAL,
                                    LCEVC_extractAndRemoveEnhancementFromNALIfKeyframe}) {
                    for (bool reportSize : {false, true}) {
                        auto input = position == 0 ? joinTestBytes(enhancement, expectedBase)
                                     : position == 1
                                         ? joinTestBytes(joinTestBytes(base, enhancement), base)
                                         : joinTestBytes(expectedBase, enhancement);
                        std::array<uint8_t, 32> output{};
                        uint32_t outputSize = 0, strippedSize = 123;
                        ASSERT_EQ(remove(input.data(), static_cast<uint32_t>(input.size()), format,
                                         LCEVC_CodecType_H264, output.data(),
                                         static_cast<uint32_t>(output.size()), &outputSize, nullptr,
                                         reportSize ? &strippedSize : nullptr),
                                  1);
                        ASSERT_EQ(outputSize, expected.size());
                        EXPECT_TRUE(std::equal(expected.begin(), expected.end(), output.begin()));
                        EXPECT_TRUE(std::equal(expectedBase.begin(), expectedBase.end(), input.begin()));
                        if (reportSize) {
                            EXPECT_EQ(strippedSize, expectedBase.size());
                        }
                    }
                }
            }
        }
    }
}

TEST(Extract, NullStrippedOffsetWithNoEnhancementLeavesInputUntouched)
{
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        const auto base = frameCoverageNal({0x65, 0x80}, format);
        for (auto remove : {LCEVC_extractAndRemoveEnhancementFromNAL,
                            LCEVC_extractAndRemoveEnhancementFromNALIfKeyframe}) {
            auto input = base;
            std::array<uint8_t, 16> output{};
            uint32_t outputSize = 123, strippedSize = 123;
            EXPECT_EQ(remove(input.data(), static_cast<uint32_t>(input.size()), format,
                             LCEVC_CodecType_H264, output.data(), static_cast<uint32_t>(output.size()),
                             &outputSize, nullptr, &strippedSize),
                      0);
            EXPECT_EQ(input, base);
            EXPECT_EQ(outputSize, 0u);
            EXPECT_EQ(strippedSize, base.size());
        }
    }
}

TEST(Extract, NullStrippedOffsetRemovingOnlyNalReturnsEmptyBuffer)
{
    for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
        auto input = frameCoverageNal({0x79, 0xff, 0x55}, format);
        const auto expected = frameCoverageNal({0x79, 0xff, 0x55}, LCEVC_NALFormat_AnnexB);
        std::array<uint8_t, 7> output{};
        uint32_t outputSize = 0, strippedSize = 123;
        ASSERT_EQ(LCEVC_extractAndRemoveEnhancementFromNAL(
                      input.data(), static_cast<uint32_t>(input.size()), format,
                      LCEVC_CodecType_H264, output.data(), static_cast<uint32_t>(output.size()),
                      &outputSize, nullptr, &strippedSize),
                  1);
        EXPECT_EQ(strippedSize, 0u);
        ASSERT_EQ(outputSize, expected.size());
        EXPECT_TRUE(std::equal(expected.begin(), expected.end(), output.begin()));
    }
}

TEST(Extract, IdentifyAndExtractVariableLengthPrefixes)
{
    for (uint8_t width : {uint8_t{1}, uint8_t{2}, uint8_t{4}}) {
        for (auto codec : {LCEVC_CodecType_H264, LCEVC_CodecType_H265, LCEVC_CodecType_H266}) {
            for (bool idr : {false, true}) {
                const std::vector<uint8_t> nal = {static_cast<uint8_t>(idr ? 0x7b : 0x79), 0xff, 0x55};
                const auto input = frameIteratorNal(nal, LCEVC_NALFormat_LengthPrefix, width);
                const auto original = input;
                bool isLcevc = false, isIdr = false;
                ASSERT_FALSE(LCEVC_identifyLcevcNalUnit(
                    input.data(), static_cast<uint32_t>(input.size()), LCEVC_NALFormat_LengthPrefix,
                    width, codec, &isLcevc, &isIdr));
                EXPECT_TRUE(isLcevc);
                EXPECT_EQ(isIdr, idr);
                ExtractState state{};
                state.data = input.data();
                state.size = static_cast<uint32_t>(input.size());
                state.codecType = codec;
                state.nalFormat = LCEVC_NALFormat_LengthPrefix;
                NalUnitSpan span{};
                ASSERT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, width, false), LCEVC_NAL_FOUND);
                std::array<uint8_t, 8> output{};
                output.fill(0xcc);
                const auto untouched = output;
                uint32_t offset = 1;
                EXPECT_EQ(LCEVC_extractEnhancementFromNalSpan(&state, &span, width, LCEVC_Enhancement_Default,
                                                              output.data(), 7, &offset),
                          LCEVC_Extract_InsufficientCapacity);
                EXPECT_EQ(offset, 1u);
                EXPECT_EQ(output, untouched);
                ASSERT_EQ(LCEVC_extractEnhancementFromNalSpan(
                              &state, &span, width, LCEVC_Enhancement_Default, output.data(),
                              static_cast<uint32_t>(output.size()), &offset),
                          1);
                EXPECT_EQ(offset, 8u);
                EXPECT_EQ(output[0], 0xcc);
                const auto expected = frameCoverageNal(nal, LCEVC_NALFormat_AnnexB);
                EXPECT_TRUE(std::equal(expected.begin(), expected.end(), output.begin() + 1));
                EXPECT_EQ(input, original);
                // Declared payload exceeds the available buffer.
                isLcevc = isIdr = true;
                EXPECT_TRUE(
                    LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size() - 1),
                                               state.nalFormat, width, codec, &isLcevc, &isIdr));
                EXPECT_FALSE(isLcevc);
                EXPECT_FALSE(isIdr);
            }
        }
    }
}

TEST(Extract, PrefixWidthValidationAndAnnexBIgnoringWidth)
{
    for (auto format : {LCEVC_NALFormat_LengthPrefix, LCEVC_NALFormat_AnnexB}) {
        const auto input = frameCoverageNal({0x79, 0xff, 0x55}, format);
        ExtractState state{};
        state.data = input.data();
        state.size = static_cast<uint32_t>(input.size());
        state.codecType = LCEVC_CodecType_H264;
        state.nalFormat = format;
        NalUnitSpan span{};
        ASSERT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, 4, false), LCEVC_NAL_FOUND);
        for (unsigned value = 0; value <= 255; ++value) {
            if (value == 1 || value == 2 || value == 4) {
                continue;
            }
            const auto width = static_cast<uint8_t>(value);
            SCOPED_TRACE(::testing::Message() << "format=" << format << " width=" << value);
            bool lcevc = true, idr = true;
            const bool invalid = format == LCEVC_NALFormat_LengthPrefix;
            EXPECT_EQ(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                                 format, width, state.codecType, &lcevc, &idr),
                      invalid);
            EXPECT_EQ(lcevc, !invalid);
            EXPECT_FALSE(idr);
            std::array<uint8_t, 7> output{};
            uint32_t offset = 0;
            EXPECT_EQ(LCEVC_extractEnhancementFromNalSpan(&state, &span, width,
                                                          LCEVC_Enhancement_Default, output.data(),
                                                          static_cast<uint32_t>(output.size()), &offset),
                      invalid ? LCEVC_Extract_InvalidArgument : 1);
            EXPECT_EQ(offset, invalid ? 0u : 7u);
        }
    }
}

TEST(Extract, IdentifyBaseWithVariableLengthPrefixes)
{
    struct Sample
    {
        LCEVC_CodecType codec;
        std::vector<uint8_t> nal;
        bool idr;
    };
    const Sample samples[] = {
        {LCEVC_CodecType_H264, {0x65, 0x80}, true},
        {LCEVC_CodecType_H264, {0x61, 0x80}, false},
        {LCEVC_CodecType_H265, {0x26, 0x01, 0x80}, true},
        {LCEVC_CodecType_H265, {0x02, 0x01, 0x80}, false},
        {LCEVC_CodecType_H266, {0x00, 0x39, 0x80}, true},
        {LCEVC_CodecType_H266, {0x00, 0x01, 0x80}, false},
    };
    for (uint8_t width : {uint8_t{1}, uint8_t{2}, uint8_t{4}}) {
        for (const auto& sample : samples) {
            SCOPED_TRACE(::testing::Message() << "width=" << unsigned(width)
                                              << " codec=" << sample.codec << " idr=" << sample.idr);
            const auto input = frameIteratorNal(sample.nal, LCEVC_NALFormat_LengthPrefix, width);
            bool lcevc = true, idr = !sample.idr;
            ASSERT_FALSE(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                                    LCEVC_NALFormat_LengthPrefix, width,
                                                    sample.codec, &lcevc, &idr));
            EXPECT_FALSE(lcevc);
            EXPECT_EQ(idr, sample.idr);
        }
    }
}

TEST(Extract, IdentifyRejectsTruncatedAndEmptyVariableLengthPrefixes)
{
    for (uint8_t width : {uint8_t{1}, uint8_t{2}, uint8_t{4}}) {
        const auto input = frameIteratorNal({0x79, 0xff}, LCEVC_NALFormat_LengthPrefix, width);
        // Every truncation, including an incomplete prefix or LCEVC header, is an error.
        for (uint32_t size = 0; size < static_cast<uint32_t>(input.size()); ++size) {
            bool lcevc = true, idr = true;
            EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(input.data(), size, LCEVC_NALFormat_LengthPrefix,
                                                   width, LCEVC_CodecType_H264, &lcevc, &idr));
            EXPECT_FALSE(lcevc);
            EXPECT_FALSE(idr);
        }
        const std::vector<uint8_t> empty(width, 0);
        bool lcevc = true, idr = true;
        EXPECT_TRUE(LCEVC_identifyLcevcNalUnit(empty.data(), static_cast<uint32_t>(empty.size()),
                                               LCEVC_NALFormat_LengthPrefix, width,
                                               LCEVC_CodecType_H264, &lcevc, &idr));
        EXPECT_FALSE(lcevc);
        EXPECT_FALSE(idr);
    }
}

TEST(Extract, ExtractSeiWithVariableLengthPrefixes)
{
    for (uint8_t width : {uint8_t{1}, uint8_t{2}, uint8_t{4}}) {
        for (auto codec : {LCEVC_CodecType_H264, LCEVC_CodecType_H265, LCEVC_CodecType_H266}) {
            SCOPED_TRACE(::testing::Message() << "width=" << unsigned(width) << " codec=" << codec);
            const std::vector<uint8_t> header =
                codec == LCEVC_CodecType_H264   ? std::vector<uint8_t>{0x06}
                : codec == LCEVC_CodecType_H265 ? std::vector<uint8_t>{0x4e, 0x01}
                                                : std::vector<uint8_t>{0x00, 0xb9};
            const auto nal =
                joinTestBytes(header, {0x04, 0x06, 0xb4, 0x00, 0x50, 0x00, 0x55, 0x66, 0x80});
            const auto input = frameIteratorNal(nal, LCEVC_NALFormat_LengthPrefix, width);
            bool lcevc = true, idr = true;
            ASSERT_FALSE(LCEVC_identifyLcevcNalUnit(input.data(), static_cast<uint32_t>(input.size()),
                                                    LCEVC_NALFormat_LengthPrefix, width, codec,
                                                    &lcevc, &idr));
            EXPECT_FALSE(lcevc); // Identification deliberately does not inspect SEI payloads.
            EXPECT_FALSE(idr);
            ExtractState state{};
            state.codecType = codec;
            state.nalFormat = LCEVC_NALFormat_LengthPrefix;
            state.nalTypeSEI = codec == LCEVC_CodecType_H264   ? 6
                               : codec == LCEVC_CodecType_H265 ? 39
                                                               : 23;
            state.data = input.data();
            state.size = static_cast<uint32_t>(input.size());
            NalUnitSpan span{};
            ASSERT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, width, false), LCEVC_NAL_FOUND);
            std::array<uint8_t, 8> output{};
            uint32_t offset = 1;
            ASSERT_EQ(LCEVC_extractEnhancementFromNalSpan(&state, &span, width,
                                                          LCEVC_Enhancement_Default, output.data(),
                                                          static_cast<uint32_t>(output.size()), &offset),
                      1);
            EXPECT_EQ(offset, 3u);
            EXPECT_EQ(output[0], 0u);
            EXPECT_EQ(output[1], 0x55);
            EXPECT_EQ(output[2], 0x66);
        }
    }
}

TEST(Extract, DispatchAnyFramedNalWithoutCallerSelection)
{
    struct Sample
    {
        LCEVC_CodecType codec;
        std::vector<uint8_t> nal;
        int32_t result;
    };
    const Sample samples[] = {
        {LCEVC_CodecType_H264, {0x61, 0xaa}, 0},
        {LCEVC_CodecType_H265, {0x02, 0x01}, 0},
        {LCEVC_CodecType_H266, {0x00, 0x01}, 0},
        {LCEVC_CodecType_H265, {0x50, 0x01}, 0},             // suffix SEI
        {LCEVC_CodecType_H266, {0x00, 0xc1}, 0},             // suffix SEI
        {LCEVC_CodecType_H264, {0x06, 4, 1, 0xb5, 0x80}, 0}, // short foreign T.35
        {LCEVC_CodecType_H264, {0x06, 4, 3, 0xb5}, LCEVC_Extract_MalformedInput}, // truncated T.35
        {LCEVC_CodecType_H264, {0x06, 4, 6, 0xb4, 0, 0x50, 0, 0x55, 0x66, 0x80}, 1},
        {LCEVC_CodecType_H265, {0x4e, 1, 4, 6, 0xb4, 0, 0x50, 0, 0x55, 0x66, 0x80}, 1},
        {LCEVC_CodecType_H266, {0, 0xb9, 4, 6, 0xb4, 0, 0x50, 0, 0x55, 0x66, 0x80}, 1},
    };
    for (const auto& sample : samples) {
        for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
            const uint8_t width = format == LCEVC_NALFormat_AnnexB ? 3 : 1;
            const auto input = frameIteratorNal(sample.nal, format, width);
            ExtractState state{};
            state.codecType = sample.codec;
            state.nalFormat = format;
            state.data = input.data();
            state.size = static_cast<uint32_t>(input.size());
            NalUnitSpan span{};
            ASSERT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, width, false), LCEVC_NAL_FOUND);
            SCOPED_TRACE(::testing::Message() << "codec=" << sample.codec << " format=" << format
                                              << " type=" << unsigned(span.type));
            std::array<uint8_t, 4> output{0xcc, 0xcc, 0xcc, 0xcc};
            auto expected = output;
            uint32_t offset = 1;
            if (sample.result == 1) {
                expected[1] = 0x55;
                expected[2] = 0x66;
            }
            EXPECT_EQ(LCEVC_extractEnhancementFromNalSpan(&state, &span, width, LCEVC_Enhancement_Default,
                                                          output.data(), 3, &offset),
                      sample.result);
            EXPECT_EQ(offset, sample.result == 1 ? 3u : 1u);
            EXPECT_EQ(output, expected);
        }
    }
}

TEST(Extract, ClassifyFirstFramedNalAndExtractableSei)
{
    struct Sample
    {
        LCEVC_CodecType codec;
        std::vector<uint8_t> nal;
        LCEVC_NalClass kind;
    };
    // Dedicated headers: ISO/IEC 23094-2:2021, 7.3.2 (Table 6), 7.4.2.2 (Table 17).
    // Exercise matching and unrelated SEI registrations and truncated escaped payloads.
    const Sample samples[] = {
        {LCEVC_CodecType_H264, {0x61}, LCEVC_Nal_Base},
        {LCEVC_CodecType_H264, {0x79, 0xff}, LCEVC_Nal_Lcevc},
        {LCEVC_CodecType_H265, {0x7b, 0xff}, LCEVC_Nal_Lcevc},
        {LCEVC_CodecType_H266, {0x79, 0xfe}, LCEVC_Nal_Malformed},
        {LCEVC_CodecType_H264, {6, 4, 7, 0xb4, 0, 0x50, 0, 0, 3, 1, 2}, LCEVC_Nal_LcevcSei},
        {LCEVC_CodecType_H265, {0x4e, 1, 4, 5, 0xb4, 0, 0x50, 0, 0xaa}, LCEVC_Nal_LcevcSei},
        {LCEVC_CodecType_H266, {0, 0xb9, 4, 5, 0xb4, 0, 0x50, 0, 0xaa}, LCEVC_Nal_LcevcSei},
        {LCEVC_CodecType_H265, {0x50, 1, 4, 5, 0xb4, 0, 0x50, 0, 0xaa}, LCEVC_Nal_Sei},
        {LCEVC_CodecType_H266, {0, 0xc1, 5, 1, 0xaa}, LCEVC_Nal_Sei},
        {LCEVC_CodecType_H264, {6, 4, 2, 0xb5, 0x31}, LCEVC_Nal_Sei},
        {LCEVC_CodecType_H264, {6, 0xff, 1, 0, 0x80}, LCEVC_Nal_Sei},
        {LCEVC_CodecType_H264, {6, 5, 1, 0xaa, 4, 5, 0xb4, 0, 0x50, 0, 0xaa}, LCEVC_Nal_Sei},
        {LCEVC_CodecType_H264, {6, 5, 2, 0xaa}, LCEVC_Nal_Malformed},
        {LCEVC_CodecType_H264, {6, 4, 0xff}, LCEVC_Nal_Malformed},
        {LCEVC_CodecType_H264, {6, 4, 7, 0xb4, 0, 0x50, 0, 0, 3, 1}, LCEVC_Nal_Malformed},
    };
    for (const auto& sample : samples) {
        for (auto format : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
            for (uint8_t width : {uint8_t{1}, uint8_t{2}, uint8_t{4}}) {
                const uint8_t prefix = format == LCEVC_NALFormat_AnnexB && width < 3 ? 3 : width;
                const auto first = frameIteratorNal(sample.nal, format, prefix);
                const auto next = frameIteratorNal({0x79, 0xff}, format, prefix);
                const auto data = joinTestBytes(first, next);
                SCOPED_TRACE(::testing::Message()
                             << "codec=" << sample.codec << " kind=" << sample.kind
                             << " format=" << format << " width=" << unsigned(width));
                EXPECT_EQ(LCEVC_classifyNalUnit(data.data(), static_cast<uint32_t>(data.size()),
                                                format, width, sample.codec),
                          sample.kind);
            }
        }
    }
    const std::array<uint8_t, 2> shortNal{2, 0x79};
    EXPECT_EQ(LCEVC_classifyNalUnit(nullptr, 0, LCEVC_NALFormat_AnnexB, 0, LCEVC_CodecType_H264),
              LCEVC_Nal_Malformed);
    EXPECT_EQ(LCEVC_classifyNalUnit(shortNal.data(), 2, LCEVC_NALFormat_LengthPrefix, 1, LCEVC_CodecType_H264),
              LCEVC_Nal_Malformed);
    EXPECT_EQ(LCEVC_classifyNalUnit(shortNal.data(), 2, LCEVC_NALFormat_LengthPrefix, 3, LCEVC_CodecType_H264),
              LCEVC_Nal_Malformed);
}

TEST(Extract, ExplicitFramingIsIdenticalForDedicatedAndSeiCarriage)
{
    // ISO/IEC 23094-2:2021, 7.3.2 (Tables 5 and 6), 7.4.2.1 and 7.4.2.2 (Table 17).
    // Keep the inner 00 00 03 01 escape; only the outer SEI escape is removed.
    for (const uint8_t first : {uint8_t{0x79}, uint8_t{0x7b}}) {
        const std::vector<uint8_t> unit{first, 0xff, 0, 0, 3, 1};
        const std::vector<uint8_t> encoded{first, 0xff, 0, 0, 3, 3, 1, 0x80};
        // The registration ends in 00,
        // so outer escaping can start across the registration/inner-prefix boundary.
        const auto sei = joinTestBytes({6, 4, 10, 0xb4, 0, 0x50, 0}, encoded);
        const auto sei3 = joinTestBytes({6, 4, 13, 0xb4, 0, 0x50, 0, 0, 3, 0, 1}, encoded);
        const auto sei4 = joinTestBytes({6, 4, 14, 0xb4, 0, 0x50, 0, 0, 3, 0, 0, 3, 1}, encoded);
        for (const auto& nal : {unit, sei, sei3, sei4}) {
            for (auto inputFormat : {LCEVC_NALFormat_AnnexB, LCEVC_NALFormat_LengthPrefix}) {
                for (uint8_t width : {uint8_t{1}, uint8_t{2}, uint8_t{3}, uint8_t{4}}) {
                    if ((inputFormat == LCEVC_NALFormat_AnnexB && width < 3) ||
                        (inputFormat == LCEVC_NALFormat_LengthPrefix && width == 3)) {
                        continue;
                    }
                    const auto input = frameIteratorNal(nal, inputFormat, width);
                    ExtractState state{};
                    state.codecType = LCEVC_CodecType_H264;
                    state.nalFormat = inputFormat;
                    state.data = input.data();
                    state.size = static_cast<uint32_t>(input.size());
                    NalUnitSpan span{};
                    ASSERT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, width, false),
                              LCEVC_NAL_FOUND);
                    for (auto format : {LCEVC_Enhancement_Unframed, LCEVC_Enhancement_AnnexB}) {
                        const auto expected = format == LCEVC_Enhancement_Unframed
                                                  ? unit
                                                  : joinTestBytes({0, 0, 0, 1}, unit);
                        const uint32_t capacity = 1 + static_cast<uint32_t>(expected.size());
                        std::array<uint8_t, 12> output;
                        output.fill(0xcc);
                        uint32_t offset = 1;
                        EXPECT_EQ(LCEVC_extractEnhancementFromNalSpan(&state, &span, width, format,
                                                                      output.data(), capacity - 1, &offset),
                                  LCEVC_Extract_InsufficientCapacity);
                        ASSERT_EQ(offset, 1u);
                        ASSERT_EQ(LCEVC_extractEnhancementFromNalSpan(&state, &span, width, format,
                                                                      output.data(), capacity, &offset),
                                  1);
                        EXPECT_EQ(offset, capacity);
                        EXPECT_TRUE(std::equal(expected.begin(), expected.end(), output.begin() + 1));
                        EXPECT_EQ(output.front(), 0xcc);
                        EXPECT_EQ(output[capacity], 0xcc);
                    }
                }
            }
        }
    }
}

TEST(Extract, ExplicitFramingRequiresAnInnerLcevcHeader)
{
    const std::vector<uint8_t> samples[] = {
        {0x79, 0x80},
        {6, 4, 4, 0xb4, 0, 0x50, 0},
        {6, 4, 5, 0xb4, 0, 0x50, 0, 0x79},
        {6, 4, 6, 0xb4, 0, 0x50, 0, 0x79, 0x80},
        {6, 4, 7, 0xb4, 0, 0x50, 0, 0, 3, 0, 1},
    };
    for (const auto& nal : samples) {
        const auto input = frameIteratorNal(nal, LCEVC_NALFormat_LengthPrefix, 1);
        ExtractState state{};
        state.codecType = LCEVC_CodecType_H264;
        state.nalFormat = LCEVC_NALFormat_LengthPrefix;
        state.data = input.data();
        state.size = static_cast<uint32_t>(input.size());
        NalUnitSpan span{};
        ASSERT_EQ(LCEVC_extractFindNextFramedNalUnit(&state, &span, 1, false), LCEVC_NAL_FOUND);
        std::array<uint8_t, 16> output{};
        uint32_t offset = 1;
        for (auto format : {LCEVC_Enhancement_Unframed, LCEVC_Enhancement_AnnexB}) {
            EXPECT_EQ(LCEVC_extractEnhancementFromNalSpan(&state, &span, 1, format, output.data(),
                                                          static_cast<uint32_t>(output.size()), &offset),
                      LCEVC_Extract_MalformedInput);
            EXPECT_EQ(offset, 1u);
        }
        EXPECT_EQ(LCEVC_extractEnhancementFromNalSpan(&state, &span, 1, LCEVC_Enhancement_Default,
                                                      output.data(),
                                                      static_cast<uint32_t>(output.size()), &offset),
                  1);
    }
}

TEST(Extract, AccessUnitExtractsEveryEnhancementInOrder)
{
    // ISO/IEC 23094-2:2021, 7.3.2 (Tables 5 and 6), 7.4.2.2 (Table 17).
    const std::vector<uint8_t> dedicated{0x7b, 0xff, 0xaa};
    const std::vector<uint8_t> inner{0x79, 0xff, 0, 0, 3, 1};
    // Both the inner start code
    // and the inner NAL's escape byte require escaping in the outer message.
    const std::vector<uint8_t> enhancement{4, 13,   0xb4, 0, 0x50, 0, 0, 3, 0,
                                           1, 0x79, 0xff, 0, 0,    3, 3, 1};
    const std::vector<uint8_t> foreign{4, 2, 0xb5, 0x31};
    for (auto codec : {LCEVC_CodecType_H264, LCEVC_CodecType_H265, LCEVC_CodecType_H266}) {
        const std::vector<uint8_t> header = codec == LCEVC_CodecType_H264 ? std::vector<uint8_t>{6}
                                            : codec == LCEVC_CodecType_H265
                                                ? std::vector<uint8_t>{0x4e, 1}
                                                : std::vector<uint8_t>{0, 0xb9};
        for (int position : {0, 1, 2}) { // No foreign message, before enhancement, after enhancement.
            auto messages = joinTestBytes(enhancement, enhancement);
            if (position == 1)
                messages = joinTestBytes(foreign, messages);
            if (position == 2)
                messages = joinTestBytes(messages, foreign);
            const auto sei = joinTestBytes(header, joinTestBytes(messages, {0x80}));
            for (uint8_t width : {uint8_t{0}, uint8_t{1}, uint8_t{2}, uint8_t{4}}) {
                auto format = width ? LCEVC_NALFormat_LengthPrefix : LCEVC_NALFormat_AnnexB;
                const auto input = joinTestBytes(frameIteratorNal(dedicated, format, width ? width : 3),
                                                 frameIteratorNal(sei, format, width ? width : 4));
                const uint32_t size = static_cast<uint32_t>(input.size());
                for (auto framing : {LCEVC_Enhancement_Unframed, LCEVC_Enhancement_AnnexB}) {
                    LCEVC_AccessUnitInfo info{};
                    ASSERT_EQ(LCEVC_extractAccessUnit(input.data(), size, format, width, codec,
                                                      framing, nullptr, 0, nullptr, 0, &info),
                              1);
                    ASSERT_EQ(info.unitCount, 3u);
                    ASSERT_EQ(info.hasBaseData, position != 0);
                    std::vector<uint8_t> bytes(info.enhancementSize);
                    std::array<uint32_t, 3> lengths{};
                    ASSERT_EQ(LCEVC_extractAccessUnit(input.data(), size, format, width, codec,
                                                      framing, bytes.data(), info.enhancementSize,
                                                      lengths.data(), 3, &info),
                              1);
                    const uint32_t prefix = framing == LCEVC_Enhancement_AnnexB ? 4 : 0;
                    EXPECT_EQ(lengths, (std::array<uint32_t, 3>{3 + prefix, 6 + prefix, 6 + prefix}));
                    const auto a = prefix ? frameCoverageNal(dedicated, LCEVC_NALFormat_AnnexB) : dedicated;
                    const auto b = prefix ? frameCoverageNal(inner, LCEVC_NALFormat_AnnexB) : inner;
                    EXPECT_EQ(bytes, joinTestBytes(a, joinTestBytes(b, b)));
                }
            }
        }
    }
}

TEST(Extract, AccessUnitErrorsReportZeroOutput)
{
    const std::vector<uint8_t> first{3, 0x79, 0xff, 0x55};
    std::array<uint8_t, 7> bytes{};
    uint32_t length = 23;
    LCEVC_AccessUnitInfo info{55, 66, true};
    auto extract = [&](const std::vector<uint8_t>& input, uint32_t capacity, uint32_t entries) {
        return LCEVC_extractAccessUnit(input.data(), static_cast<uint32_t>(input.size()),
                                       LCEVC_NALFormat_LengthPrefix, 1, LCEVC_CodecType_H264,
                                       LCEVC_Enhancement_AnnexB, bytes.data(), capacity, &length,
                                       entries, &info);
    };
    EXPECT_EQ(extract(first, 6, 1), LCEVC_Extract_InsufficientCapacity);
    EXPECT_EQ(extract(first, 7, 0), LCEVC_Extract_InsufficientCapacity);
    const std::vector<uint8_t> tails[] = {
        {3, 0x61},
        {2, 0x79, 0xfe},
        {1, 0xe1},
        {2, 6, 0x80},
        {4, 6, 5, 2, 0x80},
        {3, 6, 5, 0},
        {5, 6, 4, 0xff, 0xff, 0x80},
        {7, 6, 5, 3, 0, 0, 1, 0x80},
        {9, 6, 4, 5, 0xb4, 0, 0x50, 0, 0x79, 0x80},
    };
    for (const auto& tail : tails) {
        EXPECT_EQ(extract(joinTestBytes(first, tail), 7, 1), LCEVC_Extract_MalformedInput);
    }
    EXPECT_EQ(info.enhancementSize, 0u);
    EXPECT_EQ(info.unitCount, 0u);
    EXPECT_FALSE(info.hasBaseData);
}

TEST(Extract, AccessUnitDistinguishesEmptyAndBaseOnly)
{
    LCEVC_AccessUnitInfo info{};
    auto measure = [&](const uint8_t* input, uint32_t size, uint8_t width) {
        return LCEVC_extractAccessUnit(input, size, LCEVC_NALFormat_LengthPrefix, width, LCEVC_CodecType_H265,
                                       LCEVC_Enhancement_Unframed, nullptr, 0, nullptr, 0, &info);
    };
    ASSERT_EQ(measure(nullptr, 0, 1), 0);
    EXPECT_FALSE(info.hasBaseData);
    EXPECT_EQ(info.enhancementSize, 0u);
    EXPECT_EQ(measure(nullptr, 1, 1), LCEVC_Extract_InvalidArgument);
    EXPECT_EQ(measure(nullptr, 0, 3), LCEVC_Extract_InvalidArgument);
    // H.265 suffix SEI, followed by a type-zero base NAL.
    const uint8_t input[] = {6, 0x50, 1, 5, 1, 0xaa, 0x80, 2, 0, 1};
    ASSERT_EQ(measure(input, sizeof(input), 1), 0);
    EXPECT_TRUE(info.hasBaseData);
    EXPECT_EQ(info.unitCount, 0u);
}

TEST(Extract, SelectedAnnexBScannerFindsBoundaryAfterExtendedSei)
{
    // Extended size 255 + 1, one prevention byte, trailing bits and a second NAL.
    constexpr uint32_t nextNal = 7 + 257 + 1;
    std::array<uint8_t, nextNal + 5> input{};
    input.fill(0x55);
    const uint8_t head[] = {0, 0, 1, 6, 5, 0xff, 1, 0, 0, 3, 1};
    const uint8_t tail[] = {0x80, 0, 0, 0, 1, 0x65};
    std::copy_n(head, sizeof(head), input.begin());
    std::copy_n(tail, sizeof(tail), input.end() - sizeof(tail));

    const uint8_t types[] = {6, 5};
    // The larger declared size exceeds the input and must fall back to scanning.
    for (uint8_t sizeByte : {uint8_t{1}, uint8_t{0xfe}}) {
        input[6] = sizeByte;
        ExtractState state = {LCEVC_CodecType_H264,
                              LCEVC_NALFormat_AnnexB,
                              types,
                              6,
                              input.data(),
                              static_cast<uint32_t>(input.size()),
                              0,
                              0,
                              2};
        NalUnitSpan span{};
        ASSERT_TRUE(LCEVC_extractFindNextNalUnit(&state, &span, true));
        EXPECT_EQ(span.size, nextNal);
        ASSERT_TRUE(LCEVC_extractFindNextNalUnit(&state, &span, true));
        EXPECT_EQ(span.type, 5);
        EXPECT_EQ(span.size, 5u);
    }
}

TEST(Extract, SelectedAnnexBScannerForwardsUseSeiLength)
{
    // The declared SEI length overlaps the next start code. Only the full scan finds it.
    const uint8_t input[] = {0, 0, 1, 6, 5, 5, 0xaa, 0, 0, 1, 0x65, 0x80};
    const uint8_t types[] = {6};
    for (bool useSeiLength : {false, true}) {
        ExtractState state = {
            LCEVC_CodecType_H264, LCEVC_NALFormat_AnnexB, types, 6, input, sizeof(input), 0, 0, 1};
        NalUnitSpan span{};
        ASSERT_TRUE(LCEVC_extractFindNextNalUnit(&state, &span, useSeiLength));
        EXPECT_EQ(span.size, useSeiLength ? sizeof(input) : 7u);
    }
}

TEST(Extract, ValidateUnframedEnhancementPayload)
{
    // ISO/IEC 23094-2:2021, 7.3.2 (Tables 5 and 6), 7.4.2.2 (Table 17) and B.2.2.
    const uint8_t escaped[] = {0x7b, 0xff, 0, 0, 3, 1};
    const uint8_t wrongType[] = {0x78, 0xff};
    const uint8_t wrongReserved[] = {0x79, 0xfe};
    const uint8_t framed[] = {0, 0, 1, 0x79, 0xff};
    const uint8_t embedded[] = {0x79, 0xff, 0, 0, 1};
    const uint8_t undelimited[] = {0x79, 0xff, 0xaa, 0x7b, 0xff};
    for (bool single : {false, true}) {
        EXPECT_FALSE(LCEVC_validateEnhancementPayload(nullptr, 0, single));
        EXPECT_FALSE(LCEVC_validateEnhancementPayload(nullptr, 2, single));
        EXPECT_FALSE(LCEVC_validateEnhancementPayload(escaped, 1, single));
        EXPECT_FALSE(LCEVC_validateEnhancementPayload(wrongType, sizeof(wrongType), single));
        EXPECT_FALSE(LCEVC_validateEnhancementPayload(wrongReserved, sizeof(wrongReserved), single));
        EXPECT_FALSE(LCEVC_validateEnhancementPayload(framed, sizeof(framed), single));
        EXPECT_TRUE(LCEVC_validateEnhancementPayload(escaped, 2, single));
        EXPECT_TRUE(LCEVC_validateEnhancementPayload(escaped, sizeof(escaped), single));
        EXPECT_TRUE(LCEVC_validateEnhancementPayload(undelimited, sizeof(undelimited), single));
        EXPECT_EQ(LCEVC_validateEnhancementPayload(embedded, sizeof(embedded), single), !single);
    }
}

TEST(Extract, ValidateRegisteredSeiUnitWithEmbeddedStartCode)
{
    // Outer SEI escaping protects the inner
    // Annex-B start code (ISO/IEC 23094-2:2021, B.2.1, Table B.1 and B.2.2).
    const uint8_t au[] = {0,    0,    1, 6, 4, 12, 0xb4, 0,    0x50, 0,
                          0x79, 0xff, 0, 0, 3, 0,  1,    0x79, 0xff, 0x80};
    uint8_t unit[8]{};
    uint32_t unitSize = 0;
    LCEVC_AccessUnitInfo info{};
    ASSERT_EQ(LCEVC_extractAccessUnit(au, sizeof(au), LCEVC_NALFormat_AnnexB, 0, LCEVC_CodecType_H264,
                                      LCEVC_Enhancement_Unframed, unit, sizeof(unit), &unitSize, 1, &info),
              1);
    ASSERT_EQ(info.unitCount, 1u);
    ASSERT_EQ(unitSize, sizeof(unit));
    EXPECT_TRUE(LCEVC_validateEnhancementPayload(unit, unitSize, false));
    EXPECT_FALSE(LCEVC_validateEnhancementPayload(unit, unitSize, true));
}

TEST(Extract, AccessUnitCapacityFailureAfterCompleteUnit)
{
    // ISO/IEC 23094-2:2021, 7.3.2 (Table 6) and 7.4.2.2 (Table 17): dedicated NAL headers.
    const uint8_t input[] = {2, 0x79, 0xff, 2, 0x7b, 0xff};
    for (bool limitBytes : {false, true}) {
        std::array<uint8_t, 4> bytes{};
        std::array<uint32_t, 2> sizes{};
        LCEVC_AccessUnitInfo info{99, 99, true};
        EXPECT_EQ(LCEVC_extractAccessUnit(input, sizeof(input), LCEVC_NALFormat_LengthPrefix, 1,
                                          LCEVC_CodecType_H264, LCEVC_Enhancement_Unframed, bytes.data(),
                                          limitBytes ? 2 : 4, sizes.data(), limitBytes ? 2 : 1, &info),
                  LCEVC_Extract_InsufficientCapacity);
        EXPECT_EQ(info.enhancementSize, 0u);
        EXPECT_EQ(info.unitCount, 0u);
        EXPECT_FALSE(info.hasBaseData);
        if (limitBytes) {
            EXPECT_EQ(bytes[2], 0);
            EXPECT_EQ(bytes[3], 0);
        } else {
            EXPECT_EQ(sizes[1], 0u);
        }
    }
}
