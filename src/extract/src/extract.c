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

/* This module is written in C to support integrations that require a C interface.
 * Sharing this implementation reduces duplication and the risk of errors in NAL parsing.
 */
#include <LCEVC/build_config.h>
#include <LCEVC/extract/extract.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Number of different NAL types to search for in a block of ES data
 */
#define kNumNalTypes 3

/* Number of different IDR NAL types to search for in block of ES data
 */
#define kNumIDRNalTypes 4

/* Number of bytes of the length prefix, as in ISO/IEC 14496-15
 * lengthSizeMinusOne (+1) from the track sample entry DecoderConfigurationRecord
 */
#define kLengthPrefixSize 4

/* Base-codec NAL types inspected for embedded metadata.
 */
#define H264_NAL_UNIT_TYPE_SEI 6
#define H265_NAL_UNIT_TYPE_PREFIX_SEI 39
#define H266_NAL_UNIT_TYPE_PREFIX_SEI 23

/* The next three pairs are base-codec readings of the LCEVC headers 79 FF and 7B FF
 * (ISO/IEC 23094-2:2021, 7.3.2, Table 6 and 7.4.2.2, Table 17). The interleaved
 * carriage method places these headers directly in the base elementary stream.
 * H.264 reads bits 0-4 of the first byte.
 */
#define H264_NAL_UNIT_TYPE_LCEVC_NON_IDR 25
#define H264_NAL_UNIT_TYPE_LCEVC_IDR 27

/* LCEVC nalu types as read by an H265 parser on bits 1,2,3,4,5,6
 */
#define H265_NAL_UNIT_TYPE_LCEVC_NON_IDR 60
#define H265_NAL_UNIT_TYPE_LCEVC_IDR 61

/* LCEVC nalu types as read by an H266 parser on bits 3,4,5,6,7 of the 2nd byte
 */
#define H266_NAL_UNIT_TYPE_LCEVC_NON_IDR 31
#define H266_NAL_UNIT_TYPE_LCEVC_IDR 31

/* Base IDR NAL types for keyframe detection
 */
#define H264_NAL_UNIT_TYPE_IDR 5

#define H265_NAL_UNIT_TYPE_IDR_W_RADL 19
#define H265_NAL_UNIT_TYPE_IDR_N_LP 20
#define H265_NAL_UNIT_TYPE_CRA 21

#define H266_NAL_UNIT_TYPE_IDR_W_RADL 7
#define H266_NAL_UNIT_TYPE_IDR_N_LP 8
#define H266_NAL_UNIT_TYPE_CRA 9
#define H266_NAL_UNIT_TYPE_GDR 10

/* Possible NAL types for each sort of MPEG elementary stream
 */
static const uint8_t kNalTypes[][kNumNalTypes] = {
    {0}, /* LCEVC_CodecType_Unknown */
    {H264_NAL_UNIT_TYPE_SEI, H264_NAL_UNIT_TYPE_LCEVC_NON_IDR,
     H264_NAL_UNIT_TYPE_LCEVC_IDR}, /* LCEVC_CodecType_H264 */
    {H265_NAL_UNIT_TYPE_PREFIX_SEI, H265_NAL_UNIT_TYPE_LCEVC_NON_IDR, H265_NAL_UNIT_TYPE_LCEVC_IDR}, /* LCEVC_CodecType_H265 */
    {H266_NAL_UNIT_TYPE_PREFIX_SEI, H266_NAL_UNIT_TYPE_LCEVC_NON_IDR, H266_NAL_UNIT_TYPE_LCEVC_IDR}, /* LCEVC_CodecType_H266 */
};

/* The interesting SEI NAL type for each sort of MPEG elementary stream
 */
static const uint8_t kNalTypesSEI[] = {
    0,                             /* LCEVC_CodecType_Unknown */
    H264_NAL_UNIT_TYPE_SEI,        /* LCEVC_CodecType_H264 */
    H265_NAL_UNIT_TYPE_PREFIX_SEI, /* LCEVC_CodecType_H265 */
    H266_NAL_UNIT_TYPE_PREFIX_SEI, /* LCEVC_CodecType_H266 */
};

/* The NAL types for base keyframes
 */
static const uint8_t kNalTypesBaseIDR[][4] = {{0}, /* LCEVC_CodecType_Unknown */
                                              {H264_NAL_UNIT_TYPE_IDR}, /* LCEVC_CodecType_H264 */
                                              {H265_NAL_UNIT_TYPE_IDR_W_RADL, H265_NAL_UNIT_TYPE_IDR_N_LP,
                                               H265_NAL_UNIT_TYPE_CRA}, /* LCEVC_CodecType_H265 */
                                              {H266_NAL_UNIT_TYPE_IDR_W_RADL, H266_NAL_UNIT_TYPE_IDR_N_LP,
                                               H266_NAL_UNIT_TYPE_CRA, H266_NAL_UNIT_TYPE_GDR}};

/* The extractor checks SEI payload type 4 (registered ITU-T T.35 user data).
 */
static const uint8_t kSeiPayloadTypeUserDataRegisteredItuTt35 = 0x04;

/* Registration octets the extractor matches at the start of the SEI message payload.
 */
static const uint8_t kITU[4] = {0xb4, 0x00, 0x50, 0x00};

/* ISO/IEC 23094-2:2021, B.2.1, Table B.1: zero_byte and start_code_prefix_one_3bytes. */
static const uint8_t kAnnexBStartCode[] = {0, 0, 0, 1};

typedef struct AccessUnitOutput
{
    uint8_t* data;
    uint32_t capacity;
    uint32_t* unitSizes;
    uint32_t unitCapacity;
    LCEVC_EnhancementFormat format;
    LCEVC_AccessUnitInfo info;
} AccessUnitOutput;

typedef struct SeiReader
{
    const uint8_t* data;
    uint32_t remaining;
    uint32_t zeros;
} SeiReader;

/* Remove emulation-prevention bytes from the outer SEI message.
 * The enclosed LCEVC NAL has its own escaping under ISO/IEC 23094-2:2021,
 * 7.3.2 (Table 5) and 7.4.2.1. Carry the zero count across fields and message boundaries.
 * skip counts decoded leading bytes to omit from dst. The return count includes them.
 */
static uint32_t readSeiBytes(SeiReader* reader, uint8_t* dst, uint32_t size, uint32_t skip)
{
    uint32_t written = 0;
    while (reader->remaining && written < size) {
        const uint8_t byte = *reader->data++;
        reader->remaining--;
        if (reader->zeros == 2 && byte == 3) {
            reader->zeros = 0;
            continue;
        }
        if (dst != NULL && written >= skip) {
            dst[written - skip] = byte;
        }
        written++;
        if (byte != 0) {
            reader->zeros = 0;
        } else if (reader->zeros < 2) {
            reader->zeros++;
        }
    }
    return written;
}

static bool isSupportedCodec(LCEVC_CodecType codecType)
{
    return codecType >= LCEVC_CodecType_H264 && codecType <= LCEVC_CodecType_H266;
}

/* Prefix width from the ISO/IEC 14496-15 decoder configuration record. */
static bool isValidLengthPrefixSize(LCEVC_NALFormat format, uint8_t prefixSize)
{
    return format == LCEVC_NALFormat_AnnexB || (format == LCEVC_NALFormat_LengthPrefix &&
                                                (prefixSize == 1 || prefixSize == 2 || prefixSize == 4));
}

/* Read a big-endian length after the caller has checked the width and available bytes. */
static uint32_t readNalLength(const uint8_t* data, uint8_t width)
{
    uint32_t length = 0;
    for (uint8_t i = 0; i < width; i++) {
        length = (length << 8) | data[i];
    }
    return length;
}

/* ISO/IEC 23094-2:2021, B.2.1 (Table B.1) and B.2.2: count the optional
 * zero_byte together with the three-byte start code prefix. */
static uint8_t annexBPrefixSize(const uint8_t* data, uint32_t size)
{
    if (size >= 4 && data[0] == 0 && data[1] == 0 && data[2] == 0 && data[3] == 1) {
        return 4;
    }
    if (size >= 3 && data[0] == 0 && data[1] == 0 && data[2] == 1) {
        return 3;
    }
    return 0;
}

/* ISO/IEC 23094-2:2021, B.2.1 (Table B.1) and B.2.2. Return size if no prefix follows. */
static uint32_t nextAnnexBPrefix(const uint8_t* data, uint32_t size, uint32_t start)
{
    for (uint32_t i = start; size - i >= 3; i++) {
        if (annexBPrefixSize(data + i, size - i) != 0) {
            return i;
        }
    }
    return size;
}

/* Read only the bits identifying the NAL type; the caller checks header bounds. */
static uint8_t readNalUnitType(LCEVC_CodecType codecType, const uint8_t* header)
{
    switch (codecType) {
        case LCEVC_CodecType_H264: return header[0] & 0x1F;
        case LCEVC_CodecType_H265: return (header[0] >> 1) & 0x3F;
        case LCEVC_CodecType_H266: return header[1] >> 3;
        default: return 0;
    }
}

/* The codec table stores the base-codec interpretations of the LCEVC non-IDR and IDR
 * headers defined in ISO/IEC 23094-2:2021, 7.3.2 (Table 6) and 7.4.2.2 (Table 17). */
static bool isDedicatedLcevcType(LCEVC_CodecType codecType, uint8_t type)
{
    return type == kNalTypes[codecType][1] || type == kNalTypes[codecType][2];
}

static bool validDedicatedHeader(const uint8_t* header, uint32_t size)
{
    // ISO/IEC 23094-2:2021, 7.3.2 (Table 6) and 7.4.2.2 (Table 17): fixed bits, type 28/29,
    // and all nine reserved bits must form 79 FF or 7B FF.
    // Interpreted as VVC, header[0] & 0x3F is nuh_layer_id: 0x79 gives 57
    // (non-IDR), and 0x7B gives 59 (IDR). These exact-byte checks also require
    // forbidden_zero_bit = 0 and nuh_reserved_zero_bit = 1 in header byte 0.
    return header != NULL && size >= 2 && (header[0] == 0x79 || header[0] == 0x7b) && header[1] == 0xff;
}

/* Read an SEI type or size by summing its 0xff extension bytes and final byte. */
static bool readSeiField(SeiReader* reader, uint32_t* value)
{
    uint8_t byte = 0;
    *value = 0;
    do {
        if (readSeiBytes(reader, &byte, 1, 0) != 1 || *value > UINT32_MAX - byte) {
            return false;
        }
        *value += byte;
    } while (byte == 0xff);
    return true;
}

/* Leave the reader at the message body, or after a matching registration. */
static LCEVC_NalClass inspectSei(SeiReader* reader, bool supportsLcevc, uint32_t* size)
{
    uint32_t type = 0;
    if (!readSeiField(reader, &type) || !readSeiField(reader, size) || *size > reader->remaining ||
        (type == kSeiPayloadTypeUserDataRegisteredItuTt35 && *size == 0)) {
        return LCEVC_Nal_Malformed;
    }
    if (supportsLcevc && type == kSeiPayloadTypeUserDataRegisteredItuTt35 && *size >= sizeof(kITU)) {
        // Inspect the registration before treating the remaining bytes as enhancement data.
        SeiReader probe = *reader;
        uint8_t id[sizeof(kITU)] = {0};
        if (readSeiBytes(&probe, id, sizeof(id), 0) != sizeof(id)) {
            return LCEVC_Nal_Malformed;
        }
        if (memcmp(id, kITU, sizeof(id)) == 0) {
            *reader = probe;
            *size -= (uint32_t)sizeof(kITU);
            return LCEVC_Nal_LcevcSei;
        }
    }
    return LCEVC_Nal_Sei;
}

static int32_t appendSeiEnhancement(SeiReader* reader, uint32_t size, LCEVC_EnhancementFormat format,
                                    uint8_t* outputData, uint32_t outputCapacity, uint32_t* outputOffset)
{
    uint32_t skip = 0;
    if (format != LCEVC_Enhancement_Default) {
        // Decode enough bytes for the optional inner start code and two-byte header.
        uint8_t head[6] = {0};
        SeiReader probe = *reader;
        const uint32_t probeSize = size < sizeof(head) ? size : (uint32_t)sizeof(head);
        const uint32_t count = readSeiBytes(&probe, head, probeSize, 0);
        skip = annexBPrefixSize(head, count);
        if (!validDedicatedHeader(head + skip, count - skip)) {
            return LCEVC_Extract_MalformedInput;
        }
    }

    const uint32_t prefix = format == LCEVC_Enhancement_AnnexB ? (uint32_t)sizeof(kAnnexBStartCode) : 0;
    const uint32_t available = outputCapacity - *outputOffset;
    if (prefix > available || size - skip > available - prefix) {
        return LCEVC_Extract_InsufficientCapacity;
    }
    uint8_t* dest = outputData ? outputData + *outputOffset : NULL;
    // The registration ends in zero; keep the reader’s zero count when decoding the payload.
    if (readSeiBytes(reader, dest ? dest + prefix : NULL, size, skip) != size) {
        return LCEVC_Extract_MalformedInput;
    }
    if (dest) {
        memcpy(dest, kAnnexBStartCode, prefix);
    }
    *outputOffset += prefix + (size - skip);
    return 1;
}

static int32_t extractEnhancementFromSei(const NalUnitSpan* span, LCEVC_EnhancementFormat format,
                                         uint8_t* outputData, uint32_t outputCapacity, uint32_t* outputOffset)
{
    if (span->payloadSize && span->payload[0] != kSeiPayloadTypeUserDataRegisteredItuTt35) {
        return 0;
    }
    SeiReader reader = {span->payload, span->payloadSize, 0};
    uint32_t size = 0;
    LCEVC_NalClass kind = inspectSei(&reader, true, &size);
    if (kind == LCEVC_Nal_Sei) {
        return 0;
    }
    if (kind == LCEVC_Nal_Malformed) {
        return LCEVC_Extract_MalformedInput;
    }
    return appendSeiEnhancement(&reader, size, format, outputData, outputCapacity, outputOffset);
}

static bool isSuffixSei(LCEVC_CodecType codec, uint8_t type)
{
    return (codec == LCEVC_CodecType_H265 && type == 40) || (codec == LCEVC_CodecType_H266 && type == 24);
}

/* Extract a dedicated LCEVC NAL unit (IDR or non-IDR).
 * Return 1 when extracted, or a negative LCEVC_ExtractError.
 */
static int32_t extractEnhancementFromLcevcNal(const NalUnitSpan* span, LCEVC_NALFormat nalFormat,
                                              uint8_t lengthPrefixSize,
                                              LCEVC_EnhancementFormat format, uint8_t* outputData,
                                              uint32_t outputCapacity, uint32_t* outputOffset)
{
    uint32_t skip = 0;
    uint32_t prefix = 0;

    if (format != LCEVC_Enhancement_Default || nalFormat == LCEVC_NALFormat_LengthPrefix) {
        skip = nalFormat == LCEVC_NALFormat_LengthPrefix ? lengthPrefixSize
                                                         : annexBPrefixSize(span->data, span->size);
        if (skip == 0 || skip > span->size) {
            return LCEVC_Extract_MalformedInput;
        }
        if (format != LCEVC_Enhancement_Default &&
            !validDedicatedHeader(span->data + skip, span->size - skip)) {
            return LCEVC_Extract_MalformedInput;
        }
        if (format != LCEVC_Enhancement_Unframed) {
            prefix = (uint32_t)sizeof(kAnnexBStartCode);
        }
    }
    const uint32_t available = outputCapacity - *outputOffset;
    const uint32_t size = span->size - skip;
    if (prefix > available || size > available - prefix) {
        return LCEVC_Extract_InsufficientCapacity;
    }
    if (outputData) {
        uint8_t* dest = outputData + *outputOffset;
        memcpy(dest, kAnnexBStartCode, prefix);
        memcpy(dest + prefix, span->data + skip, size);
    }
    *outputOffset += prefix + size;
    return 1;
}

static bool recordEnhancement(AccessUnitOutput* out, uint32_t start)
{
    if (out->unitSizes) {
        if (out->info.unitCount >= out->unitCapacity) {
            return false;
        }
        out->unitSizes[out->info.unitCount] = out->info.enhancementSize - start;
    }
    out->info.unitCount++;
    return true;
}

/* Check emulation-prevention bytes in the outer SEI message.
 * The inner LCEVC stream has its own escaping under ISO/IEC 23094-2:2021,
 * 7.3.2 (Table 5) and 7.4.2.1. */
static bool validSeiEscaping(const uint8_t* data, uint32_t size)
{
    unsigned zeros = 0;
    for (uint32_t i = 0; i < size; i++) {
        uint8_t byte = data[i];
        if (zeros == 2 && (byte < 3 || (byte == 3 && (size - i < 2 || data[i + 1] > 3)))) {
            return false;
        }
        zeros = byte == 0 ? zeros + 1 : 0;
    }
    return true;
}

static int32_t scanAccessUnitSei(const NalUnitSpan* span, bool annexB, bool supportsLcevc,
                                 AccessUnitOutput* out)
{
    uint32_t size = span->payloadSize;
    // Annex-B trailing_zero_8bits are outside the NAL (ISO/IEC 23094-2:2021, B.2.1,
    // Table B.1). The SEI RBSP ends in a trailing 0x80 byte after the final
    // byte-aligned message. Exclude that byte from all message bounds.
    if (annexB) {
        while (size && span->payload[size - 1] == 0) {
            size--;
        }
    }
    if (size < 2 || span->payload[size - 1] != 0x80 || !validSeiEscaping(span->payload, size)) {
        return LCEVC_Extract_MalformedInput;
    }
    SeiReader reader = {span->payload, size - 1, 0};
    while (reader.remaining) {
        uint32_t bodySize = 0;
        LCEVC_NalClass kind = inspectSei(&reader, supportsLcevc, &bodySize);
        if (kind == LCEVC_Nal_Malformed) {
            return LCEVC_Extract_MalformedInput;
        }
        if (kind == LCEVC_Nal_LcevcSei) {
            uint32_t start = out->info.enhancementSize;
            const int32_t status = appendSeiEnhancement(&reader, bodySize, out->format, out->data,
                                                        out->capacity, &out->info.enhancementSize);
            if (status < 0) {
                return status;
            }
            if (!recordEnhancement(out, start)) {
                return LCEVC_Extract_InsufficientCapacity;
            }
        } else {
            if (readSeiBytes(&reader, NULL, bodySize, 0) != bodySize) {
                return LCEVC_Extract_MalformedInput;
            }
            out->info.hasBaseData = true;
        }
    }
    return 0;
}

static int32_t scanAccessUnit(ExtractState state, uint8_t width, AccessUnitOutput* out)
{
    LCEVC_NalScanResult result = LCEVC_END_OF_INPUT;
    NalUnitSpan span = {0};
    while ((result = LCEVC_extractFindNextFramedNalUnit(&state, &span, width, false)) == LCEVC_NAL_FOUND) {
        if (isDedicatedLcevcType(state.codecType, span.type)) {
            uint32_t start = out->info.enhancementSize;
            const int32_t status =
                extractEnhancementFromLcevcNal(&span, state.nalFormat, width, out->format,
                                               out->data, out->capacity, &out->info.enhancementSize);
            if (status < 0) {
                return status;
            }
            if (!recordEnhancement(out, start)) {
                return LCEVC_Extract_InsufficientCapacity;
            }
            continue;
        }
        const uint8_t* header = span.payload - LCEVC_extractGetNalUnitHeaderSize(&state, span.type);
        if ((header[0] & 0x80) || (state.codecType != LCEVC_CodecType_H264 && (header[1] & 7) == 0) ||
            (state.codecType == LCEVC_CodecType_H266 && (header[0] & 0x40))) {
            return LCEVC_Extract_MalformedInput;
        }
        const bool supported = span.type == kNalTypesSEI[state.codecType];
        if (supported || isSuffixSei(state.codecType, span.type)) {
            const int32_t status =
                scanAccessUnitSei(&span, state.nalFormat == LCEVC_NALFormat_AnnexB, supported, out);
            if (status < 0) {
                return status;
            }
        } else {
            out->info.hasBaseData = true;
        }
    }
    return result == LCEVC_END_OF_INPUT ? 0 : LCEVC_Extract_MalformedInput;
}

bool LCEVC_identifyLcevcNalUnit(const uint8_t* nalData, uint32_t nalSize, LCEVC_NALFormat nalFormat,
                                uint8_t lengthPrefixSize, LCEVC_CodecType codecType, bool* isLcevc,
                                bool* isIdr)
{
    if (isLcevc != NULL) {
        *isLcevc = false;
    }
    if (isIdr != NULL) {
        *isIdr = false;
    }
    ExtractState state = {.codecType = codecType, .nalFormat = nalFormat, .data = nalData, .size = nalSize};
    NalUnitSpan span = {0};
    if (LCEVC_extractFindNextFramedNalUnit(&state, &span, lengthPrefixSize, false) != LCEVC_NAL_FOUND) {
        return true;
    }
    const uint8_t type = span.type;
    const bool lcevc = isDedicatedLcevcType(codecType, type);
    // The scanner has checked that a dedicated NAL has a complete two-byte header.
    if (lcevc && !validDedicatedHeader(span.payload - 2, 2)) {
        return true;
    }
    if (isIdr != NULL) {
        if (lcevc) {
            // ISO/IEC 23094-2:2021, 7.3.2 (Table 6) and 7.4.2.2 (Table 17): LCEVC type 29 is IDR.
            // Both LCEVC headers have VVC nal_unit_type 31 in header byte 1.
            // Determine IDR status from the LCEVC nal_unit_type in header byte 0.
            // For the validated headers above, this is equivalent to checking
            // the VVC nuh_layer_id (header[0] & 0x3F) for 59 rather than 57.
            *isIdr = ((span.payload[-2] >> 1) & 0x1F) == 29;
        } else {
            switch (codecType) {
                case LCEVC_CodecType_H264: *isIdr = type == H264_NAL_UNIT_TYPE_IDR; break;
                case LCEVC_CodecType_H265:
                    *isIdr = type == H265_NAL_UNIT_TYPE_IDR_W_RADL || type == H265_NAL_UNIT_TYPE_IDR_N_LP;
                    break;
                case LCEVC_CodecType_H266:
                    *isIdr = type == H266_NAL_UNIT_TYPE_IDR_W_RADL || type == H266_NAL_UNIT_TYPE_IDR_N_LP;
                    break;
                default: break;
            }
        }
    }
    if (isLcevc != NULL) {
        *isLcevc = lcevc;
    }
    return false;
}

LCEVC_NalClass LCEVC_classifyNalUnit(const uint8_t* nalData, uint32_t nalSize, LCEVC_NALFormat nalFormat,
                                     uint8_t lengthPrefixSize, LCEVC_CodecType codecType)
{
    ExtractState state = {.codecType = codecType, .nalFormat = nalFormat, .data = nalData, .size = nalSize};
    NalUnitSpan span = {0};
    if (LCEVC_extractFindNextFramedNalUnit(&state, &span, lengthPrefixSize, false) != LCEVC_NAL_FOUND) {
        return LCEVC_Nal_Malformed;
    }
    if (isDedicatedLcevcType(codecType, span.type)) {
        // The iterator has already bounded the two-byte dedicated header.
        return validDedicatedHeader(span.payload - 2, 2) ? LCEVC_Nal_Lcevc : LCEVC_Nal_Malformed;
    }
    const bool supported = span.type == kNalTypesSEI[codecType];
    if (supported || isSuffixSei(codecType, span.type)) {
        SeiReader reader = {span.payload, span.payloadSize, 0};
        uint32_t size = 0;
        LCEVC_NalClass kind = inspectSei(&reader, supported, &size);
        if (kind == LCEVC_Nal_Malformed) {
            return kind;
        }
        if (readSeiBytes(&reader, NULL, size, 0) != size) {
            return LCEVC_Nal_Malformed;
        }
        return kind;
    }
    return LCEVC_Nal_Base;
}

bool LCEVC_extractSearchForBaseKeyframe(const uint8_t* data, const uint32_t size,
                                        const LCEVC_NALFormat nalFormat,
                                        const LCEVC_CodecType codecType, bool useSeiLength)
{
    // Basically do the same thing as the extract functions, but just to find base NALs.
    ExtractState state = {codecType, nalFormat,      kNalTypesBaseIDR[codecType], 0, data, size, 0,
                          0,         kNumIDRNalTypes};

    NalUnitSpan nalSpan = {0};
    while (LCEVC_extractFindNextNalUnit(&state, &nalSpan, useSeiLength)) {
        if (nalSpan.type == 0) {
            continue;
        }

        // If we get here, we've found the nal unit we're interested in - so we're on a key frame.
        return true;
    }

    return false;
}

/* Dedicated LCEVC headers occupy 16 bits (ISO/IEC 23094-2:2021, 7.3.2, Table 6). */
uint8_t LCEVC_extractGetNalUnitHeaderSize(const ExtractState* state, uint8_t nalType)
{
    return (state->codecType == LCEVC_CodecType_H266 || state->codecType == LCEVC_CodecType_H265 ||
            (state->codecType == LCEVC_CodecType_H264 &&
             (nalType == H264_NAL_UNIT_TYPE_LCEVC_NON_IDR || nalType == H264_NAL_UNIT_TYPE_LCEVC_IDR)))
               ? 2
               : 1;
}

LCEVC_NalScanResult LCEVC_extractFindNextFramedNalUnit(ExtractState* state, NalUnitSpan* nalSpan,
                                                       uint8_t lengthPrefixSize, bool useSeiLength)
{
    if (nalSpan == NULL) {
        return LCEVC_MALFORMED_INPUT;
    }
    *nalSpan = (NalUnitSpan){0};
    if (state == NULL || !isSupportedCodec(state->codecType) || state->offset > state->size ||
        (state->data == NULL && state->size != 0)) {
        return LCEVC_MALFORMED_INPUT;
    }
    if (!isValidLengthPrefixSize(state->nalFormat, lengthPrefixSize)) {
        return LCEVC_MALFORMED_INPUT;
    }
    if (state->offset == state->size) {
        return LCEVC_END_OF_INPUT;
    }

    const uint8_t* data = state->data + state->offset;
    const uint32_t remaining = state->size - state->offset;
    uint32_t prefixSize = 0;
    uint32_t nalSize = 0;
    if (state->nalFormat == LCEVC_NALFormat_LengthPrefix) {
        prefixSize = lengthPrefixSize;
        if (remaining < prefixSize) {
            return LCEVC_MALFORMED_INPUT;
        }
        nalSize = readNalLength(data, lengthPrefixSize);
        if (nalSize > remaining - prefixSize) {
            return LCEVC_MALFORMED_INPUT;
        }
    } else {
        prefixSize = annexBPrefixSize(data, remaining);
        if (prefixSize == 0) {
            return LCEVC_MALFORMED_INPUT;
        }
        nalSize = remaining - prefixSize;
        uint32_t start = prefixSize;
        const uint32_t headerSize = state->codecType == LCEVC_CodecType_H264 ? 1 : 2;
        if (useSeiLength && nalSize >= headerSize &&
            readNalUnitType(state->codecType, data + start) == kNalTypesSEI[state->codecType]) {
            SeiReader reader = {data + start + headerSize, nalSize - headerSize, 0};
            uint32_t type = 0;
            uint32_t size = 0;
            // Start the Annex-B start-code search at the first message body plus its declared
            // payload size. That size excludes emulation-prevention bytes inserted into the NAL,
            // so the search may resume inside the encoded payload. Later messages are scanned
            // normally. Keep the original search position if either field is incomplete or
            // the size is zero or leaves no room for the trailing bits.
            if (readSeiField(&reader, &type) && readSeiField(&reader, &size) && size > 0 &&
                size < reader.remaining) {
                start = remaining - reader.remaining + size;
            }
        }
        nalSize = nextAnnexBPrefix(data, remaining, start) - prefixSize;
    }

    const uint8_t minimumHeaderSize = state->codecType == LCEVC_CodecType_H264 ? 1 : 2;
    if (nalSize < minimumHeaderSize) {
        return LCEVC_MALFORMED_INPUT;
    }
    const uint8_t type = readNalUnitType(state->codecType, data + prefixSize);
    const uint8_t headerSize = LCEVC_extractGetNalUnitHeaderSize(state, type);
    if (nalSize < headerSize) {
        return LCEVC_MALFORMED_INPUT;
    }
    nalSpan->data = data;
    nalSpan->size = prefixSize + nalSize;
    nalSpan->type = type;
    nalSpan->payload = data + prefixSize + headerSize;
    nalSpan->payloadSize = nalSize - headerSize;
    state->offset += nalSpan->size;
    return LCEVC_NAL_FOUND;
}

/* Legacy selection wrapper: both framing formats skip unselected NALs. */
bool LCEVC_extractFindNextNalUnit(ExtractState* state, NalUnitSpan* nalSpan, bool useSeiLength)
{
    if (nalSpan == NULL) {
        return false;
    }
    *nalSpan = (NalUnitSpan){0};
    if (state == NULL || state->nalTypes == NULL || state->numNalTypes == 0) {
        return false;
    }
    // Preserve the legacy Annex-B search for a start code after leading unframed bytes.
    if (state->nalFormat == LCEVC_NALFormat_AnnexB && state->data != NULL) {
        while (state->offset < state->size &&
               annexBPrefixSize(state->data + state->offset, state->size - state->offset) == 0) {
            state->offset++;
        }
    }
    while (LCEVC_extractFindNextFramedNalUnit(state, nalSpan, kLengthPrefixSize, useSeiLength) ==
           LCEVC_NAL_FOUND) {
        if (memchr(state->nalTypes, nalSpan->type, state->numNalTypes)) {
            return true;
        }
    }
    return false;
}

/* Edit out previously found NAL unit from AU data
 */
bool LCEVC_extractRemoveNalUnit(ExtractState* state, const NalUnitSpan* nalSpan, uint8_t* data, bool allowOffset)
{
    if (data == NULL || data != state->data) {
        return false;
    }
    // Check that the span lies within the scanned input.
    if ((state->data > nalSpan->data) || ((state->data + state->size) < (nalSpan->data + nalSpan->size)) ||
        ((nalSpan->data + nalSpan->size) > (state->data + state->offset))) {
        return false;
    }

    if (allowOffset && nalSpan->data == state->data) {
        // Report the new buffer start without moving the remaining bytes.
        state->data += nalSpan->size;
        state->strippedOffset += nalSpan->size;
    } else {
        // Move following data down
        const uint32_t nalOffset = (uint32_t)(nalSpan->data - state->data);
        const uint32_t followingSize = state->size - nalOffset - nalSpan->size;
        memmove(data + nalOffset, data + nalOffset + nalSpan->size, followingSize);
    }

    // Adjust offset and size
    state->offset -= nalSpan->size;
    state->size -= nalSpan->size;

    return true;
}

/* Dispatch any scanner-produced span using the codec-specific NAL types. */
int32_t LCEVC_extractEnhancementFromNalSpan(const ExtractState* state, const NalUnitSpan* nalSpan,
                                            uint8_t lengthPrefixSize,
                                            LCEVC_EnhancementFormat outputFormat, uint8_t* outputData,
                                            uint32_t outputCapacity, uint32_t* outputOffset)
{
    if (state == NULL || nalSpan == NULL || outputData == NULL || outputOffset == NULL ||
        *outputOffset > outputCapacity || !isSupportedCodec(state->codecType)) {
        return LCEVC_Extract_InvalidArgument;
    }
    if ((outputFormat != LCEVC_Enhancement_Default && outputFormat != LCEVC_Enhancement_Unframed &&
         outputFormat != LCEVC_Enhancement_AnnexB) ||
        !isValidLengthPrefixSize(state->nalFormat, lengthPrefixSize)) {
        return LCEVC_Extract_InvalidArgument;
    }

    if (nalSpan->type == kNalTypesSEI[state->codecType]) {
        return extractEnhancementFromSei(nalSpan, outputFormat, outputData, outputCapacity, outputOffset);
    }
    if (!isDedicatedLcevcType(state->codecType, nalSpan->type)) {
        return 0;
    }
    return extractEnhancementFromLcevcNal(nalSpan, state->nalFormat, lengthPrefixSize, outputFormat,
                                          outputData, outputCapacity, outputOffset);
}

bool LCEVC_validateEnhancementPayload(const uint8_t* data, uint32_t size, bool requireSingleNal)
{
    // ISO/IEC 23094-2:2021, 7.3.2 (Tables 5 and 6) and 7.4.2.2 (Table 17).
    if (!validDedicatedHeader(data, size)) {
        return false;
    }
    return !requireSingleNal || nextAnnexBPrefix(data, size, 2) == size;
}

int32_t LCEVC_extractAccessUnit(const uint8_t* nalData, uint32_t nalSize, LCEVC_NALFormat nalFormat,
                                uint8_t lengthPrefixSize, LCEVC_CodecType codecType,
                                LCEVC_EnhancementFormat outputFormat, uint8_t* outputData,
                                uint32_t outputCapacity, uint32_t* unitSizes, uint32_t unitCapacity,
                                LCEVC_AccessUnitInfo* info)
{
    if (!info) {
        return LCEVC_Extract_InvalidArgument;
    }
    *info = (LCEVC_AccessUnitInfo){0};
    if ((!nalData && nalSize) || !isSupportedCodec(codecType) ||
        !isValidLengthPrefixSize(nalFormat, lengthPrefixSize) || (!outputData && outputCapacity) ||
        (!unitSizes && unitCapacity) ||
        (outputFormat != LCEVC_Enhancement_Unframed && outputFormat != LCEVC_Enhancement_AnnexB)) {
        return LCEVC_Extract_InvalidArgument;
    }
    ExtractState state = {.codecType = codecType, .nalFormat = nalFormat, .data = nalData, .size = nalSize};
    AccessUnitOutput out = {.data = outputData,
                            .capacity = outputData ? outputCapacity : UINT32_MAX,
                            .unitSizes = unitSizes,
                            .unitCapacity = unitCapacity,
                            .format = outputFormat};
    const int32_t status = scanAccessUnit(state, lengthPrefixSize, &out);
    if (status < 0) {
        return status;
    }
    *info = out.info;
    return info->unitCount ? 1 : 0;
}

/* The code below is the main external API and the static functions they call directly.*/

/* Extract enhancement without modifying the input buffer. */
static int32_t extractEnhancementFromNAL(const uint8_t* constData, uint32_t dataSize,
                                         LCEVC_NALFormat nalFormat, LCEVC_CodecType codecType,
                                         uint8_t* outputData, uint32_t outputCapacity, uint32_t* outputSize)
{
    // Basic check to ensure we have the required values
    if (constData == NULL) {
        return 0; // not an error, no LCEVC data if no data to search
    }

    if ((outputData == NULL) || (outputSize == NULL) || ((int32_t)(codecType) < 0) ||
        ((size_t)(codecType) >= sizeof(kNalTypes) / sizeof(kNalTypes[0]))) {
        return -1;
    }

    uint32_t outputOffset = 0;
    int32_t foundLcevcCount = 0;
    ExtractState state = {
        codecType, nalFormat, kNalTypes[codecType], kNalTypesSEI[codecType], constData, dataSize,
        0,         0,         kNumNalTypes};

    NalUnitSpan nalSpan = {0};

    while (LCEVC_extractFindNextNalUnit(&state, &nalSpan, false)) {
        const int32_t result = LCEVC_extractEnhancementFromNalSpan(
            &state, &nalSpan, 4, LCEVC_Enhancement_Default, outputData, outputCapacity, &outputOffset);
        if (result < 0) {
            return -1;
        }
        if (result == 0) {
            continue;
        }

        // Stop at the first LCEVC NAL unit found
        foundLcevcCount++;
        break;
    }

    *outputSize = outputOffset;

    return foundLcevcCount;
}

/* Extract enhancement and remove it from the writable input buffer. */
static int32_t extractAndRemoveEnhancementFromNAL(uint8_t* data, uint32_t dataSize, LCEVC_NALFormat nalFormat,
                                                  LCEVC_CodecType codecType, uint8_t* outputData,
                                                  uint32_t outputCapacity, uint32_t* outputSize,
                                                  uint32_t* strippedOffset, uint32_t* strippedSize)
{
    // Basic check to ensure we have the required values
    if (data == NULL) {
        return 0; // not an error, no LCEVC data if no data to search
    }

    if ((outputData == NULL) || (outputSize == NULL) || ((int32_t)(codecType) < 0) ||
        ((size_t)(codecType) >= sizeof(kNalTypes) / sizeof(kNalTypes[0]))) {
        return -1;
    }

    uint32_t outputOffset = 0;
    int32_t foundLcevcCount = 0;
    ExtractState state = {
        codecType, nalFormat, kNalTypes[codecType], kNalTypesSEI[codecType], data, dataSize,
        0,         0,         kNumNalTypes};

    NalUnitSpan nalSpan = {0};

    while (LCEVC_extractFindNextNalUnit(&state, &nalSpan, false)) {
        const int32_t result = LCEVC_extractEnhancementFromNalSpan(
            &state, &nalSpan, 4, LCEVC_Enhancement_Default, outputData, outputCapacity, &outputOffset);
        if (result < 0) {
            return -1;
        }
        if (result == 0) {
            continue;
        }

        /* Remove NALU from source
         */
        if (!LCEVC_extractRemoveNalUnit(&state, &nalSpan, data + state.strippedOffset,
                                        strippedOffset != NULL)) {
            // This is a failure NOT the fact that we wouldn't find LCEVC
            return -1;
        }
        // Stop at the first LCEVC NAL unit found
        foundLcevcCount++;
        break;
    }

    *outputSize = outputOffset;

    if (strippedSize) {
        *strippedSize = state.size;
    }
    if (strippedOffset) {
        *strippedOffset = state.strippedOffset;
    }

    return foundLcevcCount;
}

/* Extract LCEVC enhancement data from a buffer containing NAL Units
 */
int32_t LCEVC_extractEnhancementFromNAL(const uint8_t* nalData, uint32_t nalSize, LCEVC_NALFormat nalFormat,
                                        LCEVC_CodecType codecType, uint8_t* enhancementData,
                                        uint32_t enhancementCapacity, uint32_t* enhancementSize)
{
    return extractEnhancementFromNAL(nalData, nalSize, nalFormat, codecType, enhancementData,
                                     enhancementCapacity, enhancementSize);
}

/* Extract LCEVC enhancement data from a buffer containing NAL Units, and splice extracted data from input buffer.
 */
int32_t LCEVC_extractAndRemoveEnhancementFromNAL(uint8_t* nalData, uint32_t nalSize,
                                                 LCEVC_NALFormat nalFormat,
                                                 LCEVC_CodecType codecType, uint8_t* enhancementData,
                                                 uint32_t enhancementCapacity, uint32_t* enhancementSize,
                                                 uint32_t* strippedOffset, uint32_t* strippedSize)
{
    return extractAndRemoveEnhancementFromNAL(nalData, nalSize, nalFormat, codecType,
                                              enhancementData, enhancementCapacity, enhancementSize,
                                              strippedOffset, strippedSize);
}

/* Search the NAL for a key frame NAL type for the base, and extract the LCEVC if there is one. */
int32_t LCEVC_extractEnhancementFromNALIfKeyframe(const uint8_t* nalData, uint32_t nalSize,
                                                  LCEVC_NALFormat nalFormat,
                                                  LCEVC_CodecType codecType, uint8_t* enhancementData,
                                                  uint32_t enhancementCapacity, uint32_t* enhancementSize)
{
    if (LCEVC_extractSearchForBaseKeyframe(nalData, nalSize, nalFormat, codecType, false)) {
        return extractEnhancementFromNAL(nalData, nalSize, nalFormat, codecType, enhancementData,
                                         enhancementCapacity, enhancementSize);
    }

    // valid return, just means we didn't find a key frame and so didn't extract the LCEVC.
    return 0;
}

int32_t LCEVC_extractAndRemoveEnhancementFromNALIfKeyframe(
    uint8_t* nalData, uint32_t nalSize, LCEVC_NALFormat nalFormat, LCEVC_CodecType codecType,
    uint8_t* enhancementData, uint32_t enhancementCapacity, uint32_t* enhancementSize,
    uint32_t* strippedOffset, uint32_t* strippedSize)
{
    if (LCEVC_extractSearchForBaseKeyframe(nalData, nalSize, nalFormat, codecType, false)) {
        return extractAndRemoveEnhancementFromNAL(nalData, nalSize, nalFormat, codecType,
                                                  enhancementData, enhancementCapacity,
                                                  enhancementSize, strippedOffset, strippedSize);
    }

    // valid return, just means we didn't find a key frame and so didn't extract the LCEVC.
    return 0;
}
