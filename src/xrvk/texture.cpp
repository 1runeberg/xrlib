/* 
 * Copyright 2024-26 Rune Berg
 * https://github.com/1runeberg | http://runeberg.io | https://runeberg.social | https://www.youtube.com/@1RuneBerg
 * Licensed under Apache 2.0: https://www.apache.org/licenses/LICENSE-2.0
 * SPDX-License-Identifier: Apache-2.0
 * 
 * This work is the next iteration of OpenXRProvider (v1, v2)
 * OpenXRProvider (v1): Released 2021 -  https://github.com/1runeberg/OpenXRProvider
 * OpenXRProvider (v2): Released 2022 - https://github.com/1runeberg/OpenXRProvider_v2/
 * v1 & v2 licensed under MIT: https://opensource.org/license/mit
*/


#include <xrvk/texture.hpp>

namespace xrlib
{
	CTextureManager::CTextureManager( CSession *pSession, VkCommandPool pool )
		: m_pSession( pSession )
		, m_pool( pool )
	{
		// Create default linear sampler
		vkutils::CreateSampler( 
			m_defaultSampler, 
			m_pSession->GetVulkan()->GetVkLogicalDevice(),
			VK_FILTER_LINEAR, 
			VK_FILTER_LINEAR, 
			VK_SAMPLER_MIPMAP_MODE_LINEAR, 
			VK_SAMPLER_ADDRESS_MODE_REPEAT );
	}

	CTextureManager::~CTextureManager() 
	{ 
		Cleanup(); 
	}

	const STexture &CTextureManager::GetDefaultTexture()
	{
		if ( !m_defaultTexture.image )
			VK_CHECK_RESULT( CreateDefaultTexture( m_defaultTexture ) );
		return m_defaultTexture;
	}

	VkResult CTextureManager::CreateDefaultTexture( STexture &outTexture ) 
	{
		// Initialize with 1x1 white pixel
		uint32_t whitePixel = 0xFFFFFFFF;
		return CreateTextureFromData( outTexture, VK_FORMAT_R8G8B8A8_UNORM, &whitePixel, 1, 1 );
	}

	VkResult CTextureManager::CreateTextureFromData( 
		STexture &outTexture, 
		VkFormat format, 
		void *data, 
		uint32_t width, 
		uint32_t height )
	{
		outTexture.width = width;
		outTexture.height = height;
		outTexture.format = format;

		// Calculate data size
		VkDeviceSize imageSize = width * height * BYTES_PER_PIXEL; 

		// Create staging buffer using CDeviceBuffer
		CDeviceBuffer stagingBuffer( m_pSession );
		VK_CHECK_RESULT( stagingBuffer.Init( VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, imageSize, data, true ) );

		// Create image
		VK_CHECK_RESULT( vkutils::CreateImage( 
			outTexture.image, 
			outTexture.memory, 
			GetDevice(), 
			GetPhysicalDevice(),
			width, 
			height, 
			format, 
			VK_IMAGE_TILING_OPTIMAL, 
			VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, 
			VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT ) );

		// Copy data to image
		vkutils::TransitionImageLayout( 
			GetDevice(), 
			m_pool, 
			GetGraphicsQueue(),
			outTexture.image, 
			format, 
			VK_IMAGE_LAYOUT_UNDEFINED, 
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL );

		vkutils::CopyBufferToImage( 
			GetDevice(), 
			m_pool, 
			GetGraphicsQueue(),
			stagingBuffer.GetVkBuffer(), 
			outTexture.image, 
			width, 
			height );

		vkutils::TransitionImageLayout( 
			GetDevice(), 
			m_pool,
			GetGraphicsQueue(),
			outTexture.image, 
			format,
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL );

		// Create image view
		VK_CHECK_RESULT( vkutils::CreateImageView( outTexture.view, GetDevice(), outTexture.image, format, VK_IMAGE_ASPECT_COLOR_BIT ) );

		// Use default sampler if none specified
		if ( outTexture.sampler == VK_NULL_HANDLE )
		{
			outTexture.sampler = m_defaultSampler;
		}

		return VK_SUCCESS;
	}

	VkResult CTextureManager::CreateCubeTextureFromData( STexture &outTexture, VkFormat format, const void *data, uint32_t size )
	{
		if ( !data || !size )
			return VK_ERROR_INITIALIZATION_FAILED;

		outTexture.width = outTexture.height = size;
		outTexture.format = format;

		VkImageCreateInfo image { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
		image.flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
		image.imageType = VK_IMAGE_TYPE_2D;
		image.format = format;
		image.extent = { size, size, 1 };
		image.mipLevels = 1;
		image.arrayLayers = 6;
		image.samples = VK_SAMPLE_COUNT_1_BIT;
		image.tiling = VK_IMAGE_TILING_OPTIMAL;
		image.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
		VK_CHECK_RETURN( vkCreateImage( GetDevice(), &image, nullptr, &outTexture.image ) );

		VkMemoryRequirements requirements;
		vkGetImageMemoryRequirements( GetDevice(), outTexture.image, &requirements );

		VkMemoryAllocateInfo allocation { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
		allocation.allocationSize = requirements.size;
		allocation.memoryTypeIndex = vkutils::FindMemoryType( GetPhysicalDevice(), requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT );
		VK_CHECK_RETURN( vkAllocateMemory( GetDevice(), &allocation, nullptr, &outTexture.memory ) );
		VK_CHECK_RETURN( vkBindImageMemory( GetDevice(), outTexture.image, outTexture.memory, 0 ) );

		// Faces are tightly packed layers of one mip
		const vkutils::SImageMip mip { 0, VkDeviceSize( size ) * size * 6 * BYTES_PER_PIXEL };
		const vkutils::SImageUpload upload { outTexture.image, { static_cast< const uint8_t * >( data ), size_t( mip.size ) }, size, size, format, { &mip, 1 }, 6 };
		VK_CHECK_RETURN( vkutils::UploadTextureDataToImages( GetDevice(), GetPhysicalDevice(), m_pool, GetGraphicsQueue(), { &upload, 1 } ) );

		VkImageViewCreateInfo view { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
		view.image = outTexture.image;
		view.viewType = VK_IMAGE_VIEW_TYPE_CUBE;
		view.format = format;
		view.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 6 };
		VK_CHECK_RETURN( vkCreateImageView( GetDevice(), &view, nullptr, &outTexture.view ) );

		if ( outTexture.sampler == VK_NULL_HANDLE )
			outTexture.sampler = m_defaultSampler;

		return VK_SUCCESS;
	}

	VkResult CTextureManager::CreateVolumeTextureFromData( STexture &outTexture, VkFormat format, const void *data, uint32_t size )
	{
		const vkutils::SFormatBlock block = vkutils::GetFormatBlock( format );

		if ( !data || !size || !block.bytes || block.width != 1 || block.height != 1 )
			return VK_ERROR_INITIALIZATION_FAILED;

		VkFormatProperties properties;
		vkGetPhysicalDeviceFormatProperties( GetPhysicalDevice(), format, &properties );
		const VkFormatFeatureFlags required = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;

		if ( ( properties.optimalTilingFeatures & required ) != required )
			return VK_ERROR_FORMAT_NOT_SUPPORTED;

		outTexture.width = outTexture.height = size;
		outTexture.format = format;

		VkImageCreateInfo image { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
		image.imageType = VK_IMAGE_TYPE_3D;
		image.format = format;
		image.extent = { size, size, size };
		image.mipLevels = 1;
		image.arrayLayers = 1;
		image.samples = VK_SAMPLE_COUNT_1_BIT;
		image.tiling = VK_IMAGE_TILING_OPTIMAL;
		image.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
		VK_CHECK_RETURN( vkCreateImage( GetDevice(), &image, nullptr, &outTexture.image ) );

		VkMemoryRequirements requirements;
		vkGetImageMemoryRequirements( GetDevice(), outTexture.image, &requirements );

		VkMemoryAllocateInfo allocation { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
		allocation.allocationSize = requirements.size;
		allocation.memoryTypeIndex = vkutils::FindMemoryType( GetPhysicalDevice(), requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT );
		VK_CHECK_RETURN( vkAllocateMemory( GetDevice(), &allocation, nullptr, &outTexture.memory ) );
		VK_CHECK_RETURN( vkBindImageMemory( GetDevice(), outTexture.image, outTexture.memory, 0 ) );

		const vkutils::SImageMip mip { 0, static_cast< VkDeviceSize >( size ) * size * size * block.bytes };
		vkutils::SImageUpload upload { outTexture.image, { static_cast< const uint8_t * >( data ), static_cast< size_t >( mip.size ) }, size, size, format, { &mip, 1 } };
		upload.depth = size;
		VK_CHECK_RETURN( vkutils::UploadTextureDataToImages( GetDevice(), GetPhysicalDevice(), m_pool, GetGraphicsQueue(), { &upload, 1 } ) );

		VkImageViewCreateInfo view { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
		view.image = outTexture.image;
		view.viewType = VK_IMAGE_VIEW_TYPE_3D;
		view.format = format;
		view.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
		VK_CHECK_RETURN( vkCreateImageView( GetDevice(), &view, nullptr, &outTexture.view ) );

		// Clamp the sampler at the edges (the default repeats)
		STextureSamplerConfig config;
		config.addressModeU = config.addressModeV = config.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		config.anisotropyEnable = false;
		config.maxLod = 0;
		return CreateSampler( outTexture.sampler, GetDevice(), config );
	}

	VkResult CTextureManager::CreateSampler(VkSampler &outSampler, VkDevice device, const STextureSamplerConfig &config ) 
	{ 
		VkSamplerCreateInfo samplerInfo {};
		samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
		samplerInfo.magFilter = config.magFilter;
		samplerInfo.minFilter = config.minFilter;

		if ( config.minFilter == VK_FILTER_LINEAR )
			samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
		else if ( config.minFilter == VK_FILTER_NEAREST )
			samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
		else
			samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;

		samplerInfo.addressModeU = config.addressModeU;
		samplerInfo.addressModeV = config.addressModeV;
		samplerInfo.addressModeW = config.addressModeW;
		samplerInfo.anisotropyEnable = config.anisotropyEnable ? VK_TRUE : VK_FALSE;
		samplerInfo.maxAnisotropy = config.maxAnisotropy;
		samplerInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
		samplerInfo.unnormalizedCoordinates = VK_FALSE;
		samplerInfo.compareEnable = VK_FALSE;
		samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
		samplerInfo.mipLodBias = 0.0f;
		samplerInfo.minLod = config.minLod;
		samplerInfo.maxLod = config.maxLod;

		return vkCreateSampler( device, &samplerInfo, nullptr, &outSampler );
	}

	void CTextureManager::DestroyTexture( STexture &texture )
	{
		if ( texture.shared )
		{
			texture.image = VK_NULL_HANDLE;
			texture.memory = VK_NULL_HANDLE;
			texture.view = VK_NULL_HANDLE;
			texture.srgbView = VK_NULL_HANDLE;
			texture.sampler = VK_NULL_HANDLE;
			return;
		}

		if ( texture.srgbView != VK_NULL_HANDLE )
			vkDestroyImageView( GetDevice(), texture.srgbView, nullptr );
		if ( texture.view != VK_NULL_HANDLE )
			vkDestroyImageView( GetDevice(), texture.view, nullptr );
		if ( texture.image != VK_NULL_HANDLE )
			vkDestroyImage( GetDevice(), texture.image, nullptr );
		if ( texture.memory != VK_NULL_HANDLE )
			vkFreeMemory( GetDevice(), texture.memory, nullptr );
		if ( texture.sampler != VK_NULL_HANDLE && texture.sampler != m_defaultSampler )
			vkDestroySampler( GetDevice(), texture.sampler, nullptr );

		texture = {}; // Reset to default values
	}

	void CTextureManager::Cleanup()
	{
		DestroyTexture( m_defaultTexture );
		if ( m_defaultSampler != VK_NULL_HANDLE )
		{
			vkDestroySampler( GetDevice(), m_defaultSampler, nullptr );
			m_defaultSampler = VK_NULL_HANDLE;
		}
	}

} // namespace xrlib
