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


#include <mocks/openxr.hpp>
#include <catch2/catch_test_macros.hpp>
#include <string_view>
#include <xrlib/interaction_profiles.hpp>

namespace xrlib
{
	TEST_CASE_METHOD( test::SOpenXRMock, "Each controller uses its own interaction profile and axis paths", "[xrlib][core][profiles]" )
	{
		HTCVive vive;
		MicrosoftMixedReality microsoft;
		OculusTouch touch;
		ValveIndex index;
		ValveFrame frame;

		BaseController base;
		base.vecSupportedControllers = { &vive, &microsoft, &touch, &index, &frame };
		REQUIRE( base.AddBinding( xrInstance, xrAction, XR_HAND_LEFT_EXT, InputComponent::AxisControl, InputQualifier::X ) == XR_SUCCESS );

		for ( auto *pController : base.vecSupportedControllers )
		{
			CAPTURE( pController->Path() );
			REQUIRE( pController->vecSuggestedBindings.size() == 1 );
			const auto &binding = pController->vecSuggestedBindings.front();
			CHECK( binding.action == xrAction );
			CHECK( GetPath( binding.binding ) == ( pController == &vive ? "/user/hand/left/input/trackpad/x" : "/user/hand/left/input/thumbstick/x" ) );
		}

		CHECK( std::string_view( vive.Path() ) == "/interaction_profiles/htc/vive_controller" );
		CHECK( std::string_view( microsoft.Path() ) == "/interaction_profiles/microsoft/motion_controller" );
		CHECK( std::string_view( touch.Path() ) == "/interaction_profiles/oculus/touch_controller" );
		CHECK( std::string_view( index.Path() ) == "/interaction_profiles/valve/index_controller" );
		CHECK( std::string_view( frame.Path() ) == "/interaction_profiles/valve/frame_controller_valve" );
	}

	TEST_CASE_METHOD( test::SOpenXRMock, "An unmapped button doesn't prevent bindings on other controllers", "[xrlib][core][profiles]" )
	{
		HTCVive vive;
		OculusTouch touch;
		BaseController base;
		base.vecSupportedControllers = { &vive, &touch };

		for ( auto hand : { XR_HAND_LEFT_EXT, XR_HAND_RIGHT_EXT } )
			REQUIRE( base.AddBinding( xrInstance, xrAction, hand, InputComponent::PrimaryButton, InputQualifier::Click ) == XR_SUCCESS );

		CHECK( vive.vecSuggestedBindings.empty() );
		REQUIRE( touch.vecSuggestedBindings.size() == 2 );
		CHECK( GetPath( touch.vecSuggestedBindings[ 0 ].binding ) == "/user/hand/left/input/x/click" );
		CHECK( GetPath( touch.vecSuggestedBindings[ 1 ].binding ) == "/user/hand/right/input/a/click" );
	}

	TEST_CASE_METHOD( test::SOpenXRMock, "Frame bindings match the component and hand", "[xrlib][core][profiles][frame]" )
	{
		ValveFrame frame;

		struct SBindingCase
		{
			InputComponent component;
			const char *pccLeft;
			const char *pccRight;
			std::vector< InputQualifier > vecQualifiers;
		};

		using Qualifier = InputQualifier;

		const std::vector< SBindingCase > vecCases = {
			{ .component = InputComponent::GripPose, .pccLeft = "/input/grip/pose", .pccRight = "/input/grip/pose", .vecQualifiers = { Qualifier::None } },
			{ .component = InputComponent::AimPose, .pccLeft = "/input/aim/pose", .pccRight = "/input/aim/pose", .vecQualifiers = { Qualifier::None } },
			{ .component = InputComponent::Haptic, .pccLeft = "/output/haptic", .pccRight = "/output/haptic", .vecQualifiers = { Qualifier::None } },
			{ .component = InputComponent::Trigger, .pccLeft = "/input/trigger", .pccRight = "/input/trigger", .vecQualifiers = { Qualifier::Click, Qualifier::Touch, Qualifier::Value } },
			{ .component = InputComponent::Squeeze, .pccLeft = "/input/squeeze", .pccRight = "/input/squeeze", .vecQualifiers = { Qualifier::Click, Qualifier::Touch, Qualifier::Value } },
			{ .component = InputComponent::AxisControl, .pccLeft = "/input/thumbstick", .pccRight = "/input/thumbstick", .vecQualifiers = { Qualifier::None, Qualifier::Click, Qualifier::Touch, Qualifier::X, Qualifier::Y } },
			{ .component = InputComponent::PrimaryButton, .pccLeft = "/input/dpad_down", .pccRight = "/input/a", .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::SecondaryButton, .pccLeft = "/input/dpad_right", .pccRight = "/input/b", .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::Menu, .pccLeft = "/input/view", .pccRight = "/input/menu", .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::System, .pccLeft = "/input/system", .pccRight = "/input/system", .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::Shoulder, .pccLeft = "/input/shoulder", .pccRight = "/input/shoulder", .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::DpadUp, .pccLeft = "/input/dpad_up", .pccRight = nullptr, .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::DpadDown, .pccLeft = "/input/dpad_down", .pccRight = nullptr, .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::DpadLeft, .pccLeft = "/input/dpad_left", .pccRight = nullptr, .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::DpadRight, .pccLeft = "/input/dpad_right", .pccRight = nullptr, .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::ButtonA, .pccLeft = nullptr, .pccRight = "/input/a", .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::ButtonB, .pccLeft = nullptr, .pccRight = "/input/b", .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::ButtonX, .pccLeft = nullptr, .pccRight = "/input/x", .vecQualifiers = { Qualifier::Click, Qualifier::Touch } },
			{ .component = InputComponent::ButtonY, .pccLeft = nullptr, .pccRight = "/input/y", .vecQualifiers = { Qualifier::Click, Qualifier::Touch } }
		};
		const std::vector< std::string > vecSuffixes = { "", "/click", "/touch", "/value", "/force", "/x", "/y" };

		for ( const auto &[component, pccLeft, pccRight, vecQualifiers ] : vecCases )
		{
			for ( auto hand : { XR_HAND_LEFT_EXT, XR_HAND_RIGHT_EXT } )
			{
				const bool bLeft = hand == XR_HAND_LEFT_EXT;
				const char *pccComponent = bLeft ? pccLeft : pccRight;

				for ( auto qualifier : vecQualifiers )
				{
					CAPTURE( component, hand, qualifier );
					const size_t unBefore = frame.vecSuggestedBindings.size();
					REQUIRE( frame.AddBinding( xrInstance, xrAction, hand, component, qualifier ) == XR_SUCCESS );

					if ( !pccComponent )
					{
						CHECK( frame.vecSuggestedBindings.size() == unBefore );
						continue;
					}

					REQUIRE( frame.vecSuggestedBindings.size() == unBefore + 1 );
					const std::string sHand = bLeft ? "/user/hand/left" : "/user/hand/right";
					CHECK( GetPath( frame.vecSuggestedBindings.back().binding ) == sHand + pccComponent + vecSuffixes.at( static_cast< size_t >( qualifier ) ) );
				}
			}
		}
	}

	TEST_CASE_METHOD( test::SOpenXRMock, "Invalid Frame bindings leave existing suggestions intact", "[xrlib][core][profiles][frame]" )
	{
		ValveFrame frame;
		REQUIRE( frame.AddBinding( xrInstance, xrAction, XR_HAND_LEFT_EXT, InputComponent::Trigger, InputQualifier::None ) == XR_SUCCESS );

		CHECK( frame.AddBinding( xrInstance, xrAction, XR_HAND_MAX_ENUM_EXT, InputComponent::Trigger, InputQualifier::Value ) == XR_ERROR_VALIDATION_FAILURE );
		CHECK( frame.AddBinding( xrInstance, xrAction, XR_HAND_LEFT_EXT, InputComponent::Trigger, InputQualifier::Force ) == XR_ERROR_PATH_UNSUPPORTED );
		CHECK( frame.AddBinding( xrInstance, xrAction, XR_HAND_LEFT_EXT, InputComponent::GripPose, InputQualifier::Click ) == XR_ERROR_PATH_UNSUPPORTED );
		CHECK( frame.AddBinding( xrInstance, xrAction, XR_HAND_RIGHT_EXT, InputComponent::ButtonA, InputQualifier::Value ) == XR_ERROR_PATH_UNSUPPORTED );

		REQUIRE( frame.vecSuggestedBindings.size() == 1 );
		CHECK( GetPath( frame.vecSuggestedBindings.front().binding ) == "/user/hand/left/input/trigger/value" );
	}

	TEST_CASE_METHOD( test::SOpenXRMock, "Suggested bindings retain the action handles and next chain", "[xrlib][core][profiles]" )
	{
		ValveFrame frame;
		const auto xrHaptic = reinterpret_cast< XrAction >( 2 );
		std::string sPath = "/user/hand/right/output/haptic";
		REQUIRE( frame.AddBinding( xrInstance, xrAction, XR_HAND_RIGHT_EXT, InputComponent::ButtonA, InputQualifier::None ) == XR_SUCCESS );
		REQUIRE( frame.AddBinding( xrInstance, xrHaptic, sPath ) == XR_SUCCESS );

		XrBaseInStructure next {};
		REQUIRE( frame.SuggestBindings( xrInstance, &next ) == XR_SUCCESS );
		CHECK( xrSuggestion.type == XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING );
		CHECK( xrSuggestion.next == &next );
		CHECK( GetPath( xrSuggestion.interactionProfile ) == frame.Path() );

		REQUIRE( vecBindings.size() == 2 );
		CHECK( vecBindings[ 0 ].action == xrAction );
		CHECK( GetPath( vecBindings[ 0 ].binding ) == "/user/hand/right/input/a/click" );
		CHECK( vecBindings[ 1 ].action == xrHaptic );
		CHECK( GetPath( vecBindings[ 1 ].binding ) == sPath );
	}

	TEST_CASE_METHOD( test::SOpenXRMock, "Controller bindings return OpenXR path and suggestion errors", "[xrlib][core][profiles]" )
	{
		ValveFrame frame;
		BaseController base;
		base.vecSupportedControllers = { &frame };

		xrPathResult = XR_ERROR_INSTANCE_LOST;
		CHECK( base.AddBinding( xrInstance, xrAction, XR_HAND_LEFT_EXT, InputComponent::Trigger, InputQualifier::Value ) == xrPathResult );
		CHECK( frame.vecSuggestedBindings.empty() );
		CHECK( frame.SuggestBindings( xrInstance, nullptr ) == xrPathResult );
		CHECK( xrSuggestion.type == XR_TYPE_UNKNOWN );

		xrPathResult = XR_SUCCESS;
		REQUIRE( frame.AddBinding( xrInstance, xrAction, XR_HAND_LEFT_EXT, InputComponent::AimPose, InputQualifier::None ) == XR_SUCCESS );

		xrSuggestResult = XR_ERROR_PATH_UNSUPPORTED;
		CHECK( frame.SuggestBindings( xrInstance, nullptr ) == xrSuggestResult );
		CHECK( xrSuggestion.next == nullptr );
	}
}
