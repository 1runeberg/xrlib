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
#include <xrlib/common.hpp>
#include <xrlib/utility_functions.hpp>

namespace xrlib
{
	TEST_CASE( "StringReset only clears the requested bytes", "[xrlib][core][strings]" )
	{
		char buffer[] = "abcde";
		StringReset( buffer + 1, 3 );

		CHECK( std::string_view( buffer, 5 ) == std::string_view( "a\0\0\0e", 5 ) );
	}

	TEST_CASE( "StringCopy needs room for the null terminator", "[xrlib][core][strings]" )
	{
		char buffer[] = "----!";
		const std::string sName = "app";

		SECTION( "The name and terminator fit" )
		{
			REQUIRE( StringCopy( buffer, 4, sName ) );
			CHECK( std::string_view( buffer, 5 ) == std::string_view( "app\0!", 5 ) );
		}

		SECTION( "Only the name fits" )
		{
			CHECK_FALSE( StringCopy( buffer, 3, sName ) );
			CHECK( std::string_view( buffer, 5 ) == std::string_view( "\0\0\0-!", 5 ) );
		}

		SECTION( "An empty string still needs a terminator" )
		{
			CHECK_FALSE( StringCopy( buffer, 0, std::string {} ) );
			CHECK( buffer[ 0 ] == '-' );

			REQUIRE( StringCopy( buffer, 1, std::string {} ) );
			CHECK( buffer[ 0 ] == '\0' );
			CHECK( buffer[ 1 ] == '-' );
		}
	}

	TEST_CASE( "StringCopy with an explicit length copies the requested bytes", "[xrlib][core][strings]" )
	{
		char buffer[] = "---!";
		const char source[] = { 'a', '\0', 'b' };

		REQUIRE( StringCopy( buffer, 3, source, 3 ) );
		CHECK( std::string_view( buffer, 4 ) == std::string_view( "a\0b!", 4 ) );

		CHECK_FALSE( StringCopy( buffer, 2, source, 3 ) );
		CHECK( std::string_view( buffer, 4 ) == std::string_view( "\0\0b!", 4 ) );
	}

	TEST_CASE( "Vulkan extension names are split in place", "[xrlib][core][strings]" )
	{
		char names[] = "VK_KHR_multiview VK_KHR_swapchain ";
		const auto vecNames = ConvertDelimitedCharArray( names, ' ' );

		REQUIRE( vecNames.size() == 2 );
		CHECK( vecNames[ 0 ] == &names[ 0 ] );
		CHECK( vecNames[ 1 ] == &names[ sizeof( "VK_KHR_multiview" ) ] );
		CHECK( std::string_view( vecNames[ 0 ] ) == "VK_KHR_multiview" );
		CHECK( std::string_view( vecNames[ 1 ] ) == "VK_KHR_swapchain" );

		char empty[] = "";
		CHECK( ConvertDelimitedCharArray( empty, ' ' ).empty() );
	}

	TEST_CASE( "FindStringInVector matches the full extension name", "[xrlib][core][strings]" )
	{
		std::vector< std::string > vecNames;
		std::string sName = "XR_KHR_vulkan_enable";
		CHECK_FALSE( FindStringInVector( vecNames, sName ) );

		vecNames.emplace_back( "XR_KHR_vulkan_enable2" );
		CHECK_FALSE( FindStringInVector( vecNames, sName ) );

		vecNames.push_back( sName );
		CHECK( FindStringInVector( vecNames, sName ) );
	}

	TEST_CASE( "Identity pose has no translation or rotation", "[xrlib][core]" )
	{
		const auto [orientation, position ] = IdentityPosef();

		CHECK( position.x == 0.f );
		CHECK( position.y == 0.f );
		CHECK( position.z == 0.f );

		CHECK( orientation.x == 0.f );
		CHECK( orientation.y == 0.f );
		CHECK( orientation.z == 0.f );
		CHECK( orientation.w == 1.f );
	}
}
