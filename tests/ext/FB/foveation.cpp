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
#include <xrlib/ext/FB/foveation.hpp>

namespace xrlib::FB
{
	namespace
	{
		struct SFoveationTest : test::SOpenXRMock
		{
			uint32_t unProfiles = 0;
			XrResult xrUpdateResult = XR_SUCCESS;
			std::vector< XrFoveationProfileFB > vecDestroyed;

			SFoveationTest()
			{
				MOCK_XR(
					xrCreateFoveationProfileFB,
					[]( XrSession session, const XrFoveationProfileCreateInfoFB *pInfo, XrFoveationProfileFB *pProfile )
					{
						auto &mock = Current< SFoveationTest >();
						CHECK( session == mock.xrSession );
						REQUIRE( pInfo->next != nullptr );
						const auto *pLevel = static_cast< const XrFoveationLevelProfileCreateInfoFB * >( pInfo->next );
						CHECK( pLevel->type == XR_TYPE_FOVEATION_LEVEL_PROFILE_CREATE_INFO_FB );
						CHECK( pLevel->level == XR_FOVEATION_LEVEL_MEDIUM_FB );
						CHECK( pLevel->verticalOffset == 0.25f );
						*pProfile = test::Handle< XrFoveationProfileFB >( ++mock.unProfiles );
						return XR_SUCCESS;
					} );
				MOCK_XR(
					xrUpdateSwapchainFB,
					[]( XrSwapchain swapchain, const XrSwapchainStateBaseHeaderFB *pState )
					{
						auto &mock = Current< SFoveationTest >();
						CHECK( swapchain == test::Handle< XrSwapchain >() );
						REQUIRE( pState->type == XR_TYPE_SWAPCHAIN_STATE_FOVEATION_FB );
						const auto *pFoveation = reinterpret_cast< const XrSwapchainStateFoveationFB * >( pState );
						CHECK( pFoveation->profile == test::Handle< XrFoveationProfileFB >( mock.unProfiles ) );
						return mock.xrUpdateResult;
					} );
				MOCK_XR(
					xrDestroyFoveationProfileFB,
					[]( XrFoveationProfileFB profile )
					{
						Current< SFoveationTest >().vecDestroyed.push_back( profile );
						return XR_SUCCESS;
					} );
			}
		};
	} // namespace

	TEST_CASE_METHOD( SFoveationTest, "A failed swapchain update keeps the previous foveation profile", "[xrlib][extensions][foveation]" )
	{
		const auto xrSwapchain = test::Handle< XrSwapchain >();
		{
			CFoveation foveation( xrInstance );
			REQUIRE( foveation.Apply( xrSession, xrSwapchain, XR_FOVEATION_LEVEL_MEDIUM_FB, 0.25f ) == XR_SUCCESS );

			xrUpdateResult = XR_ERROR_RUNTIME_FAILURE;
			CHECK( foveation.Apply( xrSession, xrSwapchain, XR_FOVEATION_LEVEL_MEDIUM_FB, 0.25f ) == xrUpdateResult );
			REQUIRE( vecDestroyed.size() == 1 );
			CHECK( vecDestroyed.front() == test::Handle< XrFoveationProfileFB >( 2 ) );
		}

		REQUIRE( vecDestroyed.size() == 2 );
		CHECK( vecDestroyed.back() == test::Handle< XrFoveationProfileFB >( 1 ) );
	}

	TEST_CASE_METHOD( test::SOpenXRMock, "Foveation requires swapchain update support", "[xrlib][extensions][foveation]" )
	{
		CFoveation foveation( xrInstance );
		CHECK( foveation.Apply( xrSession, test::Handle< XrSwapchain >(), XR_FOVEATION_LEVEL_LOW_FB ) == XR_ERROR_FUNCTION_UNSUPPORTED );
	}
}
