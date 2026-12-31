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


#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>
#include <xrlib/common.hpp>

namespace xrlib::test
{
	template < typename T > T Handle( uintptr_t unId = 1 ) { return reinterpret_cast< T >( unId ); }

	struct SOpenXRMock
	{
		SOpenXRMock();
		~SOpenXRMock();

		SOpenXRMock( const SOpenXRMock & ) = delete;
		SOpenXRMock &operator=( const SOpenXRMock & ) = delete;

		XrInstance xrInstance = reinterpret_cast< XrInstance >( this );
		XrSession xrSession = Handle< XrSession >();
		XrAction xrAction = Handle< XrAction >();
		XrResult xrPathResult = XR_SUCCESS;
		XrResult xrSuggestResult = XR_SUCCESS;
		std::vector< std::string > vecPaths;
		XrInteractionProfileSuggestedBinding xrSuggestion {};
		std::vector< XrActionSuggestedBinding > vecBindings;

		const std::string &GetPath( XrPath xrPath ) const { return vecPaths.at( xrPath - 1 ); }

		std::map< std::string, PFN_xrVoidFunction > functions;
		std::function< XrResult( XrSystemId, XrSystemProperties * ) > getSystemProperties;
		std::vector< XrExtensionProperties > vecExtensions;

		// OpenXR callbacks run synchronously on the test thread
		static thread_local SOpenXRMock *pCurrent;
		template < typename T > static T &Current() { return static_cast< T & >( *pCurrent ); }
	};
}

// Check the callback signature against the OpenXR headers before returning it via xrGetInstanceProcAddr
#define MOCK_XR( name, ... ) functions[ #name ] = reinterpret_cast< PFN_xrVoidFunction >( static_cast< PFN_##name >( __VA_ARGS__ ) )
