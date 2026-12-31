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
#include <xrlib/ext/EXT/hand_joints_motion_range.hpp>

namespace xrlib::EXT
{
	TEST_CASE( "Hand joint motion range info keeps the requested range", "[xrlib][extensions][hand_tracking]" )
	{
		constexpr auto xrRange = XR_HAND_JOINTS_MOTION_RANGE_CONFORMING_TO_CONTROLLER_EXT;
		const auto [type, next, handJointsMotionRange ] = CHandJointsMotionRange::GetHandJointsMotionRangeInfo( xrRange );

		CHECK( type == XR_TYPE_HAND_JOINTS_MOTION_RANGE_INFO_EXT );
		CHECK( next == nullptr );
		CHECK( handJointsMotionRange == xrRange );
	}
}
