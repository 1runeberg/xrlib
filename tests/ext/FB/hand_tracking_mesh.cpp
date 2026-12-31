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
#include <xrlib/ext/FB/hand_tracking_mesh.hpp>

namespace xrlib::FB
{
	TEST_CASE_METHOD( test::SOpenXRMock, "The hand mesh allocates separate joint vertex and index buffers", "[xrlib][extensions][hand_tracking_mesh]" )
	{
		MOCK_XR( xrGetHandMeshFB, []( XrHandTrackerEXT tracker, XrHandTrackingMeshFB *pMesh )
		{
			CHECK( tracker == test::Handle< XrHandTrackerEXT >() );
			CHECK( pMesh->type == XR_TYPE_HAND_TRACKING_MESH_FB );
			pMesh->jointCountOutput = 2;
			pMesh->vertexCountOutput = 4;
			pMesh->indexCountOutput = 6;

			if ( !pMesh->vertexCapacityInput )
				return XR_SUCCESS;

			if ( pMesh->jointCapacityInput != 2 || pMesh->vertexCapacityInput != 4 || pMesh->indexCapacityInput != 6 )
				return XR_ERROR_SIZE_INSUFFICIENT;

			pMesh->jointRadii[ 1 ] = 0.5f;
			pMesh->vertexPositions[ 3 ] = { .x = 1.f, .y = 2.f, .z = 3.f };
			pMesh->indices[ 5 ] = 3;
			return XR_SUCCESS;
		} );

		CHandTrackingMesh mesh( xrInstance );
		CHandTrackingMesh::SMesh data;
		REQUIRE( mesh.GetMesh( test::Handle< XrHandTrackerEXT >(), data ) == XR_SUCCESS );
		CHECK( data.jointBindPoses.size() == 2 );
		CHECK( data.jointRadii.at( 1 ) == 0.5f );
		CHECK( data.vertexPositions.at( 3 ).z == 3.f );
		CHECK( data.vertexBlendWeights.size() == 4 );
		CHECK( data.indices.at( 5 ) == 3 );
	}

	TEST_CASE_METHOD( test::SOpenXRMock, "Hand mesh reports a missing entry point", "[xrlib][extensions][hand_tracking_mesh]" )
	{
		CHandTrackingMesh mesh( xrInstance );
		CHandTrackingMesh::SMesh data;
		CHECK( mesh.GetMesh( test::Handle< XrHandTrackerEXT >(), data ) == XR_ERROR_FUNCTION_UNSUPPORTED );
	}
}
