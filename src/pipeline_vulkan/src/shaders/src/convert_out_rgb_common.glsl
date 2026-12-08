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

// The including shader supplies the colour coefficients in its push-constant block.
// Y'CbCr sample values -> R'G'B' in [0,1].
vec3 yuvToRgb(float ySampleValue, vec2 uvSampleValue)
{
    const float yf = (ySampleValue - pc.lumaOffset) * pc.lumaScale;
    const vec2 uv = (uvSampleValue - pc.chromaOffset) * pc.chromaScale;
    return clamp(vec3(yf + pc.crToR * uv.y, yf - pc.cbToG * uv.x - pc.crToG * uv.y, yf + pc.cbToB * uv.x),
                 vec3(0.0), vec3(1.0));
}
