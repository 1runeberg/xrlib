/*
 * Copyright 2026-27 Rune Berg
 * https://github.com/1runeberg | http://runeberg.io | https://runeberg.social | https://www.youtube.com/@1RuneBerg
 * Licensed under Apache 2.0: https://www.apache.org/licenses/LICENSE-2.0
 * SPDX-License-Identifier: Apache-2.0
 */

#include <xrlib/ext/META/passthrough_color_lut.hpp>
#include <xrlib/log.hpp>

#include <algorithm>

namespace xrlib::META
{
	CPassthroughColorLut::CPassthroughColorLut( XrInstance xrInstance )
		: CExtBase( xrInstance, XR_META_PASSTHROUGH_COLOR_LUT_EXTENSION_NAME )
	{
		INIT_PFN( xrInstance, xrCreatePassthroughColorLutMETA );
		INIT_PFN( xrInstance, xrDestroyPassthroughColorLutMETA );
		INIT_PFN( xrInstance, xrUpdatePassthroughColorLutMETA );
		INIT_PFN( xrInstance, xrPassthroughLayerSetStyleFB );
	}

	CPassthroughColorLut::~CPassthroughColorLut() { Destroy(); }

	uint32_t CPassthroughColorLut::GetMaxResolution( XrSystemId xrSystemId ) const
	{
		XrSystemPassthroughColorLutPropertiesMETA xrLutProperties { XR_TYPE_SYSTEM_PASSTHROUGH_COLOR_LUT_PROPERTIES_META };
		XrSystemProperties xrProperties { XR_TYPE_SYSTEM_PROPERTIES };
		xrProperties.next = &xrLutProperties;

		if ( !XR_UNQUALIFIED_SUCCESS( xrGetSystemProperties( m_xrInstance, xrSystemId, &xrProperties ) ) )
			return 0;

		return xrLutProperties.maxColorLutResolution;
	}

	size_t CPassthroughColorLut::ExpectedBytes( uint32_t unResolution, XrPassthroughColorLutChannelsMETA xrChannels ) const
	{
		if ( !unResolution || ( xrChannels != XR_PASSTHROUGH_COLOR_LUT_CHANNELS_RGB_META && xrChannels != XR_PASSTHROUGH_COLOR_LUT_CHANNELS_RGBA_META ) )
			return 0;

		const uint32_t channels = xrChannels == XR_PASSTHROUGH_COLOR_LUT_CHANNELS_RGBA_META ? 4 : 3;
		if ( unResolution > UINT32_MAX / channels / unResolution / unResolution )
			return 0;

		return channels * unResolution * unResolution * unResolution;
	}

	XrResult CPassthroughColorLut::Create( XrPassthroughFB xrPassthrough, uint32_t unResolution, XrPassthroughColorLutChannelsMETA xrChannels, const std::vector< uint8_t > &vecData )
	{
		if ( !xrCreatePassthroughColorLutMETA || !xrDestroyPassthroughColorLutMETA )
			return XR_ERROR_FUNCTION_UNSUPPORTED;

		if ( unResolution == 0 || ( unResolution & ( unResolution - 1 ) ) != 0 )
		{
			LogError( GetName(), "A table's resolution must be a power of two, %u given", unResolution );
			return XR_ERROR_VALIDATION_FAILURE;
		}

		const size_t bytes = ExpectedBytes( unResolution, xrChannels );
		if ( !bytes )
			return XR_ERROR_VALIDATION_FAILURE;

		if ( vecData.size() != bytes )
		{
			LogError( GetName(), "A table of %u cells an axis with %s channels needs %zu bytes, %zu given", unResolution, xrChannels == XR_PASSTHROUGH_COLOR_LUT_CHANNELS_RGBA_META ? "RGBA" : "RGB", bytes, vecData.size() );
			return XR_ERROR_PASSTHROUGH_COLOR_LUT_BUFFER_SIZE_MISMATCH_META;
		}

		XrPassthroughColorLutCreateInfoMETA xrCreateInfo { XR_TYPE_PASSTHROUGH_COLOR_LUT_CREATE_INFO_META };
		xrCreateInfo.channels = xrChannels;
		xrCreateInfo.resolution = unResolution;
		xrCreateInfo.data.bufferSize = static_cast< uint32_t >( vecData.size() );
		xrCreateInfo.data.buffer = vecData.data();

		XrPassthroughColorLutMETA replacement = XR_NULL_HANDLE;
		const XrResult xrResult = xrCreatePassthroughColorLutMETA( xrPassthrough, &xrCreateInfo, &replacement );

		if ( !XR_UNQUALIFIED_SUCCESS( xrResult ) )
		{
			LogError( GetName(), "Error creating a passthrough colour table: %s", XrEnumToString( xrResult ) );
			return xrResult;
		}

		Destroy();
		m_xrLut = replacement;
		m_unResolution = unResolution;
		m_xrChannels = xrChannels;
		return xrResult;
	}

	XrResult CPassthroughColorLut::Update( const std::vector< uint8_t > &vecData )
	{
		if ( m_xrLut == XR_NULL_HANDLE )
			return XR_ERROR_HANDLE_INVALID;

		if ( !xrUpdatePassthroughColorLutMETA )
			return XR_ERROR_FUNCTION_UNSUPPORTED;

		if ( vecData.size() != ExpectedBytes( m_unResolution, m_xrChannels ) )
		{
			LogError( GetName(), "The table's update needs %zu bytes, %zu given", ExpectedBytes( m_unResolution, m_xrChannels ), vecData.size() );
			return XR_ERROR_PASSTHROUGH_COLOR_LUT_BUFFER_SIZE_MISMATCH_META;
		}

		XrPassthroughColorLutUpdateInfoMETA xrUpdateInfo { XR_TYPE_PASSTHROUGH_COLOR_LUT_UPDATE_INFO_META };
		xrUpdateInfo.data.bufferSize = static_cast< uint32_t >( vecData.size() );
		xrUpdateInfo.data.buffer = vecData.data();

		const XrResult xrResult = xrUpdatePassthroughColorLutMETA( m_xrLut, &xrUpdateInfo );

		if ( !XR_UNQUALIFIED_SUCCESS( xrResult ) )
			LogError( GetName(), "Error updating the passthrough colour table: %s", XrEnumToString( xrResult ) );

		return xrResult;
	}

	XrResult CPassthroughColorLut::Apply( XrPassthroughLayerFB xrLayer, float fWeight, float fOpacity, XrColor4f xrEdgeColor, void *pNext )
	{
		if ( m_xrLut == XR_NULL_HANDLE )
			return XR_ERROR_HANDLE_INVALID;

		if ( !xrPassthroughLayerSetStyleFB )
			return XR_ERROR_FUNCTION_UNSUPPORTED;

		XrPassthroughColorMapLutMETA xrMap { XR_TYPE_PASSTHROUGH_COLOR_MAP_LUT_META };
		xrMap.next = pNext;
		xrMap.colorLut = m_xrLut;
		xrMap.weight = std::clamp( fWeight, 0.0f, 1.0f );

		XrPassthroughStyleFB xrStyle { XR_TYPE_PASSTHROUGH_STYLE_FB };
		xrStyle.next = &xrMap;
		xrStyle.textureOpacityFactor = fOpacity;
		xrStyle.edgeColor = xrEdgeColor;

		const XrResult xrResult = xrPassthroughLayerSetStyleFB( xrLayer, &xrStyle );

		if ( !XR_UNQUALIFIED_SUCCESS( xrResult ) )
			LogError( GetName(), "Error applying the passthrough colour table: %s", XrEnumToString( xrResult ) );

		return xrResult;
	}

	XrResult CPassthroughColorLut::ApplyInterpolated( XrPassthroughLayerFB xrLayer, const CPassthroughColorLut &target, float fWeight, float fOpacity, XrColor4f xrEdgeColor, void *pNext )
	{
		if ( m_xrLut == XR_NULL_HANDLE || target.m_xrLut == XR_NULL_HANDLE )
			return XR_ERROR_HANDLE_INVALID;

		if ( !xrPassthroughLayerSetStyleFB )
			return XR_ERROR_FUNCTION_UNSUPPORTED;

		XrPassthroughColorMapInterpolatedLutMETA xrMap { XR_TYPE_PASSTHROUGH_COLOR_MAP_INTERPOLATED_LUT_META };
		xrMap.next = pNext;
		xrMap.sourceColorLut = m_xrLut;
		xrMap.targetColorLut = target.m_xrLut;
		xrMap.weight = std::clamp( fWeight, 0.0f, 1.0f );

		XrPassthroughStyleFB xrStyle { XR_TYPE_PASSTHROUGH_STYLE_FB };
		xrStyle.next = &xrMap;
		xrStyle.textureOpacityFactor = fOpacity;
		xrStyle.edgeColor = xrEdgeColor;

		const XrResult xrResult = xrPassthroughLayerSetStyleFB( xrLayer, &xrStyle );

		if ( !XR_UNQUALIFIED_SUCCESS( xrResult ) )
			LogError( GetName(), "Error applying the blended passthrough colour tables: %s", XrEnumToString( xrResult ) );

		return xrResult;
	}

	XrResult CPassthroughColorLut::Remove( XrPassthroughLayerFB xrLayer, float fOpacity, XrColor4f xrEdgeColor )
	{
		if ( !xrPassthroughLayerSetStyleFB )
			return XR_ERROR_FUNCTION_UNSUPPORTED;

		XrPassthroughStyleFB xrStyle { XR_TYPE_PASSTHROUGH_STYLE_FB };
		xrStyle.textureOpacityFactor = fOpacity;
		xrStyle.edgeColor = xrEdgeColor;

		const XrResult xrResult = xrPassthroughLayerSetStyleFB( xrLayer, &xrStyle );

		if ( !XR_UNQUALIFIED_SUCCESS( xrResult ) )
			LogError( GetName(), "Error taking the colour table off a passthrough layer: %s", XrEnumToString( xrResult ) );

		return xrResult;
	}

	void CPassthroughColorLut::Destroy()
	{
		if ( m_xrLut != XR_NULL_HANDLE && xrDestroyPassthroughColorLutMETA )
			xrDestroyPassthroughColorLutMETA( m_xrLut );

		m_xrLut = XR_NULL_HANDLE;
		m_unResolution = 0;
	}

} // namespace xrlib::META
