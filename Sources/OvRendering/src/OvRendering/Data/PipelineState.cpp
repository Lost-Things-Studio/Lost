/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include "OvRendering/Data/PipelineState.h"

OvRendering::Data::PipelineState::PipelineState() :
	stencilWriteMask(0xFF),
	stencilFuncRef(0x00),
	stencilFuncMask(0xFF),
	stencilFuncOp(baregl::types::EComparaisonAlgorithm::ALWAYS),
	stencilOpFail(baregl::types::EOperation::KEEP),
	cullFace(baregl::types::ECullFace::BACK),
	depthOpFail(baregl::types::EOperation::KEEP),
	bothOpFail(baregl::types::EOperation::KEEP),
	rasterizationMode(baregl::types::ERasterizationMode::FILL),
	lineWidthPow2(0x00),
	depthFunc(baregl::types::EComparaisonAlgorithm::LESS),
	depthWriting(true),
	blending(false),
	culling(true),
	sampleAlphaToCoverage(false),
	polygonOffsetFill(false),
	multisample(true),
	depthTest(true),
	stencilTest(false),
	scissorTest(false),
	dither(false),
	colorWriting{ { true, true, true, true } },
	blendingSrcFactor(baregl::types::EBlendingFactor::SRC_ALPHA),
	blendingEquation(baregl::types::EBlendingEquation::FUNC_ADD),
	blendingDestFactor(baregl::types::EBlendingFactor::ONE_MINUS_SRC_ALPHA)
{
}

void OvRendering::Data::PipelineState::ApplyBlendMode(Settings::EBlendMode p_blendMode)
{
	using namespace baregl::types;

	switch (p_blendMode)
	{
	case Settings::EBlendMode::ADDITIVE:
		blendingSrcFactor = EBlendingFactor::SRC_ALPHA;
		blendingDestFactor = EBlendingFactor::ONE;
		blendingEquation = EBlendingEquation::FUNC_ADD;
		break;
	case Settings::EBlendMode::PREMULTIPLIED:
		blendingSrcFactor = EBlendingFactor::ONE;
		blendingDestFactor = EBlendingFactor::ONE_MINUS_SRC_ALPHA;
		blendingEquation = EBlendingEquation::FUNC_ADD;
		break;
	case Settings::EBlendMode::ALPHA:
	default:
		break;
	}
}
