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
#include <stdexcept>
#include <xrvk/pipeline_workers.hpp>

namespace xrlib
{
	TEST_CASE( "A pipeline worker reports failed builds once and continues with the next job", "[xrvk][pipeline_workers]" )
	{
		CPipelineWorkers workers( VK_NULL_HANDLE, 1 );
		workers.Queue( 7, []( VkPipeline & ) { return VK_ERROR_OUT_OF_DEVICE_MEMORY; } );
		workers.Queue( 3, []( VkPipeline & ) -> VkResult { throw std::runtime_error( "Pipeline failed" ); } );
		workers.Wait();

		CHECK( workers.GetQueuedCount() == 2 );
		CHECK( workers.GetCollectedCount() == 0 );

		const auto vecFailed = workers.Collect();
		REQUIRE( vecFailed.size() == 2 );
		CHECK( vecFailed[ 0 ].unPipelineIndex == 7 );
		CHECK( vecFailed[ 0 ].result == VK_ERROR_OUT_OF_DEVICE_MEMORY );
		CHECK( vecFailed[ 1 ].unPipelineIndex == 3 );
		CHECK( vecFailed[ 1 ].result == VK_ERROR_INITIALIZATION_FAILED );
		CHECK( workers.GetCollectedCount() == 2 );
		CHECK( workers.Collect().empty() );

		workers.Queue( 5, []( VkPipeline & ) { return VK_SUCCESS; } );
		workers.Wait();

		const auto vecBuilt = workers.Collect();
		REQUIRE( vecBuilt.size() == 1 );
		CHECK( vecBuilt.front().unPipelineIndex == 5 );
		CHECK( vecBuilt.front().result == VK_SUCCESS );
		CHECK( workers.GetCollectedCount() == 3 );
	}
} // namespace xrlib
