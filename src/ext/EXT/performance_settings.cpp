/*
 * Copyright 2026-27 Rune Berg
 * https://github.com/1runeberg | http://runeberg.io | https://runeberg.social | https://www.youtube.com/@1RuneBerg
 * Licensed under Apache 2.0: https://www.apache.org/licenses/LICENSE-2.0
 * SPDX-License-Identifier: Apache-2.0
 */

#include <xrlib/ext/EXT/performance_settings.hpp>
#include <xrlib/log.hpp>

namespace xrlib::EXT
{
	CPerformanceSettings::CPerformanceSettings( XrInstance xrInstance )
		: CExtBase( xrInstance, XR_EXT_PERFORMANCE_SETTINGS_EXTENSION_NAME )
	{
		INIT_PFN( xrInstance, xrPerfSettingsSetPerformanceLevelEXT );
	}

	XrResult CPerformanceSettings::SetLevel( XrSession xrSession, XrPerfSettingsDomainEXT xrDomain, XrPerfSettingsLevelEXT xrLevel )
	{
		if ( !xrPerfSettingsSetPerformanceLevelEXT )
			return XR_ERROR_FUNCTION_UNSUPPORTED;

		XrResult xrResult = xrPerfSettingsSetPerformanceLevelEXT( xrSession, xrDomain, xrLevel );

		if ( !XR_UNQUALIFIED_SUCCESS( xrResult ) )
			LogError( GetName(), "Error setting the performance level: %s", XrEnumToString( xrResult ) );
		else
			LogInfo( GetName(), "Performance level %i set for domain %i", (int) xrLevel, (int) xrDomain );

		return xrResult;
	}

} // namespace xrlib::EXT
