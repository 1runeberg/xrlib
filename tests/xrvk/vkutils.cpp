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
#include <xrvk/vkutils.hpp>

namespace vkutils
{
	TEST_CASE( "Uncompressed formats use one texel per block", "[xrvk][vkutils][textures]" )
	{
		const std::vector< std::pair< VkFormat, uint32_t > > vecFormats {
			{ VK_FORMAT_R8_UNORM, 1 },
			{ VK_FORMAT_R8G8_UNORM, 2 },
			{ VK_FORMAT_R8G8B8_UNORM, 3 },
			{ VK_FORMAT_R8G8B8A8_UNORM, 4 },
			{ VK_FORMAT_E5B9G9R9_UFLOAT_PACK32, 4 },
			{ VK_FORMAT_R16G16B16_UNORM, 6 },
			{ VK_FORMAT_R16G16B16A16_SFLOAT, 8 },
		};

		for ( const auto &[ format, unBytes ] : vecFormats )
		{
			CAPTURE( format );
			const auto [ width, height, bytes ] = GetFormatBlock( format );
			CHECK( width == 1 );
			CHECK( height == 1 );
			CHECK( bytes == unBytes );
		}

		CHECK( GetFormatBlock( VK_FORMAT_UNDEFINED ).bytes == 0 );
		CHECK( GetSrgbFormat( VK_FORMAT_R16G16B16A16_SFLOAT ) == VK_FORMAT_UNDEFINED );
	}

	TEST_CASE( "An sRGB view keeps the texture's upload block layout", "[xrvk][vkutils][textures]" )
	{
		struct SView
		{
			VkFormat format;
			VkFormat srgb;
			uint32_t edge;
			uint32_t bytes;
		};

		const std::vector< SView > vecViews {
			{ .format = VK_FORMAT_R8G8B8A8_UNORM, .srgb = VK_FORMAT_R8G8B8A8_SRGB, .edge = 1, .bytes = 4 },
			{ .format = VK_FORMAT_ASTC_4x4_UNORM_BLOCK, .srgb = VK_FORMAT_ASTC_4x4_SRGB_BLOCK, .edge = 4, .bytes = 16 },
			{ .format = VK_FORMAT_ASTC_6x6_UNORM_BLOCK, .srgb = VK_FORMAT_ASTC_6x6_SRGB_BLOCK, .edge = 6, .bytes = 16 },
		};

		for ( const auto &[ format, srgb, edge, bytes ] : vecViews )
		{
			CAPTURE( format );
			CHECK( GetSrgbFormat( format ) == srgb );

			for ( auto view : { format, srgb } )
			{
				const auto block = GetFormatBlock( view );
				CHECK( block.width == edge );
				CHECK( block.height == edge );
				CHECK( block.bytes == bytes );
			}
		}
	}

	TEST_CASE( "An unprepared image upload can't be submitted or reported complete", "[xrvk][vkutils][textures]" )
	{
		CImageUpload upload;
		CHECK( upload.Prepare( VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, {} ) == VK_ERROR_INITIALIZATION_FAILED );
		CHECK( upload.Submit( VK_NULL_HANDLE ) == VK_ERROR_INITIALIZATION_FAILED );
		CHECK( upload.Poll() == VK_NOT_READY );
		CHECK( upload.Wait() == VK_NOT_READY );
	}
} // namespace vkutils
