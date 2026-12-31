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
#include <string_view>
#include <type_traits>
#include <xrlib/data_types.hpp>

namespace xrlib
{
	static_assert( std::is_same_v< XrVersion32, uint32_t > );
	static_assert( std::is_same_v< XrHandleType, uint64_t > );

	TEST_CASE( "32-bit versions keep each version field separate", "[xrlib][core][version]" )
	{
		constexpr XrVersion32 version = XR_MAKE_VERSION32( 0x201u, 0x155u, 0xabcu );

		CHECK( XR_VERSION_MAJOR32( version ) == 0x201u );
		CHECK( XR_VERSION_MINOR32( version ) == 0x155u );
		CHECK( XR_VERSION_PATCH32( version ) == 0xabcu );
		CHECK( XR_MAKE_VERSION32( 0x3ffu, 0x3ffu, 0xfffu ) == UINT32_MAX );
	}

	TEST_CASE( "Structure lookup returns the first match in the OpenXR chain", "[xrlib][core][structures]" )
	{
		const XrBaseInStructure tail { .type = XR_TYPE_COMPOSITION_LAYER_DEPTH_INFO_KHR, .next = nullptr };
		const XrBaseInStructure first { .type = XR_TYPE_COMPOSITION_LAYER_DEPTH_INFO_KHR, .next = &tail };
		const XrBaseInStructure head { .type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW, .next = &first };

		CHECK( GetStructureFromChain< XrBaseInStructure >( head, head.type ) == &head );
		CHECK( GetStructureFromChain< XrBaseInStructure >( head, first.type ) == &first );
		CHECK( GetStructureFromChain< XrBaseInStructure >( head, XR_TYPE_SESSION_CREATE_INFO ) == nullptr );
	}

	TEST_CASE( "Vector length and distance include all components", "[xrlib][core][math]" )
	{
		constexpr XrVector4f vector { .x = -1.f, .y = 2.f, .z = -2.f, .w = 4.f };
		CHECK( GetLength( &vector ) == 5.f );

		XrVector3f a { .x = 1.f, .y = 2.f, .z = 3.f };
		XrVector3f b { .x = -1.f, .y = 5.f, .z = -3.f };
		CHECK( GetDistance( a, b ) == 7.f );
		CHECK( GetDistance( b, a ) == 7.f );
		CHECK( GetDistance( a, a ) == 0.f );
	}

	TEST_CASE( "OpenXR enum names match the header definitions", "[xrlib][core][enums]" )
	{
		CHECK( std::string_view( XrEnumToString( XR_ERROR_SESSION_LOST ) ) == "XR_ERROR_SESSION_LOST" );
		CHECK( std::string_view( XrEnumToString( XR_SESSION_STATE_READY ) ) == "XR_SESSION_STATE_READY" );
		CHECK( std::string_view( XrEnumToString( XR_REFERENCE_SPACE_TYPE_STAGE ) ) == "XR_REFERENCE_SPACE_TYPE_STAGE" );
		CHECK( std::string_view( XrEnumToString( XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO ) ) == "XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO" );
	}
}
