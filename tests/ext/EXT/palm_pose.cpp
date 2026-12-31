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
#include <mocks/openxr.hpp>
#include <xrlib/ext/EXT/palm_pose.hpp>

namespace xrlib::EXT
{
	TEST_CASE_METHOD( test::SOpenXRMock, "Palm pose uses the EXT palm pose extension name", "[xrlib][extensions][palm_pose]" )
	{
		CPalmPose palm( xrInstance );
		CHECK( palm.GetName() == XR_EXT_PALM_POSE_EXTENSION_NAME );
	}
}
