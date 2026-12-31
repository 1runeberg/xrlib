/*
 * Copyright 2026-27 Rune Berg
 * https://github.com/1runeberg | http://runeberg.io | https://runeberg.social | https://www.youtube.com/@1RuneBerg
 * Licensed under Apache 2.0: https://www.apache.org/licenses/LICENSE-2.0
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <xrlib/ext/ext_base.hpp>

namespace xrlib::EXT
{
	class CPerformanceSettings : public CExtBase
	{
	  public:
		explicit CPerformanceSettings( XrInstance xrInstance );
		~CPerformanceSettings() = default;

		/// <summary>
		/// Requests a CPU or GPU performance level for this session
		/// </summary>
		XrResult SetLevel( XrSession xrSession, XrPerfSettingsDomainEXT xrDomain, XrPerfSettingsLevelEXT xrLevel );

		// https://registry.khronos.org/OpenXR/specs/1.0/html/xrspec.html#XR_EXT_performance_settings
		PFN_xrPerfSettingsSetPerformanceLevelEXT xrPerfSettingsSetPerformanceLevelEXT = nullptr;
	};

} // namespace xrlib::EXT
