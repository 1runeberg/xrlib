/*
 * Copyright 2026-27 Rune Berg
 * https://github.com/1runeberg | http://runeberg.io | https://runeberg.social | https://www.youtube.com/@1RuneBerg
 * Licensed under Apache 2.0: https://www.apache.org/licenses/LICENSE-2.0
 * SPDX-License-Identifier: Apache-2.0
 *
 * This work is the next iteration of OpenXRProvider (v1, v2)
 * OpenXRProvider (v1): Released 2021 -  https://github.com/1runeberg/OpenXRProvider
 * OpenXRProvider (v2): Released 2022 - https://github.com/1runeberg/OpenXRProvider_v2/
 * v1 & v2 licensed under MIT: https://opensource.org/license/mit
*/


#include <catch2/catch_test_macros.hpp>
#include <stdexcept>
#include <xrvk/mesh.hpp>

namespace xrlib
{
	TEST_CASE( "Updating texture slots preserves UV and sRGB flags alongside the alpha mode", "[xrvk][mesh][materials]" )
	{
		SMaterial material;
		material.baseColorTexture = 0;
		material.normalTexture = 1;
		material.emissiveTexture = 2;

		constexpr uint32_t unFlags = ( TEXTURE_NORMAL_BIT << TEXTURE_UV1_SHIFT ) | TEXTURE_BASE_COLOR_SRGB_BIT;
		material.setTextureFlag( unFlags, true );
		material.setAlphaMode( EAlphaMode::Blend );
		material.updateTextureFlags();
		CHECK( material.getAlphaMode() == EAlphaMode::Blend );
		CHECK( ( material.textureFlags & ~ALPHA_MODE_MASK ) == ( unFlags | TEXTURE_BASE_COLOR_BIT | TEXTURE_NORMAL_BIT | TEXTURE_EMISSIVE_BIT ) );

		material.emissiveTexture = -1;
		material.metallicRoughnessTexture = 3;
		material.occlusionTexture = 4;
		material.updateTextureFlags();
		material.setAlphaMode( EAlphaMode::Mask );
		CHECK( material.getAlphaMode() == EAlphaMode::Mask );

		material.setAlphaMode( EAlphaMode::Opaque );
		CHECK( material.textureFlags == ( unFlags | TEXTURE_BASE_COLOR_BIT | TEXTURE_NORMAL_BIT | TEXTURE_METALLIC_ROUGH_BIT | TEXTURE_OCCLUSION_BIT ) );
	}

	TEST_CASE( "Child joints inherit the parent transform before its inverse bind is applied", "[xrvk][mesh][skinning]" )
	{
		SSkin skin { .joints = { 5, 9 }, .hierarchy = { { 1, { 0 } } } };
		skin.inverseBindMatrices.resize( 2 );
		XrMatrix4x4f_CreateTranslation( &skin.inverseBindMatrices[ 0 ], -1.f, 0.f, 0.f );
		XrMatrix4x4f_CreateTranslation( &skin.inverseBindMatrices[ 1 ], -2.f, 0.f, 0.f );

		constexpr XrPosef child { .orientation = { .w = 1.f }, .position = { .x = 3.f } };
		constexpr XrPosef parent { .orientation = { .w = 1.f }, .position = { .x = 4.f } };
		skin.UpdateMatrices( { child, parent } );

		REQUIRE( skin.matrices.size() == 2 );
		CHECK( skin.matrices[ 0 ].m[ 12 ] == 6.f );
		CHECK( skin.matrices[ 1 ].m[ 12 ] == 2.f );
	}

	TEST_CASE( "Joint updates reject incomplete poses and invalid hierarchies", "[xrvk][mesh][skinning]" )
	{
		SSkin skin { .joints = { 3, 5 } };
		const std::vector< XrPosef > vecPoses( 2, XrPosef { .orientation = { .w = 1.f } } );

		CHECK_THROWS_AS( skin.UpdateMatrices( nullptr ), std::invalid_argument );
		CHECK_THROWS_AS( skin.UpdateMatrices( { vecPoses.front() } ), std::invalid_argument );

		skin.hierarchy = { { 0, { 1 } }, { 1, { 0 } } };
		CHECK_THROWS_AS( skin.UpdateMatrices( vecPoses ), std::invalid_argument );

		skin.hierarchy = { { 2, { 0 } } };
		CHECK_THROWS_AS( skin.UpdateMatrices( vecPoses ), std::out_of_range );
	}
} // namespace xrlib
