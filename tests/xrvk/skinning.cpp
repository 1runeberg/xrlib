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
#include <stdexcept>
#include <xrvk/animation.hpp>

namespace xrlib
{
	TEST_CASE( "Parent transforms apply to rigid meshes regardless of node order", "[xrvk][animation][skinning]" )
	{
		fastgltf::Asset asset;
		asset.nodes.resize( 2 );
		asset.nodes[ 1 ].children.push_back( 0 );
		asset.nodes[ 1 ].transform = fastgltf::TRS { .scale = { 2.f, 1.f, 1.f } };
		asset.nodes[ 0 ].transform = fastgltf::TRS { .translation = { 3.f, 0.f, 0.f } };

		constexpr SMeshVertex vertex { .position = { .x = 1.f } };
		CAnimation animation( asset, { vertex }, { { .nodeIndex = 0, .firstVertex = 0, .vertexCount = 1 } } );

		std::vector< SMeshVertex > vecVertices;
		animation.GetSkinningVertices( vecVertices );
		REQUIRE( vecVertices.size() == 1 );
		CHECK( vecVertices[ 0 ].position.x == 1.f );
		CHECK( vecVertices[ 0 ].joints[ 0 ] == 1 );
		CHECK( vecVertices[ 0 ].weights[ 0 ] == 1.f );

		animation.SetNodeOffset( 0, { .x = 1.f } );
		animation.Sample( 0 );
		animation.Deform( vecVertices );
		REQUIRE( vecVertices.size() == 1 );
		CHECK( vecVertices[ 0 ].position.x == 10.f );

		animation.SetNodeOffset( 0, {} );
		animation.Sample( 0 );
		animation.Deform( vecVertices );
		CHECK( vecVertices.at( 0 ).position.x == 8.f );
	}

	TEST_CASE( "Skinning vertices index the joint palette and use normalised weights", "[xrvk][animation][skinning]" )
	{
		fastgltf::Asset asset;
		asset.nodes.resize( 3 );
		asset.nodes[ 0 ].skinIndex = 0;
		asset.nodes[ 1 ].transform = fastgltf::TRS { .translation = { 4.f, 0.f, 0.f } };
		asset.nodes[ 2 ].transform = fastgltf::TRS { .translation = { 0.f, 8.f, 0.f } };
		auto &skin = asset.skins.emplace_back();
		skin.joints.push_back( 2 );
		skin.joints.push_back( 1 );

		SMeshVertex vertex { .joints = { 1, 0, 99, 0 }, .weights = { 1.f, 3.f, 0.f, 0.f } };
		std::vector< SMeshVertex > vecVertices;

		SECTION( "A joint outside the palette needs zero weight" )
		{
			vertex.weights[ 2 ] = 1.f;
			const CAnimation animation( asset, { vertex }, { { .nodeIndex = 0, .firstVertex = 0, .vertexCount = 1 } } );
			CHECK_THROWS_AS( animation.GetSkinningVertices( vecVertices ), std::runtime_error );
		}

		SECTION( "The palette and CPU deformation give the same position" )
		{
			const CAnimation animation( asset, { vertex }, { { .nodeIndex = 0, .firstVertex = 0, .vertexCount = 1 } } );
			animation.GetSkinningVertices( vecVertices );
			REQUIRE( vecVertices.size() == 1 );
			const auto &rest = vecVertices.front();
			CHECK( rest.weights[ 0 ] == 0.25f );
			CHECK( rest.weights[ 1 ] == 0.75f );
			CHECK( rest.joints[ 2 ] == 0 );

			std::vector< XrMatrix4x4f > vecMatrices;
			animation.GetSkinningMatrices( vecMatrices );
			CHECK( vecMatrices.at( 0 ).m[ 0 ] == 1.f );
			CHECK( vecMatrices.at( rest.joints[ 0 ] ).m[ 12 ] == 4.f );
			CHECK( vecMatrices.at( rest.joints[ 1 ] ).m[ 13 ] == 8.f );

			animation.Deform( vecVertices );
			CHECK( vecVertices.at( 0 ).position.x == 1.f );
			CHECK( vecVertices.at( 0 ).position.y == 6.f );
		}
	}

	TEST_CASE( "Morph targets keep each vertex's deltas and restore the node weights", "[xrvk][animation][morph]" )
	{
		fastgltf::Asset asset;
		auto &mesh = asset.meshes.emplace_back();
		mesh.primitives.emplace_back().targets.resize( 2 );
		mesh.weights.push_back( 1.f );
		mesh.weights.push_back( 0.f );

		auto &node = asset.nodes.emplace_back();
		node.meshIndex = 0;
		node.weights.push_back( 0.5f );
		node.weights.push_back( 0.25f );

		constexpr SMorphDelta right { .position = { .x = 4.f } };
		constexpr SMorphDelta up { .position = { .y = 8.f } };
		const SAnimationMesh animated { .nodeIndex = 0, .firstVertex = 1, .vertexCount = 2, .morphTargets = { { right, up }, { up, right } } };
		CAnimation animation( asset, std::vector< SMeshVertex >( 3 ), { animated } );

		const auto &vecMorph = animation.GetMorphVertices();
		REQUIRE( vecMorph.size() == 3 );
		CHECK( vecMorph[ 0 ].targetCount == 0 );
		CHECK( vecMorph[ 1 ].targetCount == 2 );
		CHECK( vecMorph[ 1 ].targetStride == 2 );
		CHECK( vecMorph[ 2 ].firstDelta == 1 );

		std::vector< SMeshVertex > vecVertices;
		animation.Deform( vecVertices );
		REQUIRE( vecVertices.size() == 3 );
		CHECK( vecVertices[ 1 ].position.x == 2.f );
		CHECK( vecVertices[ 1 ].position.y == 2.f );
		CHECK( vecVertices[ 2 ].position.x == 1.f );
		CHECK( vecVertices[ 2 ].position.y == 4.f );

		REQUIRE( animation.SetMorphWeights( { 0.f, 1.f } ) );
		CHECK_FALSE( animation.SetMorphWeights( { 1.f } ) );
		animation.Deform( vecVertices );
		CHECK( vecVertices.at( 1 ).position.y == 8.f );
		CHECK( vecVertices.at( 2 ).position.x == 4.f );

		animation.Sample( 0 );
		CHECK( animation.GetMorphWeights() == std::vector< float > { 0.5f, 0.25f } );
	}

	TEST_CASE( "Animation rejects cycles and nodes with more than one parent", "[xrvk][animation]" )
	{
		fastgltf::Asset asset;
		asset.nodes.resize( 3 );
		asset.nodes[ 0 ].children.push_back( 1 );

		SECTION( "Cycle" ) { asset.nodes[ 1 ].children.push_back( 0 ); }

		SECTION( "Two parents" ) { asset.nodes[ 2 ].children.push_back( 1 ); }

		CHECK_THROWS_AS( CAnimation( asset, {}, {} ), std::runtime_error );
	}
} // namespace xrlib
