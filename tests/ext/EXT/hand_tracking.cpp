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
#include <xrlib/ext/EXT/hand_tracking.hpp>

namespace xrlib::EXT
{
	namespace
	{
		struct SHandTest : test::SOpenXRMock
		{
			XrBaseInStructure leftNext {};
			XrBaseInStructure rightNext {};
			XrResult xrRightResult = XR_SUCCESS;
			std::vector< XrHandTrackerEXT > vecDestroyed;

			SHandTest()
			{
				MOCK_XR( xrCreateHandTrackerEXT, []( XrSession session, const XrHandTrackerCreateInfoEXT *pInfo, XrHandTrackerEXT *pTracker )
				{
					auto &mock = Current< SHandTest >();
					CHECK( session == mock.xrSession );
					CHECK( pInfo->type == XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT );
					CHECK( pInfo->handJointSet == XR_HAND_JOINT_SET_DEFAULT_EXT );
					const bool bLeft = pInfo->hand == XR_HAND_LEFT_EXT;
					CHECK( pInfo->next == ( bLeft ? &mock.leftNext : &mock.rightNext ) );

					if ( !bLeft && XR_FAILED( mock.xrRightResult ) )
						return mock.xrRightResult;

					*pTracker = test::Handle< XrHandTrackerEXT >( pInfo->hand );
					return XR_SUCCESS;
				} );

				MOCK_XR( xrLocateHandJointsEXT, []( XrHandTrackerEXT tracker, const XrHandJointsLocateInfoEXT *pInfo, XrHandJointLocationsEXT *pLocations )
				{
					auto &mock = Current< SHandTest >();
					const bool bLeft = tracker == test::Handle< XrHandTrackerEXT >( XR_HAND_LEFT_EXT );
					CHECK( pInfo->type == XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT );
					CHECK( pInfo->baseSpace == test::Handle< XrSpace >() );
					CHECK( pInfo->time == 123 );
					CHECK( pInfo->next == ( bLeft ? &mock.leftNext : &mock.rightNext ) );
					CHECK( pLocations->jointCount == XR_HAND_JOINT_COUNT_EXT );

					pLocations->isActive = XR_TRUE;
					pLocations->jointLocations[ XR_HAND_JOINT_PALM_EXT ].pose.position.x = bLeft ? -1.f : 1.f;
					return XR_SUCCESS;
				} );

				MOCK_XR( xrDestroyHandTrackerEXT, []( XrHandTrackerEXT tracker )
				{
					Current< SHandTest >().vecDestroyed.push_back( tracker );
					return XR_SUCCESS;
				} );
			}
		};
	} // namespace

	TEST_CASE_METHOD( SHandTest, "Each hand has its own joint locations velocities and next chain", "[xrlib][extensions][hand_tracking]" )
	{
		CHandTracking::SJointVelocities velocities;
		CHandTracking::SJointLocations locations( velocities );
		CHECK( locations.left.next == &velocities.left );
		CHECK( locations.right.next == &velocities.right );
		CHECK( velocities.left.jointVelocities == velocities.leftVelocities.data() );
		CHECK( velocities.right.jointVelocities == velocities.rightVelocities.data() );

		{
			CHandTracking hands( xrInstance );
			REQUIRE( hands.Init( xrSession, XR_HAND_JOINT_SET_DEFAULT_EXT, &leftNext, XR_HAND_JOINT_SET_DEFAULT_EXT, &rightNext ) == XR_SUCCESS );
			REQUIRE( hands.LocateHandJoints( &locations, test::Handle< XrSpace >(), 123, &leftNext, &rightNext ) == XR_SUCCESS );

			CHECK( locations.left.isActive == XR_TRUE );
			CHECK( locations.right.isActive == XR_TRUE );
			CHECK( locations.leftJointLocations[ XR_HAND_JOINT_PALM_EXT ].pose.position.x == -1.f );
			CHECK( locations.rightJointLocations[ XR_HAND_JOINT_PALM_EXT ].pose.position.x == 1.f );
			CHECK( hands.GetHandTracker( XR_HAND_MAX_ENUM_EXT ) == nullptr );
		}

		CHECK( vecDestroyed == std::vector< XrHandTrackerEXT > { test::Handle< XrHandTrackerEXT >( XR_HAND_LEFT_EXT ), test::Handle< XrHandTrackerEXT >( XR_HAND_RIGHT_EXT ) } );
	}

	TEST_CASE_METHOD( SHandTest, "Only the left tracker needs cleanup if the right hand fails", "[xrlib][extensions][hand_tracking]" )
	{
		xrRightResult = XR_ERROR_LIMIT_REACHED;
		{
			CHandTracking hands( xrInstance );
			CHECK( hands.Init( xrSession, XR_HAND_JOINT_SET_DEFAULT_EXT, &leftNext, XR_HAND_JOINT_SET_DEFAULT_EXT, &rightNext ) == xrRightResult );
		}

		REQUIRE( vecDestroyed.size() == 1 );
		CHECK( vecDestroyed.front() == test::Handle< XrHandTrackerEXT >( XR_HAND_LEFT_EXT ) );
	}
}
