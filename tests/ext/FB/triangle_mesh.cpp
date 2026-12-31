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
#include <xrlib/ext/FB/triangle_mesh.hpp>

namespace xrlib::FB
{
	namespace
	{
		struct SMeshTest : test::SOpenXRMock
		{
			XrPassthroughLayerFB xrLayer = test::Handle< XrPassthroughLayerFB >();
			std::vector< XrVector3f > vecVertices { { 0.f, 0.f, 0.f }, { 1.f, 0.f, 0.f }, { 0.f, 1.f, 0.f } };
			std::vector< uint32_t > vecIndices { 0, 2, 1 };
			std::vector< XrVector3f > vecVertexBuffer = std::vector< XrVector3f >( 3 );
			std::vector< uint32_t > vecIndexBuffer = std::vector< uint32_t >( 3 );
			uint32_t unDestroyed = 0;

			SMeshTest()
			{
				MOCK_XR(
					xrCreateTriangleMeshFB,
					[]( XrSession session, const XrTriangleMeshCreateInfoFB *pInfo, XrTriangleMeshFB *pMesh )
					{
						auto &mock = Current< SMeshTest >();
						CHECK( session == mock.xrSession );
						CHECK( pInfo->type == XR_TYPE_TRIANGLE_MESH_CREATE_INFO_FB );
						CHECK( pInfo->vertexCount == 3 );
						CHECK( pInfo->triangleCount == 1 );

						const bool bMutable = pInfo->flags & XR_TRIANGLE_MESH_MUTABLE_BIT_FB;
						CHECK( pInfo->vertexBuffer == ( bMutable ? nullptr : mock.vecVertices.data() ) );
						CHECK( pInfo->indexBuffer == ( bMutable ? nullptr : mock.vecIndices.data() ) );
						*pMesh = test::Handle< XrTriangleMeshFB >();
						return XR_SUCCESS;
					} );

				MOCK_XR(
					xrDestroyTriangleMeshFB,
					[]( XrTriangleMeshFB mesh )
					{
						CHECK( mesh == test::Handle< XrTriangleMeshFB >() );
						++Current< SMeshTest >().unDestroyed;
						return XR_SUCCESS;
					} );

				MOCK_XR( xrTriangleMeshBeginUpdateFB, []( XrTriangleMeshFB ) { return XR_SUCCESS; } );
				MOCK_XR(
					xrTriangleMeshGetVertexBufferFB,
					[]( XrTriangleMeshFB, XrVector3f **ppVertices )
					{
						*ppVertices = Current< SMeshTest >().vecVertexBuffer.data();
						return XR_SUCCESS;
					} );
				MOCK_XR(
					xrTriangleMeshGetIndexBufferFB,
					[]( XrTriangleMeshFB, uint32_t **ppIndices )
					{
						*ppIndices = Current< SMeshTest >().vecIndexBuffer.data();
						return XR_SUCCESS;
					} );
				MOCK_XR(
					xrTriangleMeshEndUpdateFB,
					[]( XrTriangleMeshFB, uint32_t vertices, uint32_t triangles )
					{
						CHECK( vertices == 3 );
						CHECK( triangles == 1 );
						return XR_SUCCESS;
					} );
			}
		};
	} // namespace

	TEST_CASE_METHOD( SMeshTest, "Clearing the triangle mesh cache releases each handle once", "[xrlib][extensions][triangle_mesh]" )
	{
		{
			CTriangleMesh mesh( xrInstance );
			REQUIRE( mesh.AddGeometry( xrSession, xrLayer, vecVertices, vecIndices ) == XR_SUCCESS );
			REQUIRE( mesh.GetMeshes()->size() == 1 );

			mesh.ClearGeometryCache();
			CHECK( mesh.GetMeshes()->empty() );
			CHECK( unDestroyed == 1 );
		}

		CHECK( unDestroyed == 1 );
	}

	TEST_CASE_METHOD( SMeshTest, "Mutable meshes copy both buffers before being cached", "[xrlib][extensions][triangle_mesh]" )
	{
		CTriangleMesh mesh( xrInstance );
		REQUIRE( mesh.AddGeometry( xrSession, xrLayer, vecVertices, vecIndices, XR_TRIANGLE_MESH_MUTABLE_BIT_FB ) == XR_SUCCESS );
		CHECK( vecVertexBuffer[ 2 ].y == 1.f );
		CHECK( vecIndexBuffer == vecIndices );

		REQUIRE( mesh.RemoveGeometry( 0 ) == XR_SUCCESS );
		CHECK( mesh.GetMeshes()->empty() );
		CHECK( unDestroyed == 1 );
	}

	TEST_CASE_METHOD( SMeshTest, "Failed mutable mesh updates release the new handle", "[xrlib][extensions][triangle_mesh]" )
	{
		SECTION( "Begin update" )
		{
			MOCK_XR( xrTriangleMeshBeginUpdateFB, []( XrTriangleMeshFB ) { return XR_ERROR_RUNTIME_FAILURE; } );
		}

		SECTION( "Get vertices" )
		{
			MOCK_XR( xrTriangleMeshGetVertexBufferFB, []( XrTriangleMeshFB, XrVector3f ** ) { return XR_ERROR_RUNTIME_FAILURE; } );
		}

		SECTION( "Get indices" )
		{
			MOCK_XR( xrTriangleMeshGetIndexBufferFB, []( XrTriangleMeshFB, uint32_t ** ) { return XR_ERROR_RUNTIME_FAILURE; } );
		}

		SECTION( "End update" )
		{
			MOCK_XR( xrTriangleMeshEndUpdateFB, []( XrTriangleMeshFB, uint32_t, uint32_t ) { return XR_ERROR_RUNTIME_FAILURE; } );
		}

		CTriangleMesh mesh( xrInstance );
		CHECK( mesh.AddGeometry( xrSession, xrLayer, vecVertices, vecIndices, XR_TRIANGLE_MESH_MUTABLE_BIT_FB ) == XR_ERROR_RUNTIME_FAILURE );
		CHECK( mesh.GetMeshes()->empty() );
		CHECK( unDestroyed == 1 );
	}
}
