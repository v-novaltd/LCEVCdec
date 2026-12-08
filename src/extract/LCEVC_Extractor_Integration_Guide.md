# LCEVC Extractor Integration Guide

The LCEVC extractor reads a base video stream that also carries LCEVC enhancement data. It extracts the enhancement so you can send it to an LCEVC decoder and send the base video to the base decoder.

For most integrations, `LCEVC_extractEnhancementFromNAL()` is all you need. It copies the first matching enhancement into a separate buffer and leaves the input intact. If you need to remove the extracted NAL from the input, use `LCEVC_extractAndRemoveEnhancementFromNAL()`.

Choose one of these integration paths:

| Path | When to use it | APIs to use |
| --- | --- | --- |
| Standard integration | Extract the first matching enhancement, optionally removing its NAL or requiring a base keyframe | The four main extraction functions |
| Advanced integration | Extract all enhancement from a complete access unit (AU) | `LCEVC_extractAccessUnit()` |
| Advanced integration | Inspect individual NALs or add custom parsing during extraction | NAL iterators, `LCEVC_extractEnhancementFromNalSpan()`, and `LCEVC_extractRemoveNalUnit()` |

These paths support H.264, H.265, and H.266, with Annex-B start codes or length prefixes. The four main API functions and selected-NAL iterator use four-byte lengths. The whole-AU extractor and framed iterator also accept one- and two-byte lengths. You should supply complete NAL units and separate input and enhancement output buffers.  For AV1, usually carried in Matroska containers, this extractor module is not applicable and a different OBU-based method is needed.

## Standard integration

Use this path to extract the first matching enhancement from an input buffer. Allocate an enhancement output buffer, select the codec and framing, and call one high-level API.

Use the standard high-level API set below. You do not manage `ExtractState` or call the scanner and per-NAL helpers.

| API | Purpose |
| --- | --- |
| `LCEVC_extractEnhancementFromNAL()` | Extract enhancement while retaining the input NALs |
| `LCEVC_extractAndRemoveEnhancementFromNAL()` | Extract enhancement and remove the extracted NAL from writable input |
| `LCEVC_extractEnhancementFromNALIfKeyframe()` | Extract only if the input contains a base keyframe |
| `LCEVC_extractAndRemoveEnhancementFromNALIfKeyframe()` | Extract and remove only if the input contains a base keyframe |

The four functions in the main extraction API stop after the first enhancement match. They return `1` for extraction, `0` for no extraction or malformed input, and `-1` for an error.

When using the main API to extract and remove enhancement, supply writable input and a separate enhancement buffer. After removal, the remaining input starts at `input + strippedOffset` and spans `strippedSize` bytes when both outputs are requested. If the offset pointer is NULL, removal compacts the remaining bytes at the original input address. Later enhancement NALs can remain. Removing a mixed SEI also removes its unrelated messages.

In the main API, output framing depends on how the enhancement is carried. Dedicated NALs have Annex-B framing, while SEI output retains any framing present inside the registered message. If the decoder requires a uniform format, request `LCEVC_Enhancement_Unframed` or `LCEVC_Enhancement_AnnexB` from the advanced span or AU extractor.

Select `LCEVC_CodecType_H265` or `LCEVC_CodecType_H266` for other codecs, and `LCEVC_NALFormat_LengthPrefix` for four-byte length-prefixed input with the main API. Initialize output sizes and offsets before calling the keyframe variants: they can return zero without setting those outputs. If the keyframe search succeeds, extraction restarts at the beginning of the buffer.

## Advanced integration

### Extracting all enhancement from an access unit

For a complete AU, use `LCEVC_extractAccessUnit()` with Annex-B input or 1-, 2-, or 4-byte length prefixes. It reports the unit count and whether base data remains. Select Unframed or AnnexB output. Each dedicated NAL or matching registered SEI message counts as one extracted unit. The extractor visits each NAL once. For SEI NALs, it checks the payload for valid escaping, then reads it again to process the messages. On error, the result counts are zero and `hasBaseData` is false; discard any bytes or unit sizes already written.

When the decoder accepts one enhancement unit at a time, call `LCEVC_extractAccessUnit()` once for the complete access unit. After a successful call, use each length in `unitSizes` to submit the corresponding bytes from the output buffer in order. Check `hasBaseData` to decide whether the access unit also needs base decoding. The input stays intact, so if the base decoder requires a base-only access unit, filter mixed input before submitting it.

### Recommended approach for custom parsing

Use the per-NAL helpers when you also need to parse SPS or other metadata during extraction.

1. Copy the four main API functions from `src/extract/src/extract.c` into your integration: `LCEVC_extractEnhancementFromNAL`, `LCEVC_extractAndRemoveEnhancementFromNAL`, `LCEVC_extractEnhancementFromNALIfKeyframe`, and `LCEVC_extractAndRemoveEnhancementFromNALIfKeyframe`. Also copy the two functions that implement their extraction loops: `extractEnhancementFromNAL` and `extractAndRemoveEnhancementFromNAL`.
2. Give all six functions integration-specific names. Update the four entry points to call your renamed implementations, keeping the base-keyframe check in the two keyframe variants.
3. The copied loops refer to private selection tables and counts in `extract.c`. Define the selection tables and counts your integration needs, or use the framed iterator, which requires no table.
4. Add your parsing operations inside the copied extraction loops. For example, to read SPS metadata, include SPS in the selected NAL types and pass its payload to your parser before any removal. If the metadata can follow the first enhancement, continue scanning until you have both. Use the shared scanner, span extractor, and removal helper for the existing NAL operations.

### Shared helpers

Use the iterators to scan the input and the span helpers to extract or remove the current NAL. You can also call the helpers below to inspect a NAL, search a buffer for a base keyframe, or check an extracted payload.

| Advanced API | When to call it |
| --- | --- |
| `LCEVC_extractFindNextFramedNalUnit()` | Visit every NAL and distinguish end of input from a framing error |
| `LCEVC_extractFindNextNalUnit()` | Visit only configured types when a boolean result is sufficient |
| `LCEVC_extractEnhancementFromNalSpan()` | Extract from any scanner-produced span in the requested format |
| `LCEVC_extractRemoveNalUnit()` | Remove the current NAL from writable input after successful extraction |
| `LCEVC_identifyLcevcNalUnit()` | Check whether the first framed NAL is dedicated LCEVC and whether it is IDR. SEI counts as base data. |
| `LCEVC_classifyNalUnit()` | Classify the first framed NAL, inspecting the first SEI message for registered LCEVC data. |
| `LCEVC_extractSearchForBaseKeyframe()` | Search a buffer for a base-codec keyframe NAL. |
| `LCEVC_extractGetNalUnitHeaderSize()` | Get the header size for a codec and NAL type, excluding the start code or length prefix. |
| `LCEVC_validateEnhancementPayload()` | Check the unframed LCEVC header and optionally reject embedded Annex-B start codes. |

Your code controls the loop and parses application metadata. Call the extractor’s helpers directly to scan NAL units, extract enhancement, or remove a NAL unit.

| Your code | Extractor support |
| --- | --- |
| Selects codec and framing | `ExtractState` and `NalUnitSpan` |
| Owns the loop and decides when to stop | A framed iterator and an optional selected-type iterator |
| Parses SPS or other application metadata | A span whose `payload` points after the codec NAL header |
| Requests enhancement extraction for the current NAL | `LCEVC_extractEnhancementFromNalSpan()` |
| Decides whether to remove extracted data | `LCEVC_extractRemoveNalUnit()` to remove the NAL and update scanner state |
| Allocates buffers, checks results, and delivers outputs | Extraction results and updated output size |

### How to identify LCEVC data

The framed iterator visits all NALs without a type-selection table. The selected iterator skips unselected NALs internally and returns false for either end of input or malformed input. With either iterator, a returned type of zero is a real codec NAL type. Pass `false` for `useSeiLength` to scan for every Annex-B boundary. With `true`, the start-code search can skip ahead by the first SEI message’s declared payload length. An incorrect in-bounds length can hide the next boundary. The option is ignored for length-prefixed input.

| Scanner result | What to do | How LCEVC is identified |
| --- | --- | --- |
| Dedicated LCEVC NAL type | Call the span extractor | The codec type identifies a candidate. Explicit Unframed or AnnexB output requires a valid LCEVC header. |
| SEI NAL | Call the span extractor | For H.264 SEI or H.265/H.266 prefix SEI, it checks the first message for registered user data with the identifier `B4 00 50 00`. |
| Application metadata such as SPS | Call your metadata parser | SPS is base-codec metadata |

The span extractor returns zero for unrelated data. Remove a NAL only after a successful extraction and only if the entire NAL can be discarded.

### How to use the helpers

1. Initialize one `ExtractState` with the input, codec and framing.
2. Call `LCEVC_extractFindNextFramedNalUnit()` with that state. Process each found span, stop at end of input, and handle malformed input as an error.
3. Run your own parser for application metadata.
4. Pass the current span to `LCEVC_extractEnhancementFromNalSpan()` and check its result.
5. Optionally remove the successfully extracted NAL, then continue until your completion rule is met.

Inside this loop, use the per-NAL helpers. Calling the high-level `LCEVC_extractEnhancementFromNAL()` would start a separate traversal.

### Current implementation notes

The advanced functions for scanning, extraction and removal are declared in `<LCEVC/extract/extract.h>`. When you pass complete NAL units to the framed iterator, it checks how each unit is delimited and whether it contains enough bytes for its header. If you supply one complete access unit to the AU extractor, it examines every message in each supported SEI NAL and checks the message boundaries, emulation-prevention bytes and trailing bits. The span extractor examines only the first message in a supported SEI NAL. Both extractors leave the syntax of the enhancement payload for the decoder to interpret.

You can extract enhancement from a read-only buffer because the extractor writes the result to a separate output buffer. When it converts a length prefix to Annex-B, it writes the start code into that output buffer as well. You need a writable input buffer only when you also want to remove the extracted NAL.


### Example parsing SPS and extracting enhancement

`extractEnhancementFromNALandParseSps()` takes the same arguments as `extractEnhancementFromNAL()` in `src/extract/src/extract.c`. It adds SPS to each codec’s selection table and calls `parse_sps()` for each SPS encountered before the first enhancement match. Like the original, it stops at that match and uses the main API’s default output format. The input may use Annex-B start codes or four-byte length prefixes.

```c
#include <LCEVC/extract/extract.h>
#include <stddef.h>

/* Provide this function to parse the SPS payload. The payload excludes the NAL header. */
void parse_sps(LCEVC_CodecType codecType, const uint8_t* payload, uint32_t size);

/* Columns: SEI, dedicated LCEVC non-IDR and IDR, SPS. The dedicated types
 * are the base-codec readings of the LCEVC headers (ISO/IEC 23094-2:2021,
 * 7.3.2, Table 6 and 7.4.2.2, Table 17). */
enum { seiIndex, nonIdrIndex, idrIndex, spsIndex, kNumNalTypes };
static const uint8_t kNalTypes[][kNumNalTypes] = {
    [LCEVC_CodecType_Unknown] = {0},
    [LCEVC_CodecType_H264] = {6, 25, 27, 7},
    [LCEVC_CodecType_H265] = {39, 60, 61, 33},
    [LCEVC_CodecType_H266] = {23, 31, 31, 15}
};

/* Extract enhancement without modifying the input buffer. */
static int32_t extractEnhancementFromNALandParseSps(
    const uint8_t* constData, uint32_t dataSize, LCEVC_NALFormat nalFormat,
    LCEVC_CodecType codecType, uint8_t* outputData, uint32_t outputCapacity,
    uint32_t* outputSize)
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
        codecType, nalFormat, kNalTypes[codecType], kNalTypes[codecType][seiIndex],
        constData, dataSize, 0, 0, kNumNalTypes};

    NalUnitSpan nalSpan = {0};

    while (LCEVC_extractFindNextNalUnit(&state, &nalSpan, false)) {
        if (nalSpan.type == kNalTypes[codecType][spsIndex]) {
            parse_sps(codecType, nalSpan.payload, nalSpan.payloadSize);
            continue;
        }

        const int32_t result = LCEVC_extractEnhancementFromNalSpan(
            &state, &nalSpan, 4, LCEVC_Enhancement_Default, outputData,
            outputCapacity, &outputOffset);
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
```

The metadata parser `parse_sps` must handle emulation-prevention bytes in its payload.

