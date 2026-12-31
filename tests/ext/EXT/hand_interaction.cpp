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
#include <xrlib/ext/EXT/hand_interaction.hpp>

namespace xrlib::EXT
{
	TEST_CASE_METHOD( test::SOpenXRMock, "Hand interaction bindings use the requested hand and component", "[xrlib][extensions][hand_interaction]" )
	{
		using Component = CHandInteraction::EHandInteractionComponent;
		const std::vector< std::pair< Component, std::string > > vecComponents = {
			{ Component::PinchPose, "pinch_ext/pose" },
			{ Component::Poke, "poke_ext/pose" },
			{ Component::PinchValue, "pinch_ext/value" },
			{ Component::PinchReady, "pinch_ext/ready_ext" },
			{ Component::AimActivateValue, "aim_activate_ext/value" },
			{ Component::AimActivateReady, "aim_activate_ext/ready_ext" },
			{ Component::GraspValue, "grasp_ext/value" },
			{ Component::GraspReady, "grasp_ext/ready_ext" }
		};

		SHandInteraction profile;
		for ( const auto &[ component, sPath ] : vecComponents )
		{
			for ( auto hand : { XR_HAND_LEFT_EXT, XR_HAND_RIGHT_EXT } )
			{
				CAPTURE( sPath, hand );
				const std::string sHand = hand == XR_HAND_LEFT_EXT ? "/user/hand/left/input/" : "/user/hand/right/input/";
				REQUIRE( profile.AddBinding( xrInstance, xrAction, hand, component ) == XR_SUCCESS );
				REQUIRE_FALSE( profile.vecSuggestedBindings.empty() );
				CHECK( GetPath( profile.vecSuggestedBindings.back().binding ) == sHand + sPath );
			}
		}

		REQUIRE( profile.SuggestBindings( xrInstance, nullptr ) == XR_SUCCESS );
		CHECK( GetPath( xrSuggestion.interactionProfile ) == "/interaction_profiles/ext/hand_interaction_ext" );
		CHECK( vecBindings.size() == 2 * vecComponents.size() );
	}

	TEST_CASE_METHOD( test::SOpenXRMock, "Hand interaction skips failed paths and rejects controller bindings", "[xrlib][extensions][hand_interaction]" )
	{
		SHandInteraction profile;
		CHECK( profile.AddBinding( xrInstance, xrAction, XR_HAND_LEFT_EXT, InputComponent::Trigger, InputQualifier::Click ) == XR_ERROR_PATH_INVALID );

		xrPathResult = XR_ERROR_INSTANCE_LOST;
		CHECK( profile.AddBinding( xrInstance, xrAction, XR_HAND_LEFT_EXT, CHandInteraction::EHandInteractionComponent::Poke ) == xrPathResult );
		CHECK( profile.vecSuggestedBindings.empty() );
	}
}
