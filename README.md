# LCEVC Decoder SDK

## Overview

LCEVCdec is V-Nova’s decoder SDK for MPEG-5 Part 2 Low Complexity Enhancement Video Coding
(LCEVC). It conforms to the decoding requirements of the LCEVC standard. Its C API takes
decoded pictures from a separate base decoder and encoded LCEVC enhancement data, and
produces enhanced pictures.

![LCEVC decoding flow](docs/img/block_diagram.svg)

For an introduction to LCEVC, see the [V-Nova LCEVC SDK overview](https://docs.v-nova.com/technologies/mpeg-5.lcevc/v-nova-lcevc/lcevc-sdk-overview).

## Decoder capabilities

- **Decode pipelines.** The default SDK build enables the CPU pipeline. The Vulkan pipeline
  requires an explicit build option. Please refer to the [build options](docs/building.md#build-options).
- **Base picture layouts.** The decoder accepts planar YUV and 8-bit NV12 base pictures.
  Supported layouts depend on the decode pipeline and buffer type. Please refer to the supported
  [picture formats](https://lcevcdec.readthedocs.io/en/latest/api.html#_CPPv417LCEVC_ColorFormat) and
  [Android buffer and output formats](https://lcevcdec.readthedocs.io/en/latest/android_integration.html) for additional Android
  picture I/O support.
- **Bit depth.** Planar YUV picture formats support bit depths of up to 14 bits per component.
  The enhanced picture format depends on the input stream, decode pipeline, and output buffer type.
- **Color and HDR metadata.** The picture descriptor specifies color primaries, including
  BT.709 and BT.2020, transfer characteristics, matrix coefficients, and high dynamic range
  (HDR) static metadata. Please refer to the [supported color formats](https://lcevcdec.readthedocs.io/en/latest/api.html#_CPPv420LCEVC_ColorPrimaries).

## Documentation

- **Build instructions.** The build guide specifies the prerequisites and procedures for
  building and installing the SDK, including platform-specific builds, samples, and tests.
  Please refer to the [build guide](docs/building.md).
- **API and configuration.** The SDK documentation describes the public C API, the decoder
  lifecycle, and runtime configuration options. Please refer to the [SDK overview](https://lcevcdec.readthedocs.io/en/latest/overview.html), the
  [API reference and configuration options](https://lcevcdec.readthedocs.io/en/latest/api.html), and the [public C API header](src/api/include/LCEVC/lcevc_dec.h).
- **LCEVC Extractor.** This C utility API helps decoder integrations distinguish base-layer
  data from LCEVC enhancement data in an encoded video stream. It extracts enhancement data
  carried in supplemental enhancement information (SEI) messages or in dedicated LCEVC network
  abstraction layer (NAL) units interleaved with base-layer NAL units. The integration can
  also remove the extracted enhancement data from the input buffer before sending the remaining
  data to the base decoder. Please refer to the [extract docs](https://lcevcdec.readthedocs.io/en/latest/extract.html) for an integration guide.
- **Sample code.** The standalone C++ sample demonstrates how to use the decoder API to decode
  an LCEVC-enhanced stream and write enhanced pictures to a file. Please refer to the document
  [C++ sample](src/sample_cpp/standalone/README.md).
- **Licenses.** The SDK license file contains the BSD-3-Clause-Clear license terms. Please refer
  to the document [SDK license](LICENSE.md) and the [third-party license files](licenses/).

### Project integrations

- **FFmpeg.** Upstream FFmpeg provides LCEVC enhancement decoding when built with
  `--enable-liblcevc-dec`. Please refer to
  [FFmpeg's documentation](https://www.ffmpeg.org/general.html#LCEVCdec).
- **GStreamer.** The integration guide describes how to build the upstream LCEVC decoder plugin
  and run an example playback pipeline. Please refer to the document
  [GStreamer decoder build guide](https://docs.v-nova.com/technologies/mpeg-5.lcevc/integrations/gstreamer/lcevc-decoder-build)
  and the [upstream GStreamer LCEVC decoder README](https://gitlab.freedesktop.org/gstreamer/gstreamer/-/blob/main/subprojects/gst-plugins-bad/ext/lcevcdecoder/README.md).
- **AndroidX Media3 (ExoPlayer).** V-Nova’s AndroidX Media3 project includes an LCEVC decoder
  extension for ExoPlayer. The JNI wrapper guide describes how to build the native SDK
  dependency from this repository. Please refer to
  [V-Nova LCEVC AndroidX Media project README](https://github.com/v-novaltd/lcevc-androidx-media#readme)
  and the [JNI wrapper build instructions](wrappers/jni/README.md).

## Notice

Copyright © V-Nova Limited 2014-2026

Additional Information and Restrictions

* The LCEVCdec software is licensed under the BSD-3-CLAUSE-CLEAR License
* The LCEVCdec software is a stand-alone project and is NOT A CONTRIBUTION to any other project.
* If the software is incorporated into another project, THE TERMS OF THE BSD 3-Clause Clear License and the additional licensing information contained in this folder MUST BE MAINTAINED, AND THE SOFTWARE DOES NOT AND MUST NOT ADOPT THE LICENSE OF THE INCORPORATING PROJECT.
* ANY ONWARD DISTRIBUTION, WHETHER STAND-ALONE OR AS PART OF ANY OTHER PROJECT, REMAINS SUBJECT TO THE EXCLUSION OF PATENT LICENSES PROVISION OF THIS BSD-3-CLAUSE-CLEAR LICENSE. For enquiries about patent licenses, please contact legal@v-nova.com.

This software uses libraries from the FFmpeg project under the LGPLv2.1
