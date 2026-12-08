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

// Fixed-format output shaders derive their quantization constants at compile time.
const int outputShift = 15 - outputBitDepth;
const int outputRounding = (1 << outputShift) / 2;
const int outputMax = (1 << outputBitDepth) - 1;

int clampOutput(int value) { return clamp(value, 0, outputMax); }

int toOutputValue(int value)
{
    return clamp((value + 0x4000 + outputRounding) >> outputShift, 0, outputMax);
}

uvec2 toOutputValue(ivec2 values)
{
    const ivec2 rounded = values + ivec2(0x4000 + outputRounding);
    return uvec2(clamp(rounded >> ivec2(outputShift), ivec2(0), ivec2(outputMax)));
}

uvec4 toOutputValue(ivec4 values)
{
    const ivec4 rounded = values + ivec4(0x4000 + outputRounding);
    return uvec4(clamp(rounded >> ivec4(outputShift), ivec4(0), ivec4(outputMax)));
}
