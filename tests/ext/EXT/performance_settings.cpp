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
#include <xrlib/ext/EXT/performance_settings.hpp>

namespace xrlib::EXT
{
	TEST_CASE_METHOD( test::SOpenXRMock, "Performance settings require the OpenXR entry point", "[xrlib][extensions][performance_settings]" )
	{
		CPerformanceSettings settings( xrInstance );
		CHECK( settings.SetLevel( xrSession, XR_PERF_SETTINGS_DOMAIN_CPU_EXT, XR_PERF_SETTINGS_LEVEL_SUSTAINED_HIGH_EXT ) == XR_ERROR_FUNCTION_UNSUPPORTED );
	}

	TEST_CASE_METHOD( test::SOpenXRMock, "Performance settings pass on the domain and level and return session errors", "[xrlib][extensions][performance_settings]" )
	{
		MOCK_XR( xrPerfSettingsSetPerformanceLevelEXT, []( XrSession session, XrPerfSettingsDomainEXT domain, XrPerfSettingsLevelEXT level )
		{
			CHECK( session == pCurrent->xrSession );
			CHECK( domain == XR_PERF_SETTINGS_DOMAIN_GPU_EXT );
			CHECK( level == XR_PERF_SETTINGS_LEVEL_BOOST_EXT );
			return XR_ERROR_SESSION_LOST;
		} );

		CPerformanceSettings settings( xrInstance );
		CHECK( settings.SetLevel( xrSession, XR_PERF_SETTINGS_DOMAIN_GPU_EXT, XR_PERF_SETTINGS_LEVEL_BOOST_EXT ) == XR_ERROR_SESSION_LOST );
	}
}
