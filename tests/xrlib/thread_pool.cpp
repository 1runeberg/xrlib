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


#include <algorithm>
#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <future>
#include <stdexcept>
#include <vector>
#include <xrlib/thread_pool.hpp>

namespace xrlib
{
	TEST_CASE( "Thread pool returns task results and shuts down after use", "[xrlib][core][thread_pool]" )
	{
		if ( std::thread::hardware_concurrency() < MIN_THREAD_CAP )
			SKIP( "Host doesn't meet the thread pool's minimum thread count" );

		CThreadPool pool;
		auto getThreadId = [] { return std::this_thread::get_id(); };
		auto worker = pool.SubmitTask( getThreadId );
		auto render = pool.SubmitRenderTask( getThreadId );
		auto input = pool.SubmitInputTask( getThreadId );

		using namespace std::chrono_literals;
		REQUIRE( worker.wait_for( 5s ) == std::future_status::ready );
		REQUIRE( render.wait_for( 5s ) == std::future_status::ready );
		REQUIRE( input.wait_for( 5s ) == std::future_status::ready );

		const auto workerId = worker.get();
		const auto renderId = render.get();
		const auto inputId = input.get();

		CHECK( workerId != std::this_thread::get_id() );
		CHECK( workerId != renderId );
		CHECK( workerId != inputId );
		CHECK( renderId != inputId );

		auto failed = pool.SubmitTask( [] { throw std::runtime_error( "Task failed" ); } );
		REQUIRE( failed.wait_for( 5s ) == std::future_status::ready );
		CHECK_THROWS_AS( failed.get(), std::runtime_error );

		auto result = pool.SubmitTask( []( int nValue ) { return nValue * 2; }, 21 );
		REQUIRE( result.wait_for( 5s ) == std::future_status::ready );
		CHECK( result.get() == 42 );
	}

	TEST_CASE( "The pool retires idle workers and joins the remaining threads on shutdown", "[xrlib][core][thread_pool]" )
	{
		using namespace std::chrono_literals;
		const auto unThreads = std::thread::hardware_concurrency();
		if ( unThreads < MIN_THREAD_CAP )
			SKIP( "Host doesn't meet the thread pool's minimum thread count" );

		// Keep the initial workers busy until the pool grows past its scale-down limit
		const size_t unTasks = unThreads - 2 + CThreadPool::MIN_WORKER_THREADS + 1;
		std::vector< std::promise< void > > vecExits( unTasks );
		std::vector< std::future< void > > vecExited;
		std::atomic< size_t > unStarted = 0;
		std::promise< void > allStarted;

		{
			CThreadPool pool;
			std::promise< void > release;
			auto gate = release.get_future().share();

			for ( auto &onExit : vecExits )
			{
				vecExited.push_back( onExit.get_future() );
				pool.SubmitTask(
					[ &, gate ]
					{
						onExit.set_value_at_thread_exit();
						if ( ++unStarted == unTasks )
							allStarted.set_value();

						gate.wait();
					} );
			}

			const auto started = allStarted.get_future().wait_for( 10s );
			release.set_value();
			REQUIRE( started == std::future_status::ready );

			// A detached worker would still be waiting for tasks here
			const auto deadline = std::chrono::steady_clock::now() + 5s;
			const auto HasExited = []( const auto &exited ) { return exited.wait_for( 0s ) == std::future_status::ready; };
			while ( std::none_of( vecExited.begin(), vecExited.end(), HasExited ) && std::chrono::steady_clock::now() < deadline )
				std::this_thread::sleep_for( 10ms );

			REQUIRE( std::any_of( vecExited.begin(), vecExited.end(), HasExited ) );
			CHECK( pool.SubmitTask( [] { return 42; } ).get() == 42 );
		}

		for ( auto &exited : vecExited )
			CHECK( exited.wait_for( 0s ) == std::future_status::ready );
	}
}
