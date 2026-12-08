###############
Extract Utility
###############

.. include:: ../../src/extract/LCEVC_Extractor_Integration_Guide.md
   :parser: myst_parser.sphinx_
   :start-after: # LCEVC Extractor Integration Guide
   :end-before: ## Standard integration

Standard Integration
____________________

.. include:: ../../src/extract/LCEVC_Extractor_Integration_Guide.md
   :parser: myst_parser.sphinx_
   :start-after: ## Standard integration
   :end-before: ## Advanced integration


Enums
#####

.. doxygenenum:: LCEVC_CodecType

.. doxygenenum:: LCEVC_NALFormat

Functions
#########

.. doxygenfunction:: LCEVC_extractEnhancementFromNAL

.. doxygenfunction:: LCEVC_extractAndRemoveEnhancementFromNAL

.. doxygenfunction:: LCEVC_extractEnhancementFromNALIfKeyframe

.. doxygenfunction:: LCEVC_extractAndRemoveEnhancementFromNALIfKeyframe


Advanced Integration
____________________

.. include:: ../../src/extract/LCEVC_Extractor_Integration_Guide.md
   :parser: myst_parser.sphinx_
   :start-after: # Advanced integration

Extraction errors
#################

.. doxygenenum:: LCEVC_ExtractError

Advanced API functions
######################

.. doxygenfunction:: LCEVC_identifyLcevcNalUnit

.. doxygenfunction:: LCEVC_classifyNalUnit

.. doxygenfunction:: LCEVC_extractSearchForBaseKeyframe

.. doxygenfunction:: LCEVC_extractGetNalUnitHeaderSize

.. doxygenfunction:: LCEVC_extractFindNextFramedNalUnit

.. doxygenfunction:: LCEVC_extractFindNextNalUnit

.. doxygenfunction:: LCEVC_extractRemoveNalUnit

.. doxygenfunction:: LCEVC_extractEnhancementFromNalSpan

.. doxygenfunction:: LCEVC_validateEnhancementPayload

.. doxygenfunction:: LCEVC_extractAccessUnit
