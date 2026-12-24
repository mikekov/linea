// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Conversion data for filter and filter primitive enumerations
 *
 * Authors:
 *   Nicholas Bishop
 *
 * Copyright (C) 2007 authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter-enums.h"

#include <glibmm.h>
#include <glibmm/i18n.h>

using Linea::Util::EnumData;
using Linea::Util::EnumDataConverter;

namespace Linea {

// Blend modes are grouped with separators for the GTK and Qt selectors.
const int SP_CSS_BLEND_COUNT = SP_CSS_BLEND_ENDMODE + 5;
const EnumData<SPBlendMode> SPBlendModeData[SP_CSS_BLEND_COUNT] = {
    {SP_CSS_BLEND_NORMAL, NC_("BlendMode", "Normal"), "normal"},
    {SP_CSS_BLEND_ENDMODE, "-", "-"},
    {SP_CSS_BLEND_DARKEN, NC_("BlendMode", "Darken"), "darken"},
    {SP_CSS_BLEND_MULTIPLY, NC_("BlendMode", "Multiply"), "multiply"},
    {SP_CSS_BLEND_COLORBURN, NC_("BlendMode", "Color Burn"), "color-burn"},
    {SP_CSS_BLEND_ENDMODE, "-", "-"},
    {SP_CSS_BLEND_LIGHTEN, NC_("BlendMode", "Lighten"), "lighten"},
    {SP_CSS_BLEND_SCREEN, NC_("BlendMode", "Screen"), "screen"},
    {SP_CSS_BLEND_COLORDODGE, NC_("BlendMode", "Color Dodge"), "color-dodge"},
    {SP_CSS_BLEND_ENDMODE, "-", "-"},
    {SP_CSS_BLEND_OVERLAY, NC_("BlendMode", "Overlay"), "overlay"},
    {SP_CSS_BLEND_SOFTLIGHT, NC_("BlendMode", "Soft Light"), "soft-light"},
    {SP_CSS_BLEND_HARDLIGHT, NC_("BlendMode", "Hard Light"), "hard-light"},
    {SP_CSS_BLEND_ENDMODE, "-", "-"},
    {SP_CSS_BLEND_DIFFERENCE, NC_("BlendMode", "Difference"), "difference"},
    {SP_CSS_BLEND_EXCLUSION, NC_("BlendMode", "Exclusion"), "exclusion"},
    {SP_CSS_BLEND_ENDMODE, "-", "-"},
    {SP_CSS_BLEND_HUE, NC_("BlendMode", "Hue"), "hue"},
    {SP_CSS_BLEND_SATURATION, NC_("BlendMode", "Saturation"), "saturation"},
    {SP_CSS_BLEND_COLOR, NC_("BlendMode", "Color"), "color"},
    {SP_CSS_BLEND_LUMINOSITY, NC_("BlendMode", "Luminosity"), "luminosity"}};
const EnumDataConverter<SPBlendMode> SPBlendModeConverter(SPBlendModeData, SP_CSS_BLEND_COUNT);

} // namespace Linea

const EnumData<Linea::Filters::FilterPrimitiveType> FPData[Linea::Filters::NR_FILTER_ENDPRIMITIVETYPE] = {
    // clang-format off
    {Linea::Filters::NR_FILTER_BLEND,             _("Blend"),              "svg:feBlend"},
    {Linea::Filters::NR_FILTER_COLORMATRIX,       _("Color Matrix"),       "svg:feColorMatrix"},
    {Linea::Filters::NR_FILTER_COMPONENTTRANSFER, _("Component Transfer"), "svg:feComponentTransfer"},
    {Linea::Filters::NR_FILTER_COMPOSITE,         _("Composite"),          "svg:feComposite"},
    {Linea::Filters::NR_FILTER_CONVOLVEMATRIX,    _("Convolve Matrix"),    "svg:feConvolveMatrix"},
    {Linea::Filters::NR_FILTER_DIFFUSELIGHTING,   _("Diffuse Lighting"),   "svg:feDiffuseLighting"},
    {Linea::Filters::NR_FILTER_DISPLACEMENTMAP,   _("Displacement Map"),   "svg:feDisplacementMap"},
    {Linea::Filters::NR_FILTER_DROPSHADOW,        _("Drop Shadow"),        "svg:feDropShadow"},
    {Linea::Filters::NR_FILTER_FLOOD,             _("Flood"),              "svg:feFlood"},
    {Linea::Filters::NR_FILTER_GAUSSIANBLUR,      _("Gaussian Blur"),      "svg:feGaussianBlur"},
    {Linea::Filters::NR_FILTER_IMAGE,             _("Image"),              "svg:feImage"},
    {Linea::Filters::NR_FILTER_MERGE,             _("Merge"),              "svg:feMerge"},
    {Linea::Filters::NR_FILTER_MORPHOLOGY,        _("Morphology"),         "svg:feMorphology"},
    {Linea::Filters::NR_FILTER_OFFSET,            _("Offset"),             "svg:feOffset"},
    {Linea::Filters::NR_FILTER_SPECULARLIGHTING,  _("Specular Lighting"),  "svg:feSpecularLighting"},
    {Linea::Filters::NR_FILTER_TILE,              _("Tile"),               "svg:feTile"},
    {Linea::Filters::NR_FILTER_TURBULENCE,        _("Turbulence"),         "svg:feTurbulence"}
    // clang-format on
};
const EnumDataConverter<Linea::Filters::FilterPrimitiveType>
    FPConverter(FPData, Linea::Filters::NR_FILTER_ENDPRIMITIVETYPE);

const EnumData<FilterPrimitiveInput> FPInputData[FPINPUT_END] = {
    // clang-format off
    {FPINPUT_SOURCEGRAPHIC,     _("Source Graphic"),     "SourceGraphic"},
    {FPINPUT_SOURCEALPHA,       _("Source Alpha"),       "SourceAlpha"},
    {FPINPUT_BACKGROUNDIMAGE,   _("Background Image"),   "BackgroundImage"},
    {FPINPUT_BACKGROUNDALPHA,   _("Background Alpha"),   "BackgroundAlpha"},
    {FPINPUT_FILLPAINT,         _("Fill Paint"),         "FillPaint"},
    {FPINPUT_STROKEPAINT,       _("Stroke Paint"),       "StrokePaint"},
    // clang-format on
};
const EnumDataConverter<FilterPrimitiveInput> FPInputConverter(FPInputData, FPINPUT_END);

const EnumData<Linea::Filters::FilterColorMatrixType> ColorMatrixTypeData[Linea::Filters::COLORMATRIX_ENDTYPE] = {
    // clang-format off
    {Linea::Filters::COLORMATRIX_MATRIX,           _("Matrix"),             "matrix"},
    {Linea::Filters::COLORMATRIX_SATURATE,         _("Saturate"),           "saturate"},
    {Linea::Filters::COLORMATRIX_HUEROTATE,        _("Hue Rotate"),         "hueRotate"},
    {Linea::Filters::COLORMATRIX_LUMINANCETOALPHA, _("Luminance to Alpha"), "luminanceToAlpha"}
    // clang-format on
};
const EnumDataConverter<Linea::Filters::FilterColorMatrixType>
    ColorMatrixTypeConverter(ColorMatrixTypeData, Linea::Filters::COLORMATRIX_ENDTYPE);

// feComposite
const EnumData<FeCompositeOperator> CompositeOperatorData[COMPOSITE_ENDOPERATOR] = {
    // clang-format off
    {COMPOSITE_DEFAULT,          _("Default"),         ""                 },
    {COMPOSITE_OVER,             _("Over"),            "over"             },
    {COMPOSITE_IN,               _("In"),              "in"               },
    {COMPOSITE_OUT,              _("Out"),             "out"              },
    {COMPOSITE_ATOP,             _("Atop"),            "atop"             },
    {COMPOSITE_XOR,              _("XOR"),             "xor"              },
    {COMPOSITE_LIGHTER,          _("Lighter"),         "lighter"          },
    {COMPOSITE_ARITHMETIC,       _("Arithmetic"),      "arithmetic"       }
    // clang-format on
};
const EnumDataConverter<FeCompositeOperator> CompositeOperatorConverter(CompositeOperatorData, COMPOSITE_ENDOPERATOR);

// feComponentTransfer
const EnumData<Linea::Filters::FilterComponentTransferType>
    ComponentTransferTypeData[Linea::Filters::COMPONENTTRANSFER_TYPE_ERROR] = {
        // clang-format off
    {Linea::Filters::COMPONENTTRANSFER_TYPE_IDENTITY, _("Identity"), "identity"},
    {Linea::Filters::COMPONENTTRANSFER_TYPE_TABLE,    _("Table Lookup"),    "table"},
    {Linea::Filters::COMPONENTTRANSFER_TYPE_DISCRETE, _("Discrete Values"), "discrete"},
    {Linea::Filters::COMPONENTTRANSFER_TYPE_LINEAR,   _("Linear"),   "linear"},
    {Linea::Filters::COMPONENTTRANSFER_TYPE_GAMMA,    _("Gamma"),    "gamma"},
        // clang-format on
};
const EnumDataConverter<Linea::Filters::FilterComponentTransferType>
    ComponentTransferTypeConverter(ComponentTransferTypeData, Linea::Filters::COMPONENTTRANSFER_TYPE_ERROR);

// feConvolveMatrix
const EnumData<Linea::Filters::FilterConvolveMatrixEdgeMode>
    ConvolveMatrixEdgeModeData[Linea::Filters::CONVOLVEMATRIX_EDGEMODE_ENDTYPE] = {
        // clang-format off
    {Linea::Filters::CONVOLVEMATRIX_EDGEMODE_DUPLICATE, _("Duplicate"), "duplicate"},
    {Linea::Filters::CONVOLVEMATRIX_EDGEMODE_WRAP,      _("Wrap"),      "wrap"},
    {Linea::Filters::CONVOLVEMATRIX_EDGEMODE_NONE,      C_("Convolve matrix, edge mode", "None"),      "none"}
        // clang-format on
};
const EnumDataConverter<Linea::Filters::FilterConvolveMatrixEdgeMode>
    ConvolveMatrixEdgeModeConverter(ConvolveMatrixEdgeModeData, Linea::Filters::CONVOLVEMATRIX_EDGEMODE_ENDTYPE);

// feDisplacementMap
const EnumData<FilterDisplacementMapChannelSelector> DisplacementMapChannelData[DISPLACEMENTMAP_CHANNEL_ENDTYPE] = {
    // clang-format off
    {DISPLACEMENTMAP_CHANNEL_RED, _("Red"),   "R"},
    {DISPLACEMENTMAP_CHANNEL_GREEN, _("Green"), "G"},
    {DISPLACEMENTMAP_CHANNEL_BLUE, _("Blue"),  "B"},
    {DISPLACEMENTMAP_CHANNEL_ALPHA, _("Alpha"), "A"}
    // clang-format on
};
const EnumDataConverter<FilterDisplacementMapChannelSelector>
    DisplacementMapChannelConverter(DisplacementMapChannelData, DISPLACEMENTMAP_CHANNEL_ENDTYPE);

// feMorphology
const EnumData<Linea::Filters::FilterMorphologyOperator>
    MorphologyOperatorData[Linea::Filters::MORPHOLOGY_OPERATOR_END] = {
        // clang-format off
    {Linea::Filters::MORPHOLOGY_OPERATOR_ERODE,  _("Erode"),   "erode"},
    {Linea::Filters::MORPHOLOGY_OPERATOR_DILATE, _("Dilate"),  "dilate"}
        // clang-format on
};
const EnumDataConverter<Linea::Filters::FilterMorphologyOperator>
    MorphologyOperatorConverter(MorphologyOperatorData, Linea::Filters::MORPHOLOGY_OPERATOR_END);

// feTurbulence
const EnumData<Linea::Filters::FilterTurbulenceType> TurbulenceTypeData[Linea::Filters::TURBULENCE_ENDTYPE] = {
    // clang-format off
    {Linea::Filters::TURBULENCE_FRACTALNOISE, _("Fractal Noise"), "fractalNoise"},
    {Linea::Filters::TURBULENCE_TURBULENCE,   _("Turbulence"),    "turbulence"}
    // clang-format on
};
const EnumDataConverter<Linea::Filters::FilterTurbulenceType>
    TurbulenceTypeConverter(TurbulenceTypeData, Linea::Filters::TURBULENCE_ENDTYPE);

// Light source
const EnumData<LightSource> LightSourceData[LIGHT_ENDSOURCE] = {
    // clang-format off
    {LIGHT_DISTANT, _("Distant Light"), "svg:feDistantLight"},
    {LIGHT_POINT,   _("Point Light"),   "svg:fePointLight"},
    {LIGHT_SPOT,    _("Spot Light"),    "svg:feSpotLight"}
    // clang-format on
};
const EnumDataConverter<LightSource> LightSourceConverter(LightSourceData, LIGHT_ENDSOURCE);
