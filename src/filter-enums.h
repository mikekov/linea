// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_LINEA_FILTER_ENUMS_H
#define SEEN_LINEA_FILTER_ENUMS_H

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

#include "display/nr-filter-blend.h"
#include "display/nr-filter-colormatrix.h"
#include "display/nr-filter-component-transfer.h"
#include "display/nr-filter-composite.h"
#include "display/nr-filter-convolve-matrix.h"
#include "display/nr-filter-morphology.h"
#include "display/nr-filter-turbulence.h"
#include "display/nr-filter-types.h"
#include "object/filters/displacementmap.h"
#include "util/enums.h"

namespace Linea {
extern const Util::EnumDataConverter<SPBlendMode> SPBlendModeConverter;
}

// Filter primitives
extern const Linea::Util::EnumData<Linea::Filters::FilterPrimitiveType>
    FPData[Linea::Filters::NR_FILTER_ENDPRIMITIVETYPE];
extern const Linea::Util::EnumDataConverter<Linea::Filters::FilterPrimitiveType> FPConverter;

enum FilterPrimitiveInput {
    FPINPUT_SOURCEGRAPHIC,
    FPINPUT_SOURCEALPHA,
    FPINPUT_BACKGROUNDIMAGE,
    FPINPUT_BACKGROUNDALPHA,
    FPINPUT_FILLPAINT,
    FPINPUT_STROKEPAINT,
    FPINPUT_END
};

extern const Linea::Util::EnumData<FilterPrimitiveInput> FPInputData[FPINPUT_END];
extern const Linea::Util::EnumDataConverter<FilterPrimitiveInput> FPInputConverter;

// ColorMatrix type
extern const Linea::Util::EnumData<Linea::Filters::FilterColorMatrixType>
    ColorMatrixTypeData[Linea::Filters::COLORMATRIX_ENDTYPE];
extern const Linea::Util::EnumDataConverter<Linea::Filters::FilterColorMatrixType> ColorMatrixTypeConverter;
// ComponentTransfer type
extern const Linea::Util::EnumData<Linea::Filters::FilterComponentTransferType>
    ComponentTransferTypeData[Linea::Filters::COMPONENTTRANSFER_TYPE_ERROR];
extern const Linea::Util::EnumDataConverter<Linea::Filters::FilterComponentTransferType>
    ComponentTransferTypeConverter;
// Composite operator
extern const Linea::Util::EnumData<FeCompositeOperator> CompositeOperatorData[COMPOSITE_ENDOPERATOR];
extern const Linea::Util::EnumDataConverter<FeCompositeOperator> CompositeOperatorConverter;
// ConvolveMatrix edgeMode
extern const Linea::Util::EnumData<Linea::Filters::FilterConvolveMatrixEdgeMode>
    ConvolveMatrixEdgeModeData[Linea::Filters::CONVOLVEMATRIX_EDGEMODE_ENDTYPE];
extern const Linea::Util::EnumDataConverter<Linea::Filters::FilterConvolveMatrixEdgeMode>
    ConvolveMatrixEdgeModeConverter;
// DisplacementMap channel
extern const Linea::Util::EnumData<FilterDisplacementMapChannelSelector> DisplacementMapChannelData[4];
extern const Linea::Util::EnumDataConverter<FilterDisplacementMapChannelSelector> DisplacementMapChannelConverter;
// Morphology operator
extern const Linea::Util::EnumData<Linea::Filters::FilterMorphologyOperator>
    MorphologyOperatorData[Linea::Filters::MORPHOLOGY_OPERATOR_END];
extern const Linea::Util::EnumDataConverter<Linea::Filters::FilterMorphologyOperator> MorphologyOperatorConverter;
// Turbulence type
extern const Linea::Util::EnumData<Linea::Filters::FilterTurbulenceType>
    TurbulenceTypeData[Linea::Filters::TURBULENCE_ENDTYPE];
extern const Linea::Util::EnumDataConverter<Linea::Filters::FilterTurbulenceType> TurbulenceTypeConverter;
// Lighting
enum LightSource { LIGHT_DISTANT, LIGHT_POINT, LIGHT_SPOT, LIGHT_ENDSOURCE };
extern const Linea::Util::EnumData<LightSource> LightSourceData[LIGHT_ENDSOURCE];
extern const Linea::Util::EnumDataConverter<LightSource> LightSourceConverter;

#endif
