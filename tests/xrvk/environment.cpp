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
#include <xrvk/environment.hpp>

namespace xrlib
{
	TEST_CASE( "Baked lighting preserves cube faces and BRDF pixels across mip levels", "[xrvk][environment]" )
	{
		constexpr SEnvironmentBakeConfig config { .diffuseSize = 1, .specularSize = 2, .lutSize = 2, .sampleCount = 4 };
		const std::vector< float > vecRgb { 1.f, 0.5f, 0.f, 0.f, 0.5f, 1.f };
		const auto data = BakeEnvironment( vecRgb, 2, 1, config );
		REQUIRE( IsValidEnvironment( data ) );
		CHECK( data.diffuse.pixels.size() == 6 * 4 );
		CHECK( data.specular.levels == 2 );
		CHECK( data.specular.pixels.size() == ( 2 * 2 + 1 ) * 6 * 4 );
		CHECK( data.brdf.pixels.size() == 2 * 2 * 4 );

		const auto decoded = DecodeEnvironment( EncodeEnvironment( data ) );
		CHECK( decoded.diffuse.pixels == data.diffuse.pixels );
		CHECK( decoded.specular.levels == data.specular.levels );
		CHECK( decoded.specular.pixels == data.specular.pixels );
		CHECK( decoded.brdf.pixels == data.brdf.pixels );
	}

	TEST_CASE( "Environment data needs complete images and a matching payload", "[xrvk][environment]" )
	{
		auto data = CEnvironmentLighting::DisabledData();
		REQUIRE( IsValidEnvironment( data ) );
		auto vecBytes = EncodeEnvironment( data );

		SECTION( "Missing cube face" )
		{
			data.diffuse.pixels.resize( 5 * 4 );
			CHECK_FALSE( IsValidEnvironment( data ) );
			CHECK_THROWS_AS( EncodeEnvironment( data ), std::invalid_argument );
		}

		SECTION( "Truncated pixels" )
		{
			vecBytes.pop_back();
			CHECK_THROWS_AS( DecodeEnvironment( vecBytes ), std::invalid_argument );
		}

		SECTION( "Trailing bytes" )
		{
			vecBytes.push_back( 0 );
			CHECK_THROWS_AS( DecodeEnvironment( vecBytes ), std::invalid_argument );
		}
	}

	TEST_CASE( "Background pixels keep their cube face order and little endian layout", "[xrvk][environment]" )
	{
		const SEnvironmentBackground background { .size = 1, .pixels = { 1, 2, 3, 4, 5, 0x12345678u } };
		auto vecBytes = EncodeBackground( background );
		REQUIRE( vecBytes.size() >= 4 );
		CHECK( vecBytes[ vecBytes.size() - 4 ] == 0x78 );
		CHECK( vecBytes.back() == 0x12 );

		const auto [ unSize, vecPixels ] = DecodeBackground( vecBytes );
		CHECK( unSize == background.size );
		CHECK( vecPixels == background.pixels );
		CHECK_THROWS_AS( DecodeEnvironment( vecBytes ), std::invalid_argument );

		vecBytes.pop_back();
		CHECK_THROWS_AS( DecodeBackground( vecBytes ), std::invalid_argument );
	}
} // namespace xrlib
