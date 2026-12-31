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
#include <xrlib/ext/FB/display_refresh_rate.hpp>

namespace xrlib::FB
{
	TEST_CASE_METHOD( test::SOpenXRMock, "Display refresh rates use the count returned by OpenXR", "[xrlib][extensions][display_refresh_rate]" )
	{
		MOCK_XR( xrEnumerateDisplayRefreshRatesFB, []( XrSession session, uint32_t capacity, uint32_t *pCount, float *pRates )
		{
			CHECK( session == pCurrent->xrSession );
			*pCount = 2;
			if ( !capacity )
			{
				CHECK( pRates == nullptr );
				return XR_SUCCESS;
			}

			if ( capacity < *pCount )
				return XR_ERROR_SIZE_INSUFFICIENT;

			pRates[ 0 ] = 72.f;
			pRates[ 1 ] = 90.f;
			return XR_SUCCESS;
		} );
		MOCK_XR( xrGetDisplayRefreshRateFB, []( XrSession, float *pRate )
		{
			*pRate = 90.f;
			return XR_SUCCESS;
		} );
		MOCK_XR( xrRequestDisplayRefreshRateFB, []( XrSession, float fRate )
		{
			CHECK( fRate == 120.f );
			return XR_ERROR_DISPLAY_REFRESH_RATE_UNSUPPORTED_FB;
		} );

		CDisplayRefreshRate refresh( xrInstance );
		std::vector< float > vecRates;
		REQUIRE( refresh.GetSupportedRefreshRates( xrSession, vecRates ) == XR_SUCCESS );
		CHECK( vecRates == std::vector< float > { 72.f, 90.f } );
		CHECK( refresh.GetCurrentRefreshRate( xrSession ) == 90.f );
		CHECK( refresh.RequestRefreshRate( xrSession, 120.f ) == XR_ERROR_DISPLAY_REFRESH_RATE_UNSUPPORTED_FB );
	}
}
