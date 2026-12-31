/*
 * Copyright 2026-27 Rune Berg
 * https://github.com/1runeberg | http://runeberg.io
 * Licensed under Apache 2.0: https://www.apache.org/licenses/LICENSE-2.0
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include <xrlib/vulkan.hpp>

namespace xrlib
{

	/// <remarks>Workers take jobs in queue order. The caller collects completed pipelines</remarks>
	class CPipelineWorkers
	{
	  public:
		using Job = std::function< VkResult( VkPipeline &outPipeline ) >;

		struct SBuilt
		{
			uint32_t unPipelineIndex = 0;
			VkPipeline vkPipeline = VK_NULL_HANDLE;
			VkResult result = VK_SUCCESS;
		};

		CPipelineWorkers( VkDevice vkLogicalDevice, uint32_t unThreads )
			: m_vkLogicalDevice( vkLogicalDevice )
		{
			try
			{
				for ( uint32_t i = 0; i < unThreads; ++i )
					m_vecThreads.emplace_back( [ this ] { Run(); } );
			}
			catch ( const std::exception & )
			{
				if ( m_vecThreads.empty() )
					throw;

				LogWarning( XRLIB_NAME, "Started %zu of %u pipeline workers", m_vecThreads.size(), unThreads );
			}
		}

		/// <remarks>Drops jobs that haven't started, waits for active builds and destroys uncollected pipelines</remarks>
		~CPipelineWorkers()
		{
			{
				std::lock_guard< std::mutex > lock( m_mutex );
				m_bStop = true;
			}

			m_wake.notify_all();

			for ( auto &thread : m_vecThreads )
				thread.join();

			for ( const auto &built : m_vecBuilt )
				if ( built.vkPipeline != VK_NULL_HANDLE )
					vkDestroyPipeline( m_vkLogicalDevice, built.vkPipeline, nullptr );
		}

		CPipelineWorkers( const CPipelineWorkers & ) = delete;
		CPipelineWorkers &operator=( const CPipelineWorkers & ) = delete;

		void Queue( uint32_t unPipelineIndex, Job job )
		{
			{
				std::lock_guard< std::mutex > lock( m_mutex );
				m_vecJobs.push_back( { unPipelineIndex, std::move( job ) } );
			}

			m_wake.notify_one();
		}

		/// <returns>Build results completed since the last collection, including failures</returns>
		std::vector< SBuilt > Collect()
		{
			std::lock_guard< std::mutex > lock( m_mutex );
			std::vector< SBuilt > built;
			built.swap( m_vecBuilt );

			for ( const auto unJob : m_vecBuiltJobs )
				m_vecJobs[ unJob ].bCollected = true;

			m_vecBuiltJobs.clear();

			while ( m_unCollected < m_vecJobs.size() && m_vecJobs[ m_unCollected ].bCollected )
				++m_unCollected;

			return built;
		}

		/// <summary>Waits for all queued builds to finish</summary>
		/// <remarks>Call Collect to retrieve the results</remarks>
		void Wait()
		{
			std::unique_lock< std::mutex > lock( m_mutex );
			m_done.wait( lock, [ this ] { return m_unFinished == m_vecJobs.size(); } );
		}

		uint32_t GetQueuedCount()
		{
			std::lock_guard< std::mutex > lock( m_mutex );
			return static_cast< uint32_t >( m_vecJobs.size() );
		}

		/// <returns>Number of consecutive collected jobs from the start of the queue</returns>
		uint32_t GetCollectedCount()
		{
			std::lock_guard< std::mutex > lock( m_mutex );
			return static_cast< uint32_t >( m_unCollected );
		}

		/// <returns>Total build time summed across workers (milliseconds)</returns>
		double GetBuildMs()
		{
			std::lock_guard< std::mutex > lock( m_mutex );
			return m_dBuildMs;
		}

	  private:
		struct SJob
		{
			uint32_t unPipelineIndex = 0;
			Job job;
			bool bCollected = false;
		};

		void Run()
		{
			for ( ;; )
			{
				std::unique_lock< std::mutex > lock( m_mutex );
				m_wake.wait( lock, [ this ] { return m_bStop || m_unNext < m_vecJobs.size(); } );

				if ( m_bStop )
					return;

				const size_t unJob = m_unNext++;
				SBuilt built { m_vecJobs[ unJob ].unPipelineIndex };
				Job job = std::move( m_vecJobs[ unJob ].job );
				lock.unlock();

				const auto started = std::chrono::steady_clock::now();

				try
				{
					built.result = job( built.vkPipeline );
				}
				catch ( ... )
				{
					built.result = VK_ERROR_INITIALIZATION_FAILED;
				}

				// Release captured shaders and state outside the lock
				job = nullptr;
				const double dMs = std::chrono::duration< double, std::milli >( std::chrono::steady_clock::now() - started ).count();

				lock.lock();
				m_vecBuilt.push_back( built );
				m_vecBuiltJobs.push_back( unJob );
				m_dBuildMs += dMs;
				++m_unFinished;
				lock.unlock();
				m_done.notify_all();
			}
		}

		VkDevice m_vkLogicalDevice = VK_NULL_HANDLE;
		std::vector< std::thread > m_vecThreads;
		std::mutex m_mutex;
		std::condition_variable m_wake, m_done;
		std::vector< SJob > m_vecJobs;
		std::vector< SBuilt > m_vecBuilt;
		std::vector< size_t > m_vecBuiltJobs; ///< Job indices corresponding to m_vecBuilt
		size_t m_unNext = 0;
		size_t m_unFinished = 0;
		size_t m_unCollected = 0;
		double m_dBuildMs = 0;
		bool m_bStop = false;
	};
} // namespace xrlib
