/*
 * Copyright 2026-27 Rune Berg
 * https://github.com/1runeberg | http://runeberg.io | https://runeberg.social | https://www.youtube.com/@1RuneBerg
 * Licensed under Apache 2.0: https://www.apache.org/licenses/LICENSE-2.0
 * SPDX-License-Identifier: Apache-2.0
 */

#include <xrlib/ext/FB/foveation.hpp>
#include <xrlib/log.hpp>

namespace xrlib::FB
{
	CFoveation::CFoveation( XrInstance xrInstance )
		: CExtBase( xrInstance, XR_FB_FOVEATION_EXTENSION_NAME )
	{
		INIT_PFN( xrInstance, xrCreateFoveationProfileFB );
		INIT_PFN( xrInstance, xrDestroyFoveationProfileFB );
		INIT_PFN( xrInstance, xrUpdateSwapchainFB );
	}

	CFoveation::~CFoveation()
	{
		if ( m_xrProfile != XR_NULL_HANDLE && xrDestroyFoveationProfileFB )
			xrDestroyFoveationProfileFB( m_xrProfile );
	}

	XrResult CFoveation::Apply( XrSession xrSession, XrSwapchain xrSwapchain, XrFoveationLevelFB xrLevel, float fVerticalOffset, XrFoveationDynamicFB xrDynamic )
	{
		if ( !xrCreateFoveationProfileFB || !xrDestroyFoveationProfileFB || !xrUpdateSwapchainFB )
			return XR_ERROR_FUNCTION_UNSUPPORTED;

		XrFoveationLevelProfileCreateInfoFB xrLevelCI { XR_TYPE_FOVEATION_LEVEL_PROFILE_CREATE_INFO_FB };
		xrLevelCI.level = xrLevel;
		xrLevelCI.verticalOffset = fVerticalOffset;
		xrLevelCI.dynamic = xrDynamic;

		XrFoveationProfileCreateInfoFB xrProfileCI { XR_TYPE_FOVEATION_PROFILE_CREATE_INFO_FB };
		xrProfileCI.next = &xrLevelCI;

		XrFoveationProfileFB xrProfile = XR_NULL_HANDLE;
		XrResult xrResult = xrCreateFoveationProfileFB( xrSession, &xrProfileCI, &xrProfile );

		if ( !XR_UNQUALIFIED_SUCCESS( xrResult ) )
		{
			LogError( GetName(), "Error creating a foveation profile: %s", XrEnumToString( xrResult ) );
			return xrResult;
		}

		XrSwapchainStateFoveationFB xrState { XR_TYPE_SWAPCHAIN_STATE_FOVEATION_FB };
		xrState.profile = xrProfile;

		xrResult = xrUpdateSwapchainFB( xrSwapchain, (XrSwapchainStateBaseHeaderFB *) &xrState );

		if ( !XR_UNQUALIFIED_SUCCESS( xrResult ) )
		{
			LogError( GetName(), "Error applying foveation to the swapchain: %s", XrEnumToString( xrResult ) );
			xrDestroyFoveationProfileFB( xrProfile );
			return xrResult;
		}

		// The swapchain retains the applied foveation state
		if ( m_xrProfile != XR_NULL_HANDLE )
			xrDestroyFoveationProfileFB( m_xrProfile );

		m_xrProfile = xrProfile;
		LogInfo( GetName(), "Foveation level %i applied", (int) xrLevel );
		return xrResult;
	}

} // namespace xrlib::FB
