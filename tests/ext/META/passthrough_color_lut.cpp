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
#include <xrlib/ext/META/passthrough_color_lut.hpp>

namespace xrlib::META
{
	namespace
	{
		struct SLutTest : test::SOpenXRMock
		{
			XrPassthroughFB xrPassthrough = test::Handle< XrPassthroughFB >();
			std::vector< uint8_t > vecData = std::vector< uint8_t >( 2 * 2 * 2 * 3 );
			uint32_t unCreated = 0;
			uint32_t unDestroyed = 0;

			SLutTest()
			{
				MOCK_XR(
					xrCreatePassthroughColorLutMETA,
					[]( XrPassthroughFB passthrough, const XrPassthroughColorLutCreateInfoMETA *pInfo, XrPassthroughColorLutMETA *pHandle )
					{
						auto &mock = Current< SLutTest >();
						CHECK( passthrough == mock.xrPassthrough );
						CHECK( pInfo->resolution == 2 );
						CHECK( pInfo->channels == XR_PASSTHROUGH_COLOR_LUT_CHANNELS_RGB_META );
						CHECK( pInfo->data.bufferSize == mock.vecData.size() );
						CHECK( pInfo->data.buffer == mock.vecData.data() );
						*pHandle = test::Handle< XrPassthroughColorLutMETA >( ++mock.unCreated );
						return XR_SUCCESS;
					} );
				MOCK_XR(
					xrDestroyPassthroughColorLutMETA,
					[]( XrPassthroughColorLutMETA )
					{
						++Current< SLutTest >().unDestroyed;
						return XR_SUCCESS;
					} );
			}
		};
	} // namespace

	TEST_CASE_METHOD( SLutTest, "Invalid colour table resolutions and sizes are rejected before creation", "[xrlib][extensions][passthrough_color_lut]" )
	{
		CPassthroughColorLut lut( xrInstance );
		for ( auto resolution : { 0u, 3u, 1u << 31 } )
			CHECK( lut.Create( xrPassthrough, resolution, XR_PASSTHROUGH_COLOR_LUT_CHANNELS_RGB_META, vecData ) == XR_ERROR_VALIDATION_FAILURE );

		CHECK( lut.Create( xrPassthrough, 2, XR_PASSTHROUGH_COLOR_LUT_CHANNELS_RGBA_META, vecData ) == XR_ERROR_PASSTHROUGH_COLOR_LUT_BUFFER_SIZE_MISMATCH_META );
		CHECK( lut.Update( vecData ) == XR_ERROR_HANDLE_INVALID );
		CHECK( unCreated == 0 );
	}

	TEST_CASE_METHOD( SLutTest, "Colour table updates keep the handle and clamp the layer weight", "[xrlib][extensions][passthrough_color_lut]" )
	{
		MOCK_XR( xrUpdatePassthroughColorLutMETA, []( XrPassthroughColorLutMETA lut, const XrPassthroughColorLutUpdateInfoMETA *pInfo )
		{
			CHECK( lut == test::Handle< XrPassthroughColorLutMETA >() );
			CHECK( pInfo->data.buffer[ 0 ] == 42 );
			return XR_SUCCESS;
		} );
		MOCK_XR( xrPassthroughLayerSetStyleFB, []( XrPassthroughLayerFB, const XrPassthroughStyleFB *pStyle )
		{
			const auto *pMap = static_cast< const XrPassthroughColorMapLutMETA * >( pStyle->next );
			REQUIRE( pMap != nullptr );
			CHECK( pMap->type == XR_TYPE_PASSTHROUGH_COLOR_MAP_LUT_META );
			CHECK( pMap->weight == 1.f );
			CHECK( pMap->colorLut == test::Handle< XrPassthroughColorLutMETA >() );
			return XR_SUCCESS;
		} );

		{
			CPassthroughColorLut lut( xrInstance );
			REQUIRE( lut.Create( xrPassthrough, 2, XR_PASSTHROUGH_COLOR_LUT_CHANNELS_RGB_META, vecData ) == XR_SUCCESS );
			CHECK( lut.Update( {} ) == XR_ERROR_PASSTHROUGH_COLOR_LUT_BUFFER_SIZE_MISMATCH_META );
			vecData.front() = 42;
			CHECK( lut.Update( vecData ) == XR_SUCCESS );
			CHECK( lut.Apply( test::Handle< XrPassthroughLayerFB >(), 2.f ) == XR_SUCCESS );

			lut.Destroy();
			CHECK( lut.GetHandle() == XR_NULL_HANDLE );
			CHECK( lut.GetResolution() == 0 );
		}

		CHECK( unDestroyed == 1 );
	}
}
