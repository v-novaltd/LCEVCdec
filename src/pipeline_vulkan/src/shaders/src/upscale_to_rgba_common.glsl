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

// One invocation processes a base chroma sample and its 2x2 base luma samples,
// producing a 4x4 RGBA block. Dispatch over (srcWidth/2, srcHeight/2).
// Only planar 8/10-bit YUV420 and a single 2D upscale are supported. Optional
// LOQ0 temporal residuals affect luma. As with existing direct RGBA convert-out, sharpening and
// dithering are not applied.
// The wrapper supplies dstImage and outputBitDepth.

#include "common.glsl"
#include "specialization_ids.h"
#include "upscale_to_rgba_workgroup.h"

// The Adreno 810 produces incorrect values when the shared tile depends on a
// specialized local size. Compile the fused shader with fixed dimensions.
layout(local_size_x = UPSCALE_TO_RGBA_WORKGROUP_X, local_size_y = UPSCALE_TO_RGBA_WORKGROUP_Y,
       local_size_z = 1) in;

layout(constant_id = SPECID_8_BIT) const bool bit8 = false;
layout(constant_id = SPECID_ADD_TEMPORAL) const bool addTemporalLuma = false;
layout(constant_id = SPECID_PA) const int pa = 0; // 0 disabled, 2 predicted average

// clang-format off
layout(std430, set = 0, binding = 0) buffer restrict readonly SrcImageBuffer {
    uint samples[];
} src;

layout(std430, set = 0, binding = 2) buffer restrict readonly TemporalLumaBuffer {
    uint samples[];
} temporalLuma;

// All offsets/strides are in uint containers. Input planes must be 4-byte aligned.
// Color coefficients use the destination sample depth.
layout(push_constant) uniform consts {
    int kernel[4];
    int srcWidth;
    int srcHeight;
    int containerStrideY;
    int containerOffsetY;
    int containerStrideU;
    int containerOffsetU;
    int containerStrideV;
    int containerOffsetV;
    float lumaOffset;
    float lumaScale;
    float chromaOffset;
    float chromaScale;
    float crToR;
    float cbToG;
    float crToG;
    float cbToB;
    int containerStrideTemporalY;
    int containerOffsetTemporalY;
} pc;
// clang-format on

#include "convert_out_rgb_common.glsl"

// Each entry packs the two rounded, clamped vertical phases for one source pixel.
// Two columns on each side provide the horizontal filter halo. Array dimensions
// follow the fixed workgroup size; local_size_z must remain 1.
shared uint verticalY[2 * gl_WorkGroupSize.y][2 * gl_WorkGroupSize.x + 4];
shared uint verticalU[gl_WorkGroupSize.y][gl_WorkGroupSize.x + 4];
shared uint verticalV[gl_WorkGroupSize.y][gl_WorkGroupSize.x + 4];

int readSrcSample(int plane, int x, int y)
{
    const int width = plane == 0 ? pc.srcWidth : pc.srcWidth >> 1;
    const int height = plane == 0 ? pc.srcHeight : pc.srcHeight >> 1;
    const int stride = plane == 0   ? pc.containerStrideY
                       : plane == 1 ? pc.containerStrideU
                                    : pc.containerStrideV;
    const int offset = plane == 0   ? pc.containerOffsetY
                       : plane == 1 ? pc.containerOffsetU
                                    : pc.containerOffsetV;
    const int px = clamp(x, 0, width - 1);
    const int py = clamp(y, 0, height - 1);
    const int samplesPerContainer = bit8 ? 4 : 2;
    const uint packed = src.samples[offset + py * stride + px / samplesPerContainer];
    const int bits = bit8 ? 8 : 16;
    const int value = int((packed >> ((px % samplesPerContainer) * bits)) & (bit8 ? 0xffu : 0xffffu));
    return (value << (bit8 ? 7 : 5)) - 0x4000;
}

// Each cooperative loader owns two neighbouring columns. Their starting X is
// even (the fused workgroup width is even), so both samples
// share one uint container. Clamping also keeps a replicated edge pair together.
ivec2 readSrcPair(int plane, int x, int y)
{
    const int width = plane == 0 ? pc.srcWidth : pc.srcWidth >> 1;
    const int height = plane == 0 ? pc.srcHeight : pc.srcHeight >> 1;
    const int stride = plane == 0   ? pc.containerStrideY
                       : plane == 1 ? pc.containerStrideU
                                    : pc.containerStrideV;
    const int offset = plane == 0   ? pc.containerOffsetY
                       : plane == 1 ? pc.containerOffsetU
                                    : pc.containerOffsetV;
    const ivec2 px = clamp(ivec2(x, x + 1), ivec2(0), ivec2(width - 1));
    const int py = clamp(y, 0, height - 1);
    const int samplesPerContainer = bit8 ? 4 : 2;
    const uint packed = src.samples[offset + py * stride + px.x / samplesPerContainer];
    const uint bits = bit8 ? 8u : 16u;
    const uvec2 shifts = uvec2(px % samplesPerContainer) * bits;
    const ivec2 values = ivec2((uvec2(packed) >> shifts) & uvec2(bit8 ? 0xffu : 0xffffu));
    return (values << (bit8 ? 7 : 5)) - ivec2(0x4000);
}

// Two independent columns; preserve the scalar filter's arithmetic and rounding.
uvec2 filterVerticalPhases(ivec2 row0, ivec2 row1, ivec2 row2, ivec2 row3, ivec2 row4)
{
    const ivec2 phase0 = clamp((ivec2(0x2000) + pc.kernel[3] * row0 + pc.kernel[2] * row1 +
                                pc.kernel[1] * row2 + pc.kernel[0] * row3) >>
                                   14,
                               ivec2(-16384), ivec2(16383));
    const ivec2 phase1 = clamp((ivec2(0x2000) + pc.kernel[0] * row1 + pc.kernel[1] * row2 +
                                pc.kernel[2] * row3 + pc.kernel[3] * row4) >>
                                   14,
                               ivec2(-16384), ivec2(16383));
    return uvec2(pack16bitInternals(ivec2(phase0.x, phase1.x)),
                 pack16bitInternals(ivec2(phase0.y, phase1.y)));
}

// Reuse the four overlapping source rows for a second vertical position.
// Load the sixth row after the first result so row0 can die before row5 is live.
void filterVerticalPairRows(int plane, int x, int y, out uvec2 first, out uvec2 second)
{
    const ivec2 row0 = readSrcPair(plane, x, y - 2);
    const ivec2 row1 = readSrcPair(plane, x, y - 1);
    const ivec2 row2 = readSrcPair(plane, x, y);
    const ivec2 row3 = readSrcPair(plane, x, y + 1);
    const ivec2 row4 = readSrcPair(plane, x, y + 2);
    first = filterVerticalPhases(row0, row1, row2, row3, row4);
    const ivec2 row5 = readSrcPair(plane, x, y + 3);
    second = filterVerticalPhases(row1, row2, row3, row4, row5);
}

// Return a 2x2 block in row-major order, preserving vertical-then-horizontal
// rounding/clamping and the per-base-sample predicted-average correction.
ivec4 filterHorizontal(uint packed0, uint packed1, uint packed2, uint packed3, uint packed4,
                       int plane, int x, int y)
{
    const ivec2 v0 = unpack16bitInternals(packed0);
    const ivec2 v1 = unpack16bitInternals(packed1);
    const ivec2 v2 = unpack16bitInternals(packed2);
    const ivec2 v3 = unpack16bitInternals(packed3);
    const ivec2 v4 = unpack16bitInternals(packed4);
    const ivec4 block = ivec4(clamp_s15(0x2000 + pc.kernel[3] * v0.x + pc.kernel[2] * v1.x +
                                        pc.kernel[1] * v2.x + pc.kernel[0] * v3.x),
                              clamp_s15(0x2000 + pc.kernel[0] * v1.x + pc.kernel[1] * v2.x +
                                        pc.kernel[2] * v3.x + pc.kernel[3] * v4.x),
                              clamp_s15(0x2000 + pc.kernel[3] * v0.y + pc.kernel[2] * v1.y +
                                        pc.kernel[1] * v2.y + pc.kernel[0] * v3.y),
                              clamp_s15(0x2000 + pc.kernel[0] * v1.y + pc.kernel[1] * v2.y +
                                        pc.kernel[2] * v3.y + pc.kernel[3] * v4.y));
    if (pa == 2) {
        const int adjust =
            readSrcSample(plane, x, y) - ((block.x + block.y + block.z + block.w + 2) >> 2);
        return ivec4(saturateS16(block.xy + adjust), saturateS16(block.zw + adjust));
    }
    return block;
}

// Stage the quantized YUV samples in one word per pixel. The image store still rounds RGB.
const int outputTileWidth = 4 * int(gl_WorkGroupSize.x);
const int outputTileHeight = 4 * int(gl_WorkGroupSize.y);
shared uint yuvTile[outputTileHeight][outputTileWidth];

void main()
{
    const uint localIndex = gl_LocalInvocationID.y * gl_WorkGroupSize.x + gl_LocalInvocationID.x;
    const uint workgroupSize = gl_WorkGroupSize.x * gl_WorkGroupSize.y;
    const int groupChromaX = int(gl_WorkGroupID.x * gl_WorkGroupSize.x);
    const int groupChromaY = int(gl_WorkGroupID.y * gl_WorkGroupSize.y);
    const int lumaTileWidth = int(2 * gl_WorkGroupSize.x + 4);
    const int chromaTileWidth = int(gl_WorkGroupSize.x + 4);

    // Paired columns and rows require even workgroup X and Y.
    const int lumaPairWidth = lumaTileWidth / 2;
    const int chromaPairWidth = chromaTileWidth / 2;
    const uint lumaJobs = lumaPairWidth * gl_WorkGroupSize.y;
    const uint chromaJobs = chromaPairWidth * (gl_WorkGroupSize.y / 2);
    // A single job queue balances Y/U/V work. At 8x8 there are exactly
    // two two-row jobs per invocation, instead of concentrating halo work in a few lanes.
    for (uint index = localIndex; index < lumaJobs + 2 * chromaJobs; index += workgroupSize) {
        int plane, tx, ty, sx, sy;
        if (index < lumaJobs) {
            plane = 0;
            ty = 2 * (int(index) / lumaPairWidth);
            tx = 2 * (int(index) % lumaPairWidth);
            sx = 2 * groupChromaX + tx - 2;
            sy = 2 * groupChromaY + ty;
        } else {
            const uint chromaIndex = index - lumaJobs;
            const bool isU = chromaIndex < chromaJobs;
            const uint planeIndex = isU ? chromaIndex : chromaIndex - chromaJobs;
            plane = isU ? 1 : 2;
            ty = 2 * (int(planeIndex) / chromaPairWidth);
            tx = 2 * (int(planeIndex) % chromaPairWidth);
            sx = groupChromaX + tx - 2;
            sy = groupChromaY + ty;
        }
        uvec2 first, second;
        filterVerticalPairRows(plane, sx, sy, first, second);
        if (plane == 0) {
            verticalY[ty][tx] = first.x;
            verticalY[ty][tx + 1] = first.y;
            verticalY[ty + 1][tx] = second.x;
            verticalY[ty + 1][tx + 1] = second.y;
        } else if (plane == 1) {
            verticalU[ty][tx] = first.x;
            verticalU[ty][tx + 1] = first.y;
            verticalU[ty + 1][tx] = second.x;
            verticalU[ty + 1][tx + 1] = second.y;
        } else {
            verticalV[ty][tx] = first.x;
            verticalV[ty][tx + 1] = first.y;
            verticalV[ty + 1][tx] = second.x;
            verticalV[ty + 1][tx + 1] = second.y;
        }
    }
    barrier();

    const int cx = int(gl_LocalInvocationID.x);
    const int cy = int(gl_LocalInvocationID.y);
    const int srcChromaX = groupChromaX + cx;
    const int srcChromaY = groupChromaY + cy;
    if (srcChromaX < (pc.srcWidth >> 1) && srcChromaY < (pc.srcHeight >> 1)) {
        const ivec4 u = filterHorizontal(verticalU[cy][cx], verticalU[cy][cx + 1],
                                         verticalU[cy][cx + 2], verticalU[cy][cx + 3],
                                         verticalU[cy][cx + 4], 1, srcChromaX, srcChromaY);
        const ivec4 v = filterHorizontal(verticalV[cy][cx], verticalV[cy][cx + 1],
                                         verticalV[cy][cx + 2], verticalV[cy][cx + 3],
                                         verticalV[cy][cx + 4], 2, srcChromaX, srcChromaY);

        for (int by = 0; by < 2; ++by) {
            for (int bx = 0; bx < 2; ++bx) {
                const int tx = 2 * cx + bx;
                const int ty = 2 * cy + by;
                const int sx = 2 * srcChromaX + bx;
                const int sy = 2 * srcChromaY + by;
                ivec4 luma =
                    filterHorizontal(verticalY[ty][tx], verticalY[ty][tx + 1], verticalY[ty][tx + 2],
                                     verticalY[ty][tx + 3], verticalY[ty][tx + 4], 0, sx, sy);
                if (addTemporalLuma) {
                    // The two words cover the same 2x2 block in the upscaled luma plane.
                    const int index =
                        pc.containerOffsetTemporalY + 2 * sy * pc.containerStrideTemporalY + sx;
                    luma.xy = saturateS16(luma.xy + unpack16bitInternals(temporalLuma.samples[index]));
                    luma.zw = saturateS16(
                        luma.zw + unpack16bitInternals(
                                      temporalLuma.samples[index + pc.containerStrideTemporalY]));
                }
                const int ci = 2 * by + bx;
                const uint packedUv = uint(toOutputValue(u[ci])) << outputBitDepth |
                                      uint(toOutputValue(v[ci])) << (2 * outputBitDepth);
                for (int i = 0; i < 4; ++i) {
                    const uint y = uint(toOutputValue(luma[i]));
                    yuvTile[2 * ty + (i >> 1)][2 * tx + (i & 1)] = y | packedUv;
                }
            }
        }
    }
    // Every invocation reaches the barrier, including those outside a partial output tile.
    barrier();

    // Linear pixel indices let adjacent invocations write adjacent pixels.
    for (int pixel = int(localIndex); pixel < outputTileWidth * outputTileHeight;
         pixel += int(workgroupSize)) {
        const int tx = pixel % outputTileWidth;
        const int ty = pixel / outputTileWidth;
        const ivec2 outputPixel = ivec2(groupChromaX * 4 + tx, groupChromaY * 4 + ty);
        if (outputPixel.x < pc.srcWidth * 2 && outputPixel.y < pc.srcHeight * 2) {
            const uint packed = yuvTile[ty][tx];
            const uint mask = uint(outputMax);
            const float y = float(packed & mask);
            const vec2 uv =
                vec2((packed >> outputBitDepth) & mask, (packed >> (2 * outputBitDepth)) & mask);
            imageStore(dstImage, outputPixel, vec4(yuvToRgb(y, uv), 1.0));
        }
    }
}
