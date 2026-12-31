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
#include <limits>
#include <span>
#include <stdexcept>
#include <xrvk/animation.hpp>

namespace xrlib
{
	namespace
	{
		size_t AddAccessor( fastgltf::Asset &asset, fastgltf::AccessorType type, const std::vector< float > &vecValues )
		{
			const auto bytes = std::as_bytes( std::span( vecValues ) );
			const size_t unIndex = asset.accessors.size();

			asset.buffers.push_back( { .byteLength = bytes.size(), .data = fastgltf::sources::Vector { .bytes = { bytes.begin(), bytes.end() } } } );
			asset.bufferViews.push_back( { .bufferIndex = unIndex, .byteLength = bytes.size() } );
			asset.accessors.push_back( { .count = vecValues.size() / fastgltf::getNumComponents( type ), .type = type, .componentType = fastgltf::ComponentType::Float, .bufferViewIndex = unIndex } );

			return unIndex;
		}

		fastgltf::Asset TranslationClips( const std::vector< float > &vecTimes = { 1.f, 3.f } )
		{
			fastgltf::Asset asset;
			asset.nodes.emplace_back().name = "Pivot";

			const auto unTimes = AddAccessor( asset, fastgltf::AccessorType::Scalar, vecTimes );
			const auto unLinear = AddAccessor( asset, fastgltf::AccessorType::Vec3, { 2.f, 0.f, 0.f, 6.f, 0.f, 0.f } );

			// glTF stores the incoming tangent, value and outgoing tangent for each cubic key
			const auto unCubic = AddAccessor( asset, fastgltf::AccessorType::Vec3, { 0.f, 0.f, 0.f, 2.f, 0.f, 0.f, 4.f, 0.f, 0.f, 0.f, 0.f, 0.f, 6.f, 0.f, 0.f, 0.f, 0.f, 0.f } );

			auto AddClip = [ & ]( const char *pccName, size_t unValues, fastgltf::AnimationInterpolation interpolation )
			{
				auto &clip = asset.animations.emplace_back();
				clip.name = pccName;
				clip.samplers.push_back( { .inputAccessor = unTimes, .outputAccessor = unValues, .interpolation = interpolation } );
				clip.channels.push_back( { .samplerIndex = 0, .nodeIndex = 0, .path = fastgltf::AnimationPath::Translation } );
			};

			AddClip( "Move", unLinear, fastgltf::AnimationInterpolation::Linear );
			AddClip( "Step", unLinear, fastgltf::AnimationInterpolation::Step );
			AddClip( "Curve", unCubic, fastgltf::AnimationInterpolation::CubicSpline );
			return asset;
		}

		float GetPositionX( const CAnimation &animation )
		{
			std::vector< XrMatrix4x4f > vecMatrices;
			animation.GetSkinningMatrices( vecMatrices );
			REQUIRE( vecMatrices.size() == 2 );
			return vecMatrices[ 1 ].m[ 12 ];
		}
	} // namespace

	TEST_CASE( "A glTF asset without animation clips has zero duration", "[xrvk][animation]" )
	{
		const fastgltf::Asset asset {};
		const CAnimation animation( asset, {}, {} );

		CHECK( animation.GetClipCount() == 0 );
		CHECK( animation.GetDuration() == 0.0 );
	}

	TEST_CASE( "Clip times are relative to the first key after the glTF asset is released", "[xrvk][animation]" )
	{
		CAnimation animation( TranslationClips(), {}, {} );
		REQUIRE( animation.GetClipCount() == 3 );
		CHECK( animation.GetClipName( 0 ) == "Move" );
		CHECK( animation.FindNode( "Pivot" ) == 0 );
		CHECK( animation.FindNode( "Missing" ) == SIZE_MAX );

		animation.SetClip( "Move" );
		CHECK( animation.GetDuration() == 2.0 );
		CHECK( GetPositionX( animation ) == 2.f );

		animation.Sample( 1.0 );
		CHECK( GetPositionX( animation ) == 4.f );

		animation.Sample( 2.0 );
		CHECK( GetPositionX( animation ) == 2.f );

		animation.Sample( 2.5 );
		CHECK( GetPositionX( animation ) == 3.f );

		animation.Sample( 2.5, false );
		CHECK( GetPositionX( animation ) == 6.f );

		animation.Sample( -1.0, false );
		CHECK( GetPositionX( animation ) == 2.f );
	}

	TEST_CASE( "Switching clips can keep the current pose until the next sample", "[xrvk][animation]" )
	{
		CAnimation animation( TranslationClips(), {}, {} );
		animation.SetClip( "Curve" );

		// The outgoing tangent adds one unit at the midpoint of the two second interval
		animation.Sample( 1.0 );
		CHECK( GetPositionX( animation ) == 5.f );

		animation.SetClip( 1, false );
		CHECK( GetPositionX( animation ) == 5.f );

		animation.Sample( 1.5 );
		CHECK( GetPositionX( animation ) == 2.f );

		animation.Sample( 2.0, false );
		CHECK( GetPositionX( animation ) == 6.f );
	}

	TEST_CASE( "Layered samples blend with the current pose or the rest pose", "[xrvk][animation]" )
	{
		CAnimation animation( TranslationClips(), {}, {} );
		animation.SetClip( "Move" );

		animation.Sample( 1.0, false, false, 0.5f );
		CHECK( GetPositionX( animation ) == 3.f );

		animation.Sample( 1.0, false, true, 0.5f );
		CHECK( GetPositionX( animation ) == 2.f );
	}

	TEST_CASE( "Invalid keys are rejected when loading a clip", "[xrvk][animation]" )
	{
		CHECK_THROWS_AS( CAnimation( TranslationClips( { 1.f, 1.f } ), {}, {} ), std::runtime_error );
		CHECK_THROWS_AS( CAnimation( TranslationClips( { 2.f, 1.f } ), {}, {} ), std::runtime_error );
		CHECK_THROWS_AS( CAnimation( TranslationClips( { 1.f } ), {}, {} ), std::runtime_error );
	}

	TEST_CASE( "An invalid clip or sample time leaves the selected clip playable", "[xrvk][animation]" )
	{
		CAnimation animation( TranslationClips(), {}, {} );
		animation.SetClip( "Move" );
		CHECK_THROWS_AS( animation.SetClip( "Missing" ), std::runtime_error );
		CHECK_THROWS_AS( animation.SetClip( animation.GetClipCount() ), std::out_of_range );
		CHECK_THROWS_AS( animation.Sample( std::numeric_limits< double >::quiet_NaN() ), std::invalid_argument );

		animation.Sample( 1.0 );
		CHECK( GetPositionX( animation ) == 4.f );
	}
} // namespace xrlib
