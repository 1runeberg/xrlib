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
#include <xrlib/ext/FB/passthrough.hpp>

namespace xrlib::FB
{
	TEST_CASE_METHOD( test::SOpenXRMock, "Passthrough capabilities depend on the advertised extension version", "[xrlib][extensions][passthrough]" )
	{
		CPassthrough::SCapabilities capabilities { .flags = XR_PASSTHROUGH_CAPABILITY_COLOR_BIT_FB, .colorKnown = true };
		CHECK( CPassthrough::GetSystemCapabilities( xrInstance, 1, capabilities ) == XR_ERROR_EXTENSION_NOT_PRESENT );
		CHECK( capabilities.flags == 0 );
		CHECK_FALSE( capabilities.colorKnown );

		XrExtensionProperties extension { .type = XR_TYPE_EXTENSION_PROPERTIES };
		std::memcpy( extension.extensionName, XR_FB_PASSTHROUGH_EXTENSION_NAME, sizeof( XR_FB_PASSTHROUGH_EXTENSION_NAME ) );
		extension.extensionVersion = 2;
		vecExtensions.push_back( extension );
		getSystemProperties = []( XrSystemId system, XrSystemProperties *pProperties )
		{
			CHECK( system == 1 );
			auto *pInfo = static_cast< XrSystemPassthroughPropertiesFB * >( pProperties->next );
			REQUIRE( pInfo->type == XR_TYPE_SYSTEM_PASSTHROUGH_PROPERTIES_FB );
			pInfo->supportsPassthrough = XR_TRUE;
			return XR_SUCCESS;
		};

		REQUIRE( CPassthrough::GetSystemCapabilities( xrInstance, 1, capabilities ) == XR_SUCCESS );
		CHECK( capabilities.flags == XR_PASSTHROUGH_CAPABILITY_BIT_FB );
		CHECK_FALSE( capabilities.colorKnown );

		vecExtensions.front().extensionVersion = 3;
		getSystemProperties = []( XrSystemId, XrSystemProperties *pProperties )
		{
			auto *pInfo = static_cast< XrSystemPassthroughProperties2FB * >( pProperties->next );
			REQUIRE( pInfo->type == XR_TYPE_SYSTEM_PASSTHROUGH_PROPERTIES2_FB );
			pInfo->capabilities = XR_PASSTHROUGH_CAPABILITY_BIT_FB | XR_PASSTHROUGH_CAPABILITY_COLOR_BIT_FB;
			return XR_SUCCESS;
		};

		REQUIRE( CPassthrough::GetSystemCapabilities( xrInstance, 1, capabilities ) == XR_SUCCESS );
		CHECK( capabilities.colorKnown );
		CHECK( ( capabilities.flags & XR_PASSTHROUGH_CAPABILITY_COLOR_BIT_FB ) != 0 );
	}

	namespace
	{
		struct SPassthroughTest : test::SOpenXRMock
		{
			XrBaseInStructure passthroughNext {};
			XrBaseInStructure layerNext {};
			std::vector< std::string > vecCalls;

			SPassthroughTest()
			{
				MOCK_XR(
					xrCreatePassthroughFB,
					[]( XrSession, const XrPassthroughCreateInfoFB *pInfo, XrPassthroughFB *pHandle )
					{
						CHECK( pInfo->type == XR_TYPE_PASSTHROUGH_CREATE_INFO_FB );
						CHECK( pInfo->next == &Current< SPassthroughTest >().passthroughNext );
						*pHandle = test::Handle< XrPassthroughFB >();
						return XR_SUCCESS;
					} );
				MOCK_XR(
					xrCreatePassthroughLayerFB,
					[]( XrSession, const XrPassthroughLayerCreateInfoFB *pInfo, XrPassthroughLayerFB *pLayer )
					{
						CHECK( pInfo->next == &Current< SPassthroughTest >().layerNext );
						CHECK( pInfo->passthrough == test::Handle< XrPassthroughFB >() );
						CHECK( pInfo->purpose == XR_PASSTHROUGH_LAYER_PURPOSE_RECONSTRUCTION_FB );
						*pLayer = test::Handle< XrPassthroughLayerFB >();
						return XR_SUCCESS;
					} );
				MOCK_XR(
					xrPassthroughLayerSetStyleFB,
					[]( XrPassthroughLayerFB, const XrPassthroughStyleFB *pStyle )
					{
						CHECK( pStyle->textureOpacityFactor == 0.5f );
						return XR_SUCCESS;
					} );
				MOCK_XR(
					xrPassthroughStartFB,
					[]( XrPassthroughFB )
					{
						Current< SPassthroughTest >().vecCalls.emplace_back( "start" );
						return XR_SUCCESS;
					} );
				MOCK_XR(
					xrPassthroughPauseFB,
					[]( XrPassthroughFB )
					{
						Current< SPassthroughTest >().vecCalls.emplace_back( "pause" );
						return XR_SUCCESS;
					} );
				MOCK_XR(
					xrDestroyPassthroughLayerFB,
					[]( XrPassthroughLayerFB )
					{
						Current< SPassthroughTest >().vecCalls.emplace_back( "destroy layer" );
						return XR_SUCCESS;
					} );
				MOCK_XR(
					xrDestroyPassthroughFB,
					[]( XrPassthroughFB )
					{
						Current< SPassthroughTest >().vecCalls.emplace_back( "destroy passthrough" );
						return XR_SUCCESS;
					} );
			}
		};
	} // namespace

	TEST_CASE_METHOD( SPassthroughTest, "Passthrough keeps both next chains and releases the layer before its parent", "[xrlib][extensions][passthrough]" )
	{
		{
			CPassthrough passthrough( xrInstance );
			REQUIRE( passthrough.Init( xrSession, nullptr, &passthroughNext ) == XR_SUCCESS );
			REQUIRE( passthrough.AddLayer( xrSession, CPassthrough::ELayerType::FULLSCREEN, 0, 0, 0.5f, XR_NULL_HANDLE, &layerNext ) == XR_SUCCESS );

			std::vector< XrCompositionLayerBaseHeader * > layers;
			passthrough.GetCompositionLayers( layers );
			REQUIRE( layers.size() == 1 );
			CHECK( layers.front()->type == XR_TYPE_COMPOSITION_LAYER_PASSTHROUGH_FB );

			CHECK( passthrough.Start() == XR_SUCCESS );
			CHECK( passthrough.IsActive() );
			CHECK( passthrough.Start() == XR_SUCCESS );
			CHECK( passthrough.Stop() == XR_SUCCESS );
			CHECK_FALSE( passthrough.IsActive() );
		}

		CHECK( vecCalls == std::vector< std::string > { "start", "pause", "destroy layer", "destroy passthrough" } );
	}
}
