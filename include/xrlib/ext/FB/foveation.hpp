/*
 * Copyright 2026-27 Rune Berg
 * https://github.com/1runeberg | http://runeberg.io | https://runeberg.social | https://www.youtube.com/@1RuneBerg
 * Licensed under Apache 2.0: https://www.apache.org/licenses/LICENSE-2.0
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <xrlib/ext/ext_base.hpp>

namespace xrlib::FB
{

	/// <remarks>Call CStereoRender::RequestFoveation() before Init() creates the swapchain, then apply the profile</remarks>
	class CFoveation : public CExtBase
	{
	  public:
		explicit CFoveation( XrInstance xrInstance );
		~CFoveation();
		CFoveation( const CFoveation & ) = delete;
		CFoveation &operator=( const CFoveation & ) = delete;

		/// <summary>
		/// Applies a foveation profile (requires XR_FB_foveation_configuration and XR_FB_swapchain_update_state)
		/// </summary>
		/// <param name="xrSwapchain">A swapchain created with XR_SWAPCHAIN_CREATE_FOVEATION_FRAGMENT_DENSITY_MAP_BIT_FB</param>
		/// <param name="xrLevel">Peripheral foveation level</param>
		/// <param name="fVerticalOffset">Vertical offset of the full-resolution centre in degrees (positive is up)</param>
		/// <param name="xrDynamic">Allows the runtime to adjust the foveation level</param>
		XrResult Apply( XrSession xrSession, XrSwapchain xrSwapchain, XrFoveationLevelFB xrLevel, float fVerticalOffset = 0.0f, XrFoveationDynamicFB xrDynamic = XR_FOVEATION_DYNAMIC_DISABLED_FB );

		// https://registry.khronos.org/OpenXR/specs/1.0/html/xrspec.html#XR_FB_foveation
		PFN_xrCreateFoveationProfileFB xrCreateFoveationProfileFB = nullptr;
		PFN_xrDestroyFoveationProfileFB xrDestroyFoveationProfileFB = nullptr;
		PFN_xrUpdateSwapchainFB xrUpdateSwapchainFB = nullptr;

	  private:
		XrFoveationProfileFB m_xrProfile = XR_NULL_HANDLE;
	};

} // namespace xrlib::FB
