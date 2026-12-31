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
#include <xrvk/lighting.hpp>

namespace xrlib
{
	TEST_CASE( "Render mode and tonemap operator change independently", "[xrvk][lighting]" )
	{
		constexpr uint32_t unFlags = 0xa5a50000u;
		STonemapping settings { .tonemap = unFlags };

		settings.setRenderMode( ERenderMode::PBR );
		settings.setTonemapOperator( ETonemapOperator::ACES );
		CHECK( settings.getRenderMode() == ERenderMode::PBR );
		CHECK( settings.getTonemapOperator() == ETonemapOperator::ACES );

		settings.setTonemapOperator( ETonemapOperator::Reinhard );
		settings.setRenderMode( ERenderMode::BlinnPhong );
		CHECK( settings.getRenderMode() == ERenderMode::BlinnPhong );
		CHECK( settings.getTonemapOperator() == ETonemapOperator::Reinhard );

		settings.setRenderMode( ERenderMode::Unlit );
		settings.setTonemapOperator( ETonemapOperator::None );
		CHECK( settings.tonemap == unFlags );
	}

	TEST_CASE( "Point and spot lights have separate limits and can reuse cleared slots", "[xrvk][lighting]" )
	{
		SSceneLighting lighting;
		for ( uint32_t i = 0; i < MAX_POINT_LIGHTS; ++i )
			REQUIRE( lighting.addPointLight( { .intensity = 2.f } ) );

		CHECK_FALSE( lighting.addPointLight( { .intensity = 3.f } ) );
		CHECK( lighting.activePointLights == MAX_POINT_LIGHTS );
		CHECK( lighting.pointLights[ MAX_POINT_LIGHTS - 1 ].intensity == 2.f );

		for ( uint32_t i = 0; i < MAX_SPOT_LIGHTS; ++i )
			REQUIRE( lighting.addSpotLight( { .intensity = 4.f } ) );

		CHECK_FALSE( lighting.addSpotLight( { .intensity = 5.f } ) );
		CHECK( lighting.activeSpotLights == MAX_SPOT_LIGHTS );
		CHECK( lighting.spotLights[ MAX_SPOT_LIGHTS - 1 ].intensity == 4.f );

		lighting.clearLights();
		CHECK( lighting.activePointLights == 0 );
		CHECK( lighting.activeSpotLights == 0 );

		REQUIRE( lighting.addPointLight( { .intensity = 6.f } ) );
		REQUIRE( lighting.addSpotLight( { .intensity = 7.f } ) );
		CHECK( lighting.pointLights[ 0 ].intensity == 6.f );
		CHECK( lighting.spotLights[ 0 ].intensity == 7.f );
	}
} // namespace xrlib
