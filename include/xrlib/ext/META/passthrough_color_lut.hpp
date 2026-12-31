/*
 * Copyright 2026-27 Rune Berg
 * https://github.com/1runeberg | http://runeberg.io | https://runeberg.social | https://www.youtube.com/@1RuneBerg
 * Licensed under Apache 2.0: https://www.apache.org/licenses/LICENSE-2.0
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <xrlib/ext/ext_base.hpp>

#include <cstdint>
#include <vector>

namespace xrlib::META
{
	class CPassthroughColorLut : public CExtBase
	{
	  public:
		explicit CPassthroughColorLut( XrInstance xrInstance );
		~CPassthroughColorLut();
		CPassthroughColorLut( const CPassthroughColorLut & ) = delete;
		CPassthroughColorLut &operator=( const CPassthroughColorLut & ) = delete;

		/// <summary>
		/// Maximum cells per axis (0 if the system properties query fails)
		/// </summary>
		uint32_t GetMaxResolution( XrSystemId xrSystemId ) const;

		/// <summary>
		/// Replaces this object's table
		/// </summary>
		/// <remarks>Requires XR_FB_passthrough</remarks>
		/// <param name="unResolution">Cells per axis (power of two, up to GetMaxResolution)</param>
		/// <param name="xrChannels">RGB or RGBA cells</param>
		/// <param name="vecData">One byte per sRGB channel, with red varying fastest, then green, then blue</param>
		/// <returns>XR_ERROR_VALIDATION_FAILURE unless resolution is a power of two, or
		/// XR_ERROR_PASSTHROUGH_COLOR_LUT_BUFFER_SIZE_MISMATCH_META for a size mismatch</returns>
		XrResult Create( XrPassthroughFB xrPassthrough, uint32_t unResolution, XrPassthroughColorLutChannelsMETA xrChannels, const std::vector< uint8_t > &vecData );

		/// <summary>
		/// Updates every layer using the table. Resolution and channel count stay fixed
		/// </summary>
		/// <returns>XR_ERROR_PASSTHROUGH_COLOR_LUT_BUFFER_SIZE_MISMATCH_META if the byte count differs</returns>
		XrResult Update( const std::vector< uint8_t > &vecData );

		/// <summary>
		/// Replaces the layer style with this table. Multiple layers can share it
		/// </summary>
		/// <param name="fWeight">Blend from camera colours (0) to the table (1), clamped to [0, 1]</param>
		/// <param name="xrEdgeColor">Layer edge colour (unaffected by the table)</param>
		/// <param name="pNext">Optional extension chain. Additional colour maps aren't allowed</param>
		XrResult Apply( XrPassthroughLayerFB xrLayer, float fWeight, float fOpacity = 1.0f, XrColor4f xrEdgeColor = { 0.0f, 0.0f, 0.0f, 0.0f }, void *pNext = nullptr );

		/// <summary>
		/// Replaces the layer style with a blend of both tables
		/// </summary>
		/// <param name="fWeight">Blend from this table (0) to target (1), clamped to [0, 1]</param>
		/// <param name="xrEdgeColor">Layer edge colour (unaffected by the blend)</param>
		/// <param name="pNext">Optional extension chain. Additional colour maps aren't allowed</param>
		XrResult ApplyInterpolated( XrPassthroughLayerFB xrLayer, const CPassthroughColorLut &target, float fWeight, float fOpacity = 1.0f, XrColor4f xrEdgeColor = { 0.0f, 0.0f, 0.0f, 0.0f }, void *pNext = nullptr );

		/// <summary>
		/// Removes the table and sets the supplied opacity and edge colour
		/// </summary>
		XrResult Remove( XrPassthroughLayerFB xrLayer, float fOpacity = 1.0f, XrColor4f xrEdgeColor = { 0.0f, 0.0f, 0.0f, 0.0f } );

		/// <summary>Destroys this object's table</summary>
		/// <remarks>Layers retain their applied colours until their style changes</remarks>
		void Destroy();
		XrPassthroughColorLutMETA GetHandle() const { return m_xrLut; }
		uint32_t GetResolution() const { return m_unResolution; }
		XrPassthroughColorLutChannelsMETA GetChannels() const { return m_xrChannels; }

		// https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html#XR_META_passthrough_color_lut
		PFN_xrCreatePassthroughColorLutMETA xrCreatePassthroughColorLutMETA = nullptr;
		PFN_xrDestroyPassthroughColorLutMETA xrDestroyPassthroughColorLutMETA = nullptr;
		PFN_xrUpdatePassthroughColorLutMETA xrUpdatePassthroughColorLutMETA = nullptr;

		PFN_xrPassthroughLayerSetStyleFB xrPassthroughLayerSetStyleFB = nullptr;

	  private:
		size_t ExpectedBytes( uint32_t unResolution, XrPassthroughColorLutChannelsMETA xrChannels ) const;

		XrPassthroughColorLutMETA m_xrLut = XR_NULL_HANDLE;
		uint32_t m_unResolution = 0;
		XrPassthroughColorLutChannelsMETA m_xrChannels = XR_PASSTHROUGH_COLOR_LUT_CHANNELS_RGB_META;
	};

} // namespace xrlib::META
