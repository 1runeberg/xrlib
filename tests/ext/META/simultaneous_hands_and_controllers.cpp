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
#include <xrlib/ext/META/simultaneous_hands_and_controllers.hpp>

namespace xrlib::META
{
	namespace
	{
		struct STrackingTest : test::SOpenXRMock
		{
			XrBaseInStructure next {};
		};
	} // namespace

	TEST_CASE_METHOD( STrackingTest, "Simultaneous tracking forwards the next chain and pause errors", "[xrlib][extensions][simultaneous_hands_and_controllers]" )
	{
		MOCK_XR( xrResumeSimultaneousHandsAndControllersTrackingMETA, []( XrSession session, const XrSimultaneousHandsAndControllersTrackingResumeInfoMETA *pInfo )
		{
			CHECK( session == pCurrent->xrSession );
			CHECK( pInfo->type == XR_TYPE_SIMULTANEOUS_HANDS_AND_CONTROLLERS_TRACKING_RESUME_INFO_META );
			CHECK( pInfo->next == &Current< STrackingTest >().next );
			return XR_SUCCESS;
		} );
		MOCK_XR( xrPauseSimultaneousHandsAndControllersTrackingMETA, []( XrSession session, const XrSimultaneousHandsAndControllersTrackingPauseInfoMETA *pInfo )
		{
			CHECK( session == pCurrent->xrSession );
			CHECK( pInfo->type == XR_TYPE_SIMULTANEOUS_HANDS_AND_CONTROLLERS_TRACKING_PAUSE_INFO_META );
			CHECK( pInfo->next == &Current< STrackingTest >().next );
			return XR_ERROR_SESSION_LOST;
		} );

		CHandsAndControllers tracking( xrInstance );
		CHECK( tracking.Enable( xrSession, &next ) == XR_SUCCESS );
		CHECK( tracking.Disable( xrSession, &next ) == XR_ERROR_SESSION_LOST );
	}
}
