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
#include <xrvk/renderables.hpp>

namespace xrlib
{
	namespace
	{
		std::vector< uint32_t > SortSections( std::vector< SQueuedDraw > &vecDraws )
		{
			SortQueuedDraws( vecDraws );

			std::vector< uint32_t > vecSections;
			for ( const auto &draw : vecDraws )
				vecSections.push_back( draw.section );

			return vecSections;
		}
	} // namespace

	TEST_CASE( "Opaque draws sort front to back and transparent draws back to front", "[xrvk][renderables]" )
	{
		std::vector< SQueuedDraw > vecDraws {
			{ .section = 0, .depth = 1.f, .queue = ERenderQueue::Transparent },
			{ .section = 1, .depth = 5.f, .queue = ERenderQueue::Opaque },
			{ .section = 2, .depth = 3.f, .queue = ERenderQueue::Transparent },
			{ .section = 3, .depth = 2.f, .queue = ERenderQueue::Opaque },
			{ .section = 4, .depth = 3.f, .queue = ERenderQueue::Transparent },
			{ .section = 5, .depth = 2.f, .queue = ERenderQueue::Opaque },
		};

		CHECK( SortSections( vecDraws ) == std::vector< uint32_t > { 3, 5, 1, 2, 4, 0 } );
	}

	TEST_CASE( "Background and post scene draws keep their list order around scene geometry", "[xrvk][renderables]" )
	{
		std::vector< SQueuedDraw > vecDraws {
			{ .section = 0, .depth = 4.f, .queue = ERenderQueue::PostScene },
			{ .section = 1, .depth = 3.f, .queue = ERenderQueue::Background },
			{ .section = 2, .depth = 1.f, .queue = ERenderQueue::PostScene },
			{ .section = 3, .depth = 2.f, .queue = ERenderQueue::Opaque },
			{ .section = 4, .depth = 1.f, .queue = ERenderQueue::Background },
		};

		CHECK( SortSections( vecDraws ) == std::vector< uint32_t > { 1, 4, 3, 0, 2 } );
	}
} // namespace xrlib
