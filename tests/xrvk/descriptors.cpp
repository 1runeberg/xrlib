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
#include <xrvk/descriptors.hpp>

namespace xrlib
{
	TEST_CASE( "Descriptor arrays keep their binding number and shader stages", "[xrvk][descriptors]" )
	{
		constexpr VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
		const std::vector< std::pair< SDescriptorBinding, VkDescriptorType > > vecBindings {
			{ CDescriptorManager::CreateUniformBinding( 7, stages, 3 ), VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER },
			{ CDescriptorManager::CreateStorageBinding( 7, stages, 3 ), VK_DESCRIPTOR_TYPE_STORAGE_BUFFER },
			{ CDescriptorManager::CreateStorageImageBinding( 7, stages, 3 ), VK_DESCRIPTOR_TYPE_STORAGE_IMAGE },
			{ CDescriptorManager::CreateSamplerBinding( 7, stages, 3 ), VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER },
		};

		for ( const auto &[ binding, type ] : vecBindings )
		{
			CAPTURE( type );
			CHECK( binding.type == type );
			CHECK( binding.binding == 7 );
			CHECK( binding.count == 3 );
			CHECK( binding.stageFlags == stages );
			CHECK( binding.immutableSamplers.empty() );
		}
	}
} // namespace xrlib
