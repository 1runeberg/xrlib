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


#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <xrlib/data_types_bitmasks.hpp>

namespace xrlib
{
	TEMPLATE_TEST_CASE( "Bitmasks distinguish all requested flags from any flag", "[xrlib][core][bitmasks]", Flag8, Flag16 )
	{
		TestType flags;
		constexpr int nHighBit = 1 << ( std::numeric_limits< decltype( flags.flag ) >::digits - 1 );
		constexpr int nMask = nHighBit | 1;

		CHECK_FALSE( flags.IsAnySet( nMask ) );
		flags.Set( nHighBit );
		CHECK( flags.IsAnySet( nMask ) );
		CHECK_FALSE( flags.IsSet( nMask ) );

		flags.Set( 1 );
		CHECK( flags.IsSet( nMask ) );

		flags.Reset( nHighBit );
		CHECK( flags.IsSet( 1 ) );
		CHECK_FALSE( flags.IsAnySet( nHighBit ) );

		flags.Flip( nMask );
		CHECK( flags.flag == nHighBit );

		flags.Flip( nMask );
		CHECK( flags.flag == 1 );
	}
}
