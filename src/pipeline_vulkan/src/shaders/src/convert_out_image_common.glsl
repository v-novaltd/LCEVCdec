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

// Shared bindings, push constants and helpers for the convert_out_image_*
// compute shaders.  Each shader still declares its own dst image binding
// (R8/R8G8 for NV12, R16/R16G16 for P010, RGBA8/RGB10A2 for the packed RGB
// variants) before including this file.

#include "common.glsl"

// Spcialization for adding temporal.
layout(constant_id = SPECID_ADD_TEMPORAL) const bool addTemporal = false;

// Source: internal 16-bit signed samples, packed two-per-uint via
// pack16bitInternals (see common.glsl).
// clang-format off
layout(std430, set = 0, binding = 0) buffer restrict readonly SrcImageBuffer {
    uint samples[];
} src;
// clang-format on

// Ttemporal residuals: same internal s16 packed format as src.
// Bound to src when addTemporal is false (read is spec-constant-eliminated).
// clang-format off
layout(std430, set = 0, binding = 3) buffer restrict readonly TemporalBuffer {
    uint samples[];
} temporal;
// clang-format on

// Push constants are shared by every image-output shader. The generic RGBA
// variants reuse the slots `bitDepth` and `sharpenStrength` (used by planar buffer conversion)
// as chromaWidthShift / chromaHeightShift. Fixed 4:2:0 image shaders do not read
// those fields. `nv21Swap` and the fused buffer-output fields are retained for host-struct
// layout parity; NV21 image output is selected by swapping source chroma planes.
// clang-format off
layout(push_constant) uniform consts {
    int width;
    int height;
    int containerStrideY;
    int containerOffsetY;
    int containerStrideU;
    int containerOffsetU;
    int containerStrideV;
    int containerOffsetV;
    int chromaWidthShift;
    int chromaHeightShift;
    int nv21Swap; // unused by image shaders; present for struct layout parity
    int containerStrideTemporalY;
    int containerOffsetTemporalY;
    int containerStrideTemporalU;
    int containerOffsetTemporalU;
    int containerStrideTemporalV;
    int containerOffsetTemporalV;
    int containerStrideFusedU;  // unused by image shaders; present for struct layout parity
    int containerOffsetFusedU;  // unused by image shaders; present for struct layout parity
    int containerStrideUVOut;   // unused by image shaders; present for struct layout parity
    int containerOffsetUVOut;   // unused by image shaders; present for struct layout parity
    // Y'CbCr to R'G'B' for RGB output, set up for the picture's range, matrix and bit depth.
    float lumaOffset;
    float lumaScale;
    float chromaOffset;
    float chromaScale;
    float crToR;
    float cbToG;
    float crToG;
    float cbToB;
} pc;
// clang-format on

// Read two adjacent signed internal samples from the source SSBO, folding in
// co-located temporal residuals with signed-16 saturation when enabled.
ivec2 loadInternalPair(int packedX, int py, int stride, int offset, int tStride, int tOffset)
{
    const uint index = uint(offset + packedX + py * stride);
    ivec2 vals = unpack16bitInternals(src.samples[index]);
    if (addTemporal && tStride != 0) {
        const uint tIndex = uint(tOffset + packedX + py * tStride);
        vals = saturateS16(vals + unpack16bitInternals(temporal.samples[tIndex]));
    }
    return vals;
}

// Read one signed internal sample from a packed pair.
int loadInternalValue(int px, int py, int stride, int offset, int tStride, int tOffset)
{
    const ivec2 vals = loadInternalPair(px >> 1, py, stride, offset, tStride, tOffset);
    return ((px & 1) == 0) ? vals.x : vals.y;
}

// Convert one internal sample to a UNORM float in [0,1].
float internalToUnorm(int internalVal)
{
    return float(toOutputValue(internalVal)) / float(outputMax);
}

// Load one U/V pair as sample values in the target range.
vec2 loadChroma(int px, int py)
{
    const int u = loadInternalValue(px, py, pc.containerStrideU, pc.containerOffsetU,
                                    pc.containerStrideTemporalU, pc.containerOffsetTemporalU);
    const int v = loadInternalValue(px, py, pc.containerStrideV, pc.containerOffsetV,
                                    pc.containerStrideTemporalV, pc.containerOffsetTemporalV);
    return vec2(toOutputValue(u), toOutputValue(v));
}

#include "convert_out_rgb_common.glsl"
