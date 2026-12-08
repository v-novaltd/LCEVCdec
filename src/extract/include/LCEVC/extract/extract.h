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

// Unpacking/unescaping raw LCEVC data from NAL units.

#ifndef VN_LCEVC_EXTRACT_EXTRACT_H
#define VN_LCEVC_EXTRACT_EXTRACT_H

/*! \brief Version of the LCEVC extract API. */
#define LCEVC_EXTRACT_VERSION 2

#ifdef __cplusplus
#include <cstdint>
extern "C"
{
#else
#include <stdbool.h>
#include <stdint.h>
#endif

/*!
 * \brief The type of NAL unit encoding
 */
typedef enum LCEVC_CodecType // NOLINT
{
    LCEVC_CodecType_Unknown = 0,
    LCEVC_CodecType_H264 = 1,
    LCEVC_CodecType_H265 = 2,
    LCEVC_CodecType_H266 = 3
} LCEVC_CodecType;

/*!
 * \brief The type of NAL formatting
 */
typedef enum LCEVC_NALFormat // NOLINT
{
    LCEVC_NALFormat_Unknown = 0,
    LCEVC_NALFormat_LengthPrefix = 1,
    LCEVC_NALFormat_AnnexB = 2, /**< For LCEVC byte streams see ISO/IEC 23094-2:2021, B.2.1, Table B.1. */
} LCEVC_NALFormat;

/*!
 * \brief Extract LCEVC enhancement data from a buffer containing NAL units
 *
 * Extraction stops after the first LCEVC NAL or matching SEI payload.
 * Dedicated length-prefixed LCEVC NALs are written to enhancementData with an Annex-B
 * start code. The input buffer is not modified.
 * Output parameters are unchanged when nalData is NULL or an error is returned.
 *
 * @param[in]       nalData              Pointer to a buffer containing NAL units.
 * @param[in]       nalSize              Size in bytes of input NAL data
 * @param[in]       nalFormat            How the NAL units are formatted
 * @param[in]       codecType            Coding standard to use for parsing NAL units
 * @param[out]      enhancementData      Where to put extracted enhancement data
 * @param[in]       enhancementCapacity  Capacity of enhancement data buffer
 * @param[out]      enhancementSize      Extracted size in bytes; zero if scanning completes without finding LCEVC
 * @return                               1 = LCEVC found, 0 = no LCEVC found, -1 = an error occurred
 */
int32_t LCEVC_extractEnhancementFromNAL(const uint8_t* nalData, uint32_t nalSize, LCEVC_NALFormat nalFormat,
                                        LCEVC_CodecType codecType, uint8_t* enhancementData,
                                        uint32_t enhancementCapacity, uint32_t* enhancementSize);

/*!
 * \brief Extract LCEVC enhancement data from a buffer containing NAL units, and remove extracted data from input buffer.
 *
 * Only LCEVC data is removed: LCEVC NAL unit types and SEI messages carrying LCEVC registered
 * user data. All other NAL units, including non-LCEVC SEI (e.g. closed captions, HDR metadata),
 * are left intact.
 *
 * Extraction stops after the first LCEVC NAL or matching SEI payload.
 * Dedicated length-prefixed LCEVC NALs are written to enhancementData with an Annex-B
 * start code. Prefix conversion does not modify the input; removal requires writable input.
 * Output parameters are unchanged when nalData is NULL or an error is returned.
 * Removal is performed regardless of whether strippedOffset or strippedSize is NULL.
 * Each non-NULL output pointer receives its result on successful scanning. When both are
 * provided, the remaining buffer starts at nalData + *strippedOffset and has *strippedSize
 * bytes. When strippedOffset is provided, removing a NAL at the start of the input sets
 * *strippedOffset to the removed NAL's size, including its framing, without moving the
 * remaining bytes. When strippedOffset is NULL, the remaining bytes are moved to the
 * original buffer start. Removing a NAL later in the input moves all following bytes down
 * to close the gap and reports a zero offset. In all removal cases, *strippedSize is nalSize
 * minus the removed NAL's size. If scanning completes without removing a NAL, each non-NULL
 * stripped output is set to zero for *strippedOffset or nalSize for *strippedSize.
 *
 * @param[in,out]   nalData              Pointer to a buffer containing NAL units.
 * @param[in]       nalSize              Size in bytes of input NAL data
 * @param[in]       nalFormat            How the NAL units are formatted
 * @param[in]       codecType            Coding standard to use for parsing NAL units
 * @param[out]      enhancementData      Where to put extracted enhancement data
 * @param[in]       enhancementCapacity  Capacity of enhancement data buffer
 * @param[out]      enhancementSize      Extracted size in bytes; zero if scanning completes without finding LCEVC
 * @param[out]      strippedOffset       Pointer to where to write the offset of the NAL units buffer after the enhancement data is removed
 * @param[out]      strippedSize         Pointer to where to write the size of the NAL units buffer after the enhancement data is removed
 * @return                               1 = LCEVC found, 0 = no LCEVC found, -1 = an error occurred
 */
int32_t LCEVC_extractAndRemoveEnhancementFromNAL(uint8_t* nalData, uint32_t nalSize,
                                                 LCEVC_NALFormat nalFormat,
                                                 LCEVC_CodecType codecType, uint8_t* enhancementData,
                                                 uint32_t enhancementCapacity, uint32_t* enhancementSize,
                                                 uint32_t* strippedOffset, uint32_t* strippedSize);

/*!
 * \brief Search the provided data buffer for base NAL units containing keyframe identifiers (IDR, CRA, etc.). Only perform
 * the extraction of LCEVC data if this packet contains a base keyframe.
 *
 * Extraction stops after the first LCEVC NAL or matching SEI payload.
 * Dedicated length-prefixed LCEVC NALs are written to enhancementData with an Annex-B
 * start code. The input buffer is not modified.
 * Output parameters are unchanged when nalData is NULL or an error is returned.
 * Output parameters are also unchanged when no base keyframe is found.
 *
 * @param[in]       nalData             Pointer to the buffer containing NAL units.
 * @param[in]       nalSize             Size in bytes of the input NAL data
 * @param[in]       nalFormat           How the NAL units are formatted
 * @param[in]       codecType           Coding standard to use for parsing NAL units
 * @param[out]      enhancementData     Where to put extracted enhancement data
 * @param[in]       enhancementCapacity Capacity of the enhancement data buffer
 * @param[out]      enhancementSize     Extracted size in bytes; zero if scanning completes without finding LCEVC
 * @return                              1 = keyframe and LCEVC found, 0 = no keyframe found or no LCEVC found, -1 = an error occurred
 */
int32_t LCEVC_extractEnhancementFromNALIfKeyframe(const uint8_t* nalData, uint32_t nalSize,
                                                  LCEVC_NALFormat nalFormat, LCEVC_CodecType codecType,
                                                  uint8_t* enhancementData, uint32_t enhancementCapacity,
                                                  uint32_t* enhancementSize);

/*!
 * \brief Search the provided data buffer for base NAL units containing keyframe identifiers (IDR, CRA, etc.). Only perform
 * the extraction of LCEVC data if this packet contains a base keyframe. Strip the LCEVC from the input buffer.
 *
 * Only LCEVC data is removed: LCEVC NAL unit types and SEI messages carrying LCEVC registered
 * user data. All other NAL units, including non-LCEVC SEI (e.g. closed captions, HDR metadata),
 * are left intact.
 *
 * Extraction stops after the first LCEVC NAL or matching SEI payload.
 * Dedicated length-prefixed LCEVC NALs are written to enhancementData with an Annex-B
 * start code. Prefix conversion does not modify the input; removal requires writable input.
 * Output parameters are unchanged when nalData is NULL or an error is returned.
 * Output parameters are also unchanged when no base keyframe is found.
 * Removal is performed regardless of whether strippedOffset or strippedSize is NULL.
 * Each non-NULL output pointer receives its result on successful scanning. When both are
 * provided, the remaining buffer starts at nalData + *strippedOffset and has *strippedSize
 * bytes. When strippedOffset is provided, removing a NAL at the start of the input sets
 * *strippedOffset to the removed NAL's size, including its framing, without moving the
 * remaining bytes. When strippedOffset is NULL, the remaining bytes are moved to the
 * original buffer start. Removing a NAL later in the input moves all following bytes down
 * to close the gap and reports a zero offset. In all removal cases, *strippedSize is nalSize
 * minus the removed NAL's size. If scanning completes without removing a NAL, each non-NULL
 * stripped output is set to zero for *strippedOffset or nalSize for *strippedSize.
 *
 * @param[in,out]   nalData             Pointer to the buffer containing NAL units.
 * @param[in]       nalSize             Size in bytes of the input NAL data
 * @param[in]       nalFormat           How the NAL units are formatted
 * @param[in]       codecType           Coding standard to use for parsing NAL units
 * @param[out]      enhancementData     Where to put extracted data
 * @param[in]       enhancementCapacity Capacity of the data buffer
 * @param[out]      enhancementSize     Extracted size in bytes; zero if scanning completes without finding LCEVC
 * @param[out]      strippedOffset      Pointer to where to write the offset of the NAL units buffer after the enhancement data is removed
 * @param[out]      strippedSize        Pointer to where to write the size of the NAL units buffer after the enhancement data is removed
 * @return                              1 = keyframe and LCEVC found, 0 = no keyframe found or no LCEVC found, -1 = an error occurred
 */
int32_t LCEVC_extractAndRemoveEnhancementFromNALIfKeyframe(
    uint8_t* nalData, uint32_t nalSize, LCEVC_NALFormat nalFormat, LCEVC_CodecType codecType,
    uint8_t* enhancementData, uint32_t enhancementCapacity, uint32_t* enhancementSize,
    uint32_t* strippedOffset, uint32_t* strippedSize);

/*!
 * \brief Classify the first framed NAL unit in a buffer as LCEVC enhancement or base data.
 *
 * The buffer must start with a three or four-byte Annex-B start code or a one-, two- or four-byte
 * big-endian length prefix. The caller supplies the base codec; it is not auto-detected.
 * Later NAL units are not classified. Input is neither modified nor copied, and no external
 * scan state is required. For Annex-B, the next start code or the supplied buffer end bounds
 * the first NAL; the caller must supply its complete data.
 *
 * Dedicated LCEVC NAL types are identified from their codec NAL headers, then the
 * complete LCEVC header is validated (79 FF for non-IDR, 7B FF for IDR), per
 * ISO/IEC 23094-2:2021, 7.3.2 (Table 6) and 7.4.2.2 (Table 17). All other
 * NAL types, including SEI, are classified as base data. Payloads are not inspected
 * or validated. IDR status is read from the LCEVC header for enhancement NALs and
 * the base-codec header otherwise. CRA and GDR NALs are not IDR NALs.
 *
 * @param[in]       nalData             Pointer to the first framed NAL unit
 * @param[in]       nalSize             Available input size in bytes, including framing
 * @param[in]       nalFormat           Annex-B or length-prefix framing
 * @param[in]       lengthPrefixSize    1, 2 or 4 for length-prefixed input; pass 0 for Annex-B (ignored)
 * @param[in]       codecType           Base codec: H.264, H.265 or H.266
 * @param[out]      isLcevc             Optional LCEVC flag; false for base NALs and on error. May be NULL.
 * @param[out]      isIdr               Optional IDR flag; false for non-IDR NALs and on error. May be NULL.
 * @return                              true = error (invalid arguments, framing, incomplete header, or invalid LCEVC header), false = success
 */
bool LCEVC_identifyLcevcNalUnit(const uint8_t* nalData, uint32_t nalSize, LCEVC_NALFormat nalFormat,
                                uint8_t lengthPrefixSize, LCEVC_CodecType codecType, bool* isLcevc,
                                bool* isIdr);

/*! Classification of the first framed NAL unit. */
typedef enum LCEVC_NalClass
{
    LCEVC_Nal_Malformed = -1, /**< An unidentifiable NAL type */
    LCEVC_Nal_Base = 0,       /**< A known base video NAL type */
    LCEVC_Nal_Lcevc,          /**< A standard, non-SEI encapsulated LCEVC NAL */
    LCEVC_Nal_LcevcSei,       /**< An SEI NAL unit containing LCEVC data */
    LCEVC_Nal_Sei             /**< An SEI NAL unit that not containing LCEVC data */
} LCEVC_NalClass;

/*!
 * \brief Classify a framed NAL, including extractable registered SEI data.
 *
 * Checks the first framed NAL only. Dedicated headers follow ISO/IEC 23094-2:2021,
 * 7.3.2 (Table 6) and 7.4.2.2 (Table 17). For SEI, checks the first message's type,
 * size and available payload bytes. For registered user data (type 4), classification and
 * span extraction both match the registration bytes B4 00 50 00.
 * H.265/H.266 suffix SEI returns LCEVC_Nal_Sei for a well-formed first message.
 * Later SEI messages, trailing bits and coded picture syntax are outside this check.
 *
 * @param[in] nalData           Start of the framed NAL unit
 * @param[in] nalSize           Available bytes including framing
 * @param[in] nalFormat         Annex-B or length-prefix framing
 * @param[in] lengthPrefixSize  1, 2 or 4 for length prefixes; ignored for Annex-B
 * @param[in] codecType         H.264, H.265 or H.266
 * @return                      NAL class, or LCEVC_Nal_Malformed for NULL or empty input,
 *                              invalid arguments, invalid framing or invalid inspected fields
 */
LCEVC_NalClass LCEVC_classifyNalUnit(const uint8_t* nalData, uint32_t nalSize, LCEVC_NALFormat nalFormat,
                                     uint8_t lengthPrefixSize, LCEVC_CodecType codecType);

/*!
 * \brief State used to scan and optionally remove NAL units from an elementary-stream buffer.
 *
 * The buffer and NAL-type table are owned by the caller. Initialize offset and strippedOffset
 * to zero before scanning. Removal updates the buffer view and scan position in this structure.
 */
typedef struct ExtractState
{
    LCEVC_CodecType codecType; /**< Coding standard used to interpret NAL headers. */
    LCEVC_NALFormat nalFormat; /**< NAL framing: Annex-B start codes or length prefixes. */
    const uint8_t* nalTypes; /**< Pointer to a table of numNalTypes NAL type values to select while scanning. */
    uint8_t nalTypeSEI; /**< Codec-specific SEI NAL type that may carry LCEVC registered user data. */
    const uint8_t* data; /**< Pointer to the current input-buffer view; may advance when leading NAL units are removed. */
    uint32_t size;   /**< Size in bytes of the current input-buffer view. */
    uint32_t offset; /**< Current scan position in bytes relative to data. */
    uint32_t strippedOffset; /**< Number of bytes by which data has advanced from the original input-buffer pointer. */
    uint8_t numNalTypes; /**< Number of entries to inspect in nalTypes. */
} ExtractState;

/*!
 * \brief View of a NAL unit within an input buffer, without copying its contents.
 *
 * The pointers refer to caller-owned input data. Consume the span only when the framed iterator
 * returns LCEVC_NAL_FOUND or the selected scanner returns true. Type zero is a NAL type, not
 * a status indicator. Removing a NAL can move data and invalidate existing spans.
 */
typedef struct NalUnitSpan
{
    const uint8_t* data;    /**< First byte of the Annex-B start code or length prefix. */
    uint32_t size;          /**< Total byte count including framing, NAL header and payload. */
    const uint8_t* payload; /**< Input position immediately after the NAL header. */
    uint32_t payloadSize; /**< Payload byte count, including any emulation-prevention bytes. Zero for a header-only NAL. */
    uint8_t type; /**< Codec-specific NAL unit type read from the header. Zero is valid. */
} NalUnitSpan;

/*!
 * \brief Search a buffer for a base-codec keyframe NAL unit (IDR, CRA, etc.).
 *
 * Scans from the beginning without modifying the buffer or extracting enhancement data.
 * The position of a matching NAL is not returned.
 *
 * @param[in]       data                Pointer to buffer containing NAL units; may be NULL
 * @param[in]       size                Size in bytes of the input buffer
 * @param[in]       nalFormat           How the NAL units are formatted
 * @param[in]       codecType           Valid codec enumeration used to interpret NAL headers
 * @param[in]       useSeiLength        Forward the Annex-B SEI scan option to LCEVC_extractFindNextNalUnit.
 * @return                              true = base keyframe found, false = no base keyframe found
 */
bool LCEVC_extractSearchForBaseKeyframe(const uint8_t* data, uint32_t size, LCEVC_NALFormat nalFormat,
                                        LCEVC_CodecType codecType, bool useSeiLength);

/*!
 * \brief Get the codec NAL-header size for a given NAL type.
 *
 * The size excludes the Annex-B start code or length prefix. H.265, H.266 and H.264
 * LCEVC NAL types use two bytes; other H.264 NAL types use one byte. The dedicated
 * LCEVC header layout is specified in ISO/IEC 23094-2:2021, 7.3.2, Table 6.
 *
 * @param[in]       state               Extraction state supplying the coding standard
 * @param[in]       nalType             Codec-specific NAL type
 * @return                              NAL-header size in bytes
 */
uint8_t LCEVC_extractGetNalUnitHeaderSize(const ExtractState* state, uint8_t nalType);

/*! \brief Result of reading one framed NAL; independent of the codec NAL type. */
typedef enum LCEVC_NalScanResult
{
    LCEVC_MALFORMED_INPUT = -1,
    LCEVC_END_OF_INPUT = 0,
    LCEVC_NAL_FOUND = 1
} LCEVC_NalScanResult;

/*!
 * \brief Return every framed NAL in order, without selection or input modification.
 *
 * Both formats populate all span fields, including the codec-specific NAL unit type. The fields
 * nalTypes, numNalTypes, nalTypeSEI and strippedOffset are ignored. Initialize state->offset
 * to zero. NAL_FOUND advances offset past the returned NAL. END_OF_INPUT requires offset ==
 * size. MALFORMED_INPUT leaves offset unchanged. Both non-found results clear the span.
 * NULL data with size zero is an empty buffer; NULL data with nonzero size is malformed.
 * Invalid state/span pointers, codec, format, offset or length-prefix width are malformed.
 *
 * Length prefixes are big-endian and contain the NAL size excluding the prefix. Zero lengths,
 * truncated prefixes, lengths exceeding available input and incomplete headers are malformed.
 * Annex-B requires a three- or four-byte start code at the current offset; it does not skip
 * unframed bytes. The next start code or buffer end bounds the NAL. Supply complete input:
 * Annex-B framing cannot establish whether a final payload has been truncated. Payload syntax
 * and access-unit completeness are not validated. Header-only NALs have payloadSize zero.
 *
 * @param[in,out]   state               Buffer, codec, format and current offset
 * @param[out]      nalSpan             Complete NAL view on NAL_FOUND; cleared otherwise
 * @param[in]       lengthPrefixSize    1, 2 or 4 for length-prefixed input; ignored for Annex-B
 * @param[in]       useSeiLength        (Annex-B only) Skip over the SEI block before searching for
 * the next start code. Does not take emulation-prevention bytes into account, and as such may not
 * skip the entire block. Setting this to false will check the SEI block byte-by-byte for NAL start
 * codes, for more robust parsing.
 * @return                              LCEVC_NAL_FOUND, LCEVC_END_OF_INPUT or LCEVC_MALFORMED_INPUT
 */
LCEVC_NalScanResult LCEVC_extractFindNextFramedNalUnit(ExtractState* state, NalUnitSpan* nalSpan,
                                                       uint8_t lengthPrefixSize, bool useSeiLength);

/*!
 * \brief Advance to the next selected NAL, using four-byte lengths for length-prefixed input.
 *
 * Both formats skip unselected NALs using nalTypes and numNalTypes. All span fields are valid
 * on true, including type zero if selected. Annex-B retains its search past leading unframed
 * bytes. Input is not modified. This compatibility wrapper
 * returns false for both end of input and malformed input; use the framed iterator to distinguish
 * them or to use one- or two-byte length prefixes. A missing or empty selection returns false.
 *
 * @param[in,out]   state               Buffer, framing and selection state; offset advances while scanning
 * @param[out]      nalSpan             Selected NAL view on true; cleared otherwise
 * @param[in]       useSeiLength        Forward the Annex-B SEI scan option to LCEVC_extractFindNextFramedNalUnit.
 * @return                              true = selected NAL found, false = none found or malformed input
 */
bool LCEVC_extractFindNextNalUnit(ExtractState* state, NalUnitSpan* nalSpan, bool useSeiLength);

/*!
 * \brief Remove a previously scanned NAL unit and adjust the extraction state.
 *
 * When allowOffset is true, a leading NAL is removed by advancing state->data and strippedOffset.
 * Otherwise following bytes are moved down in the buffer. Both paths decrease size and offset.
 * The span must lie within the current buffer and end no later than the current scan position.
 *
 * @param[in,out]   state               Buffer and scan state to update; buffer contents may be moved
 * @param[in]       nalSpan             Span of the NAL to remove; may no longer describe valid data afterwards
 * @param[in,out]   data                Writable alias of the current state->data buffer; required for removal
 * @param[in]       allowOffset         Allow a leading NAL to be removed by advancing the buffer start; false always uses memmove
 * @return                              true = NAL removed, false = writable alias is missing or inconsistent, or span is inconsistent with the extraction state
 */
bool LCEVC_extractRemoveNalUnit(ExtractState* state, const NalUnitSpan* nalSpan, uint8_t* data,
                                bool allowOffset);

/*! Negative results from span and access-unit extraction. */
typedef enum LCEVC_ExtractError
{
    LCEVC_Extract_MalformedInput = -1, /**< Invalid encoded framing, header or payload. */
    LCEVC_Extract_InvalidArgument = -2, /**< Invalid pointer, format, codec, width or append position. */
    LCEVC_Extract_InsufficientCapacity = -3 /**< Output bytes or unit-size entries exceed capacity. */
} LCEVC_ExtractError;

/*! Output framing for an extracted enhancement NAL. */
typedef enum LCEVC_EnhancementFormat
{
    LCEVC_Enhancement_Default, /**< Write dedicated NALs with Annex-B framing. For SEI, keep any start code in the extracted bytes. */
    LCEVC_Enhancement_Unframed, /**< Start at the two-byte LCEVC NAL header. */
    LCEVC_Enhancement_AnnexB    /**< Prepend exactly one four-byte Annex-B start code. */
} LCEVC_EnhancementFormat;

/*!
 * \brief Append enhancement from any iterator-produced NAL span.
 *
 * The caller must supply a span from a NAL iterator and its scanning state.
 * The codec identifies dedicated LCEVC types, H.264 SEI and H.265/H.266 prefix SEI.
 * Other NAL types return zero without writing output. The selection table and nalTypeSEI
 * are ignored. SEI extraction examines the first message.
 * Unrelated SEI returns zero. Extraction removes the outer SEI escaping. The enclosed LCEVC NAL retains its own emulation-prevention bytes
 * (ISO/IEC 23094-2:2021, 7.3.2, Table 5 and 7.4.2.1). In Default format, dedicated length-prefixed LCEVC NALs
 * are written with a four-byte Annex-B start code. Dedicated Annex-B NALs are copied unchanged.
 * Unframed and AnnexB require a valid two-byte header. They remove an optional inner SEI
 * start code and retain the inner NAL escaping. AnnexB prepends one four-byte start code.
 * The source is not modified, and the output buffer must be separate from the input.
 * outputOffset is unchanged on zero or error returns.
 *
 * @param[in]       state               Scanning state supplying the codec and NAL format
 * @param[in]       nalSpan             NAL view including payload and payloadSize
 * @param[in]       lengthPrefixSize    Prefix width used to scan the span: 1, 2 or 4; pass 0 for Annex-B (ignored)
 * @param[in]       outputFormat        Default, Unframed or AnnexB
 * @param[out]      outputData          Output buffer to receive enhancement at outputOffset
 * @param[in]       outputCapacity      Total output-buffer capacity in bytes
 * @param[in,out]   outputOffset        Next output position; advanced past enhancement on success
 * @return                              1 = enhancement extracted, 0 = unrelated NAL or SEI, negative LCEVC_ExtractError on failure
 */
int32_t LCEVC_extractEnhancementFromNalSpan(const ExtractState* state, const NalUnitSpan* nalSpan,
                                            uint8_t lengthPrefixSize,
                                            LCEVC_EnhancementFormat outputFormat, uint8_t* outputData,
                                            uint32_t outputCapacity, uint32_t* outputOffset);

/*!
 * \brief Check the header and optionally the boundaries of an unframed enhancement unit.
 *
 * A two-byte header alone passes. Payload syntax is opaque. Concatenated unframed NALs
 * without a delimiter cannot be distinguished by this check.
 *
 * @param[in] data             Bytes starting at the LCEVC NAL header
 * @param[in] size             Available bytes, including the header
 * @param[in] requireSingleNal If true, reject any embedded Annex-B start code
 * @return                     True if the requested checks pass. NULL or short input returns false.
 */
bool LCEVC_validateEnhancementPayload(const uint8_t* data, uint32_t size, bool requireSingleNal);

typedef struct LCEVC_AccessUnitInfo
{
    uint32_t enhancementSize; /**< Total bytes in the requested output format. */
    uint32_t unitCount; /**< One enhancement unit per dedicated NAL or matching registered SEI message. */
    bool hasBaseData; /**< Includes unrelated SEI messages and non-picture NALs. */
} LCEVC_AccessUnitInfo;

/*!
 * \brief Extract all enhancement from a read-only, caller-bounded access unit in input order.
 *
 * Checks framing and NAL headers through buffer end. Checks SEI message boundaries,
 * outer escaping and trailing bits. Extracts dedicated NALs and registered messages
 * from H.264 SEI and H.265/H.266 prefix SEI. A mixed SEI also sets hasBaseData.
 * The caller supplies the AU boundary. Picture and enhancement payload syntax are opaque.
 * On error, info is cleared. Discard any bytes or unit sizes already written. All buffers must be
 * disjoint and input must remain stable for the duration of the call.
 *
 * @param[in] nalData           Framed input, may be NULL when nalSize is zero
 * @param[in] nalSize           Input size in bytes
 * @param[in] nalFormat         Annex-B or length-prefix framing
 * @param[in] lengthPrefixSize  1, 2 or 4 for length prefixes; ignored for Annex-B
 * @param[in] codecType         H.264, H.265 or H.266
 * @param[in] outputFormat      Unframed or AnnexB
 * @param[out] outputData       Enhancement bytes; NULL with zero capacity measures only
 * @param[in] outputCapacity    Capacity of outputData in bytes
 * @param[out] unitSizes        Optional array of byte lengths, including requested framing
 * @param[in] unitCapacity      Capacity of unitSizes in entries; zero when omitted
 * @param[out] info             Required result, including for size queries and base-only AUs
 * @return                      1 if enhancement found, 0 for empty or base-only input,
 *                              negative LCEVC_ExtractError on failure
 */
int32_t LCEVC_extractAccessUnit(const uint8_t* nalData, uint32_t nalSize, LCEVC_NALFormat nalFormat,
                                uint8_t lengthPrefixSize, LCEVC_CodecType codecType,
                                LCEVC_EnhancementFormat outputFormat, uint8_t* outputData,
                                uint32_t outputCapacity, uint32_t* unitSizes, uint32_t unitCapacity,
                                LCEVC_AccessUnitInfo* info);

#ifdef __cplusplus
}
#endif

#endif // VN_LCEVC_EXTRACT_EXTRACT_H
