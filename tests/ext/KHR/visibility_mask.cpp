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
#include <xrlib/ext/KHR/visibility_mask.hpp>

namespace xrlib::KHR
{
	namespace
	{
		struct SMaskTest : test::SOpenXRMock
		{
			uint32_t unCalls = 0;

			SMaskTest()
			{
				MOCK_XR(
					xrGetVisibilityMaskKHR,
					[]( XrSession session, XrViewConfigurationType view, uint32_t index, XrVisibilityMaskTypeKHR type, XrVisibilityMaskKHR *pMask )
					{
						auto &mock = Current< SMaskTest >();
						++mock.unCalls;
						CHECK( session == mock.xrSession );
						CHECK( view == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_MONO );
						CHECK( index == 0 );
						CHECK( type == XR_VISIBILITY_MASK_TYPE_VISIBLE_TRIANGLE_MESH_KHR );
						CHECK( pMask->type == XR_TYPE_VISIBILITY_MASK_KHR );

						pMask->vertexCountOutput = 3;
						pMask->indexCountOutput = 3;
						if ( !pMask->vertexCapacityInput )
						{
							CHECK( pMask->indexCapacityInput == 0 );
							return XR_SUCCESS;
						}

						if ( pMask->vertexCapacityInput != 3 || pMask->indexCapacityInput != 3 )
							return XR_ERROR_SIZE_INSUFFICIENT;

						pMask->vertices[ 1 ] = { .x = 1.f, .y = 0.f };
						pMask->vertices[ 2 ] = { .x = 0.f, .y = 1.f };
						pMask->indices[ 1 ] = 2;
						pMask->indices[ 2 ] = 1;
						return XR_SUCCESS;
					} );
			}
		};
	} // namespace

	TEST_CASE_METHOD( SMaskTest, "Mask updates use the requested view and mask for both index sizes", "[xrlib][extensions][visibility_mask]" )
	{
		CVisibilityMask mask( xrInstance );
		XrEventDataBaseHeader event { .type = XR_TYPE_EVENT_DATA_VISIBILITY_MASK_CHANGED_KHR };
		std::vector< XrVector2f > vecVertices;

		SECTION( "32 bit indices" )
		{
			std::vector< uint32_t > vecIndices;
			REQUIRE( mask.UpdateVisMask( event, xrSession, vecVertices, vecIndices, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_MONO, 0, XR_VISIBILITY_MASK_TYPE_VISIBLE_TRIANGLE_MESH_KHR ) == XR_SUCCESS );
			CHECK( vecIndices == std::vector< uint32_t > { 0, 2, 1 } );
		}

		SECTION( "16 bit indices" )
		{
			std::vector< unsigned short > vecIndices;
			REQUIRE( mask.UpdateVisMaskShortIndices( event, xrSession, vecVertices, vecIndices, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_MONO, 0, XR_VISIBILITY_MASK_TYPE_VISIBLE_TRIANGLE_MESH_KHR ) == XR_SUCCESS );
			CHECK( vecIndices == std::vector< unsigned short > { 0, 2, 1 } );
		}

		CHECK( unCalls == 2 );
		REQUIRE( vecVertices.size() == 3 );
		CHECK( vecVertices[ 2 ].y == 1.f );
	}

	TEST_CASE_METHOD( SMaskTest, "Unrelated events leave the visibility mask unchanged", "[xrlib][extensions][visibility_mask]" )
	{
		CVisibilityMask mask( xrInstance );
		XrEventDataBaseHeader event { .type = XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED };
		std::vector< XrVector2f > vecVertices( 3 );
		std::vector< uint32_t > vecIndices { 0, 1, 2 };

		CHECK( mask.UpdateVisMask( event, xrSession, vecVertices, vecIndices, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 1, XR_VISIBILITY_MASK_TYPE_LINE_LOOP_KHR ) == XR_EVENT_UNAVAILABLE );
		CHECK( unCalls == 0 );
		CHECK( vecVertices.size() == 3 );
		CHECK( vecIndices.size() == 3 );
	}
}
