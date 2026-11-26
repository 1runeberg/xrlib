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


#ifdef XR_USE_PLATFORM_ANDROID
	#include <fastgltf/core.hpp>
#endif

#if defined( _WIN32 ) && defined( RENDERDOC_ENABLE )
	#define RENDERDOC_FRAME_SAMPLES 5
	#include <xrvk/renderdoc_api.h>
	#include <Windows.h>

	RENDERDOC_API_1_1_2 *rdoc_api = NULL;
#endif

#include <xrvk/render.hpp>

#include <algorithm>
#include <cmath>

namespace xrlib
{
	SShader::~SShader() 
	{
		if ( m_vkLogicalDevice != VK_NULL_HANDLE && m_vkShaderModule != VK_NULL_HANDLE )
			vkDestroyShaderModule( m_vkLogicalDevice, m_vkShaderModule, nullptr );
	}

	#ifdef XR_USE_PLATFORM_ANDROID
		VkPipelineShaderStageCreateInfo SShader::Init(
			AAssetManager *assetManager,
			VkDevice vkLogicalDevice, 
			VkShaderStageFlagBits shaderStage,
			VkShaderModuleCreateFlags createFlags,
			void *pNext )
	#else
	VkPipelineShaderStageCreateInfo SShader::Init( 
		VkDevice vkLogicalDevice, 
		VkShaderStageFlagBits shaderStage, 
		VkShaderModuleCreateFlags createFlags, 
		void *pNext ) 
	#endif
	{ 
		assert( vkLogicalDevice != VK_NULL_HANDLE );
		assert( shaderStage != 0 );

        m_vkLogicalDevice = vkLogicalDevice;

		// Read shader from disk
		#ifdef XR_USE_PLATFORM_ANDROID	
			auto spirvShaderCode = ReadBinaryFile( assetManager, m_sFilename );
		#else
			auto spirvShaderCode = ReadBinaryFile( m_sFilename );
		#endif

		// Create shader module
		VkShaderModuleCreateInfo shaderModuleCI { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
		shaderModuleCI.pNext = pNext;
		shaderModuleCI.flags = createFlags;
		shaderModuleCI.codeSize = spirvShaderCode.size();
		shaderModuleCI.pCode = reinterpret_cast< const uint32_t * >( spirvShaderCode.data() );

		if ( vkCreateShaderModule( vkLogicalDevice, &shaderModuleCI, nullptr, &m_vkShaderModule ) != VK_SUCCESS )
			throw std::runtime_error( "failed to create shader module!" );

		// Assemble shader stage
		VkPipelineShaderStageCreateInfo shaderStageCI { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO };
		shaderStageCI.pNext = nullptr;
		shaderStageCI.flags = 0;
		shaderStageCI.stage = shaderStage;
		shaderStageCI.module = m_vkShaderModule;
		shaderStageCI.pName = m_sEntrypoint.c_str();

		return shaderStageCI; 
	}

	SShaderSet::SShaderSet( 
		std::string sVertexShaderFilename, 
		std::string sFragmentShaderFilename, 
		std::string sVertexShaderEntrypoint, 
		std::string sFragmentShaderEntrypoint ) 
	{
		assert( !sVertexShaderFilename.empty() );
		assert( !sFragmentShaderFilename.empty() );
		assert( !sVertexShaderEntrypoint.empty() );
		assert( !sFragmentShaderEntrypoint.empty() );

		vertexShader = new SShader( sVertexShaderFilename, sVertexShaderEntrypoint );
		fragmentShader = new SShader( sFragmentShaderFilename, sFragmentShaderEntrypoint );
	}

	SShaderSet::~SShaderSet() 
	{
		if ( vertexShader )
			delete vertexShader;

		if ( fragmentShader )
			delete fragmentShader;
	}

	#ifdef XR_USE_PLATFORM_ANDROID

	void SShaderSet::Init(
		AAssetManager *assetManager,
		VkDevice vkLogicalDevice,
		VkShaderStageFlagBits vertexShaderStage,
		VkShaderStageFlagBits fragmentShaderStage,
		VkShaderModuleCreateFlags vertexShaderCreateFlags,
		VkShaderModuleCreateFlags fragmentShaderCreateFlags,
		void *pVertexNext,
		void *pFragmentNext )
	{
		stages.clear();

		stages.push_back( vertexShader->Init( assetManager, vkLogicalDevice, vertexShaderStage, vertexShaderCreateFlags, pVertexNext ) );
		stages.push_back( fragmentShader->Init( assetManager, vkLogicalDevice, fragmentShaderStage, fragmentShaderCreateFlags, pFragmentNext ) );
	}

	#else

	void SShaderSet::Init(
		VkDevice vkLogicalDevice,
		VkShaderStageFlagBits vertexShaderStage,
		VkShaderStageFlagBits fragmentShaderStage,
		VkShaderModuleCreateFlags vertexShaderCreateFlags,
		VkShaderModuleCreateFlags fragmentShaderCreateFlags,
		void *pVertexNext,
		void *pFragmentNext )
	{ 
		#if defined( _WIN32 ) && defined( RENDERDOC_ENABLE )
			if ( HMODULE mod = GetModuleHandleA( "renderdoc.dll" ) )
			{
				pRENDERDOC_GetAPI RENDERDOC_GetAPI = (pRENDERDOC_GetAPI) GetProcAddress( mod, "RENDERDOC_GetAPI" );
				int ret = RENDERDOC_GetAPI( eRENDERDOC_API_Version_1_1_2, (void **) &rdoc_api );
				assert( ret == 1 );
			}
		#endif

		stages.clear();

		stages.push_back( vertexShader->Init( vkLogicalDevice, vertexShaderStage, vertexShaderCreateFlags, pVertexNext ) );
		stages.push_back( fragmentShader->Init( vkLogicalDevice, fragmentShaderStage, fragmentShaderCreateFlags, pFragmentNext ) );
	}

	#endif

	CStereoRender::CStereoRender( CSession *pSession, VkFormat vkColorFormat, VkFormat vkDepthFormat )
		: m_pSession( pSession), 
		  m_vkColorFormat( vkColorFormat ),
		  m_vkDepthFormat( vkDepthFormat ) 
	{
		// Validate session
		assert( pSession );
		assert( pSession->GetXrSession() != XR_NULL_HANDLE );

		// Set asset manager for fastgltf (android only)
		#ifdef XR_USE_PLATFORM_ANDROID
			fastgltf::setAndroidAssetManager( pSession->GetAppInstance()->GetAssetManager() );
		#endif

		// Validate session's current view configuration
		assert( pSession->xrViewConfigurationType == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO );

		// Validate texture formats
		std::vector< int64_t > supportedFormats;
		if ( pSession->GetSupportedTextureFormats( supportedFormats ) != XR_SUCCESS )
			throw std::runtime_error( "Failed to enumerate swapchain formats" );

		bool bFoundColor = false;
		bool bFoundDepth = false;

		for ( auto &supportedFormat : supportedFormats )
		{
			if ( bFoundColor && bFoundDepth )
				break;

			if ( !bFoundColor && ( (VkFormat) supportedFormat == vkColorFormat ) )
				bFoundColor = true;

			if ( !bFoundDepth && ( (VkFormat) supportedFormat == vkDepthFormat ) )
				bFoundDepth = true;
		}

		if ( !bFoundColor || !bFoundDepth )
			throw std::runtime_error( "Unsupported swapchain format" );
		assert( !pSession->GetVulkan()->IsDepthFormat( vkColorFormat ) );
		assert( pSession->GetVulkan()->IsDepthFormat( vkDepthFormat ) );
	};

	CStereoRender::~CStereoRender()
	{

		// Stop workers before releasing the render pass and device
		m_pPipelineWorkers.reset();

		auto device = GetLogicalDevice();
		if ( device != VK_NULL_HANDLE )
		{
			vkDeviceWaitIdle( device );
			for ( auto &target : m_vecMultiviewRenderTargets )
			{
				for ( auto framebuffer : target.framebuffers )
					vkDestroyFramebuffer( device, framebuffer, nullptr );
				if ( target.vkColorImageDescriptor.imageView )
					vkDestroyImageView( device, target.vkColorImageDescriptor.imageView, nullptr );
				for ( auto view : target.depthViews )
					vkDestroyImageView( device, view, nullptr );
				if ( target.vkMSAAColorView )
					vkDestroyImageView( device, target.vkMSAAColorView, nullptr );
				if ( target.vkDensityMapView )
					vkDestroyImageView( device, target.vkDensityMapView, nullptr );
				if ( target.vkMSAADepthView )
					vkDestroyImageView( device, target.vkMSAADepthView, nullptr );
				if ( target.vkMSAAColorTexture )
					vkDestroyImage( device, target.vkMSAAColorTexture, nullptr );
				if ( target.vkMSAADepthTexture )
					vkDestroyImage( device, target.vkMSAADepthTexture, nullptr );
				if ( target.vkMSAAColorMemory )
					vkFreeMemory( device, target.vkMSAAColorMemory, nullptr );
				if ( target.vkMSAADepthMemory )
					vkFreeMemory( device, target.vkMSAADepthMemory, nullptr );
				if ( target.vkColorImageDescriptor.sampler )
					vkDestroySampler( device, target.vkColorImageDescriptor.sampler, nullptr );
			}

			DestroyFramesInFlight();
			for ( auto pass : vecRenderPasses )
				if ( pass )
					vkDestroyRenderPass( device, pass, nullptr );
			if ( m_vkTransferCommandPool )
				vkDestroyCommandPool( device, m_vkTransferCommandPool, nullptr );
			if ( m_vkRenderCommandPool )
				vkDestroyCommandPool( device, m_vkRenderCommandPool, nullptr );
		}
		if ( m_xrColorSwapchain )
			xrDestroySwapchain( m_xrColorSwapchain );
		if ( m_xrDepthSwapchain )
			xrDestroySwapchain( m_xrDepthSwapchain );
	}

	XrResult CStereoRender::Init( uint32_t unTextureFaceCount, uint32_t unTextureMipCount ) 
	{ 
		// Check if openxr session is valid
		if ( m_pSession->GetXrSession() == XR_NULL_HANDLE )
			return XR_ERROR_CALL_ORDER_INVALID;

		// Runtime colour images require fragment density maps with non-subsampled attachments
		if ( m_bFoveationRequested )
		{
			CInstance *pInstance = GetAppInstance();
			CVulkan *pVulkan = m_pSession->GetVulkan();

			m_bFoveated = pInstance->IsExtensionEnabled( XR_FB_FOVEATION_EXTENSION_NAME ) && pInstance->IsExtensionEnabled( XR_FB_FOVEATION_VULKAN_EXTENSION_NAME ) && pInstance->IsExtensionEnabled( XR_FB_SWAPCHAIN_UPDATE_STATE_EXTENSION_NAME ) &&
						  pVulkan->bFragmentDensityMap && pVulkan->bFragmentDensityMapNonSubsampled;

			if ( !m_bFoveated )
				LogWarning( XRLIB_NAME, "Foveation was requested but isn't supported, rendering at full resolution" );
		}

		m_fnRecommendedResolution = nullptr;

		if ( bDynamicResolution && GetAppInstance()->IsExtensionEnabled( XR_META_RECOMMENDED_LAYER_RESOLUTION_EXTENSION_NAME ) )
		{
			PFN_xrVoidFunction fn = nullptr;

			if ( XR_SUCCEEDED( xrGetInstanceProcAddr( GetAppInstance()->GetXrInstance(), "xrGetRecommendedLayerResolutionMETA", &fn ) ) )
				m_fnRecommendedResolution = reinterpret_cast< PFN_xrGetRecommendedLayerResolutionMETA >( fn );
		}

		if ( bDynamicResolution && !m_fnRecommendedResolution )
			LogWarning( XRLIB_NAME, "Dynamic resolution was asked for but the runtime doesn't recommend layer resolutions, rendering at the swapchain's size" );

		// Create swapchains
		XR_RETURN_ON_ERROR( CreateSwapchains( unTextureFaceCount, unTextureMipCount ) );
		XR_RETURN_ON_ERROR( CreateSwapchainImages( m_vecSwapchainColorImages, m_xrColorSwapchain ) );

		if ( m_xrDepthSwapchain )
			XR_RETURN_ON_ERROR( CreateSwapchainImages( m_vecSwapchainDepthImages, m_xrDepthSwapchain ) );

		// Create command pools
		VkCommandPoolCreateInfo commandPoolCI { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
		commandPoolCI.queueFamilyIndex = GetAppSession()->GetVulkan()->GetVkQueueIndex_GraphicsFamily();
		commandPoolCI.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
		VkResult result = vkCreateCommandPool( GetLogicalDevice(), &commandPoolCI, nullptr, &m_vkRenderCommandPool );
		if ( result != VK_SUCCESS )
			return XR_ERROR_RUNTIME_FAILURE;

		commandPoolCI.queueFamilyIndex = GetAppSession()->GetVulkan()->GetVkQueueIndex_GraphicsFamily();
		commandPoolCI.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
		result = vkCreateCommandPool( GetLogicalDevice(), &commandPoolCI, nullptr, &m_vkTransferCommandPool );
		if ( result != VK_SUCCESS )
			return XR_ERROR_RUNTIME_FAILURE;

		return XR_SUCCESS;
	}

	XrResult CStereoRender::CreateSwapchains( uint32_t unFaceCount, uint32_t unMipCount ) 
	{ 
		assert( m_pSession->GetVulkan()->GetVkPhysicalDevice() != VK_NULL_HANDLE );

		// Update eye view configurations
		uint32_t unEyeConfigNum = 0;
		m_vecEyeConfigs.clear();

		// Get number of configuration views for this session
		XR_RETURN_ON_ERROR( xrEnumerateViewConfigurationViews( 
			GetAppInstance()->GetXrInstance(), 
			GetAppInstance()->GetXrSystemId(), 
			XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 
			unEyeConfigNum, 
			&unEyeConfigNum, 
			nullptr ) );

		if ( unEyeConfigNum != k_EyeCount )
			return XR_ERROR_VALIDATION_FAILURE;

		// Update eye view configurations
		m_vecEyeConfigs.resize( unEyeConfigNum, { XR_TYPE_VIEW_CONFIGURATION_VIEW } );
		XR_RETURN_ON_ERROR( xrEnumerateViewConfigurationViews( 
			GetAppInstance()->GetXrInstance(), 
			GetAppInstance()->GetXrSystemId(), 
			XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 
			unEyeConfigNum, 
			&unEyeConfigNum, 
			m_vecEyeConfigs.data() ) );


		// Create eye views that will contain up to date fov, pose, etc
		m_vecEyeViews.resize( unEyeConfigNum, { XR_TYPE_VIEW } );

		// Validate image array support
		VkPhysicalDeviceProperties vkPhysicalDeviceProps;
		vkGetPhysicalDeviceProperties( m_pSession->GetVulkan()->GetVkPhysicalDevice(), &vkPhysicalDeviceProps );
			
		if ( vkPhysicalDeviceProps.limits.maxImageArrayLayers < k_EyeCount )
		{
			LogError( "", "Device does not support image arrays." );
			return XR_ERROR_VALIDATION_FAILURE;
		}

		VkImageFormatProperties colorProperties {}, depthProperties {};
		auto samplesFor = [ & ]( VkFormat format, VkImageUsageFlags usage, VkImageFormatProperties &properties )
		{ return vkGetPhysicalDeviceImageFormatProperties( GetPhysicalDevice(), format, VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT | usage, 0, &properties ); };

		if ( samplesFor( m_vkColorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, colorProperties ) != VK_SUCCESS || samplesFor( m_vkDepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, depthProperties ) != VK_SUCCESS )
			return XR_ERROR_SWAPCHAIN_FORMAT_UNSUPPORTED;

		auto supported = vkPhysicalDeviceProps.limits.framebufferColorSampleCounts & vkPhysicalDeviceProps.limits.framebufferDepthSampleCounts & colorProperties.sampleCounts & depthProperties.sampleCounts;
		if ( m_pSession->GetVulkan()->IsStencilFormat( m_vkDepthFormat ) )
			supported &= vkPhysicalDeviceProps.limits.framebufferStencilSampleCounts;

		// The multiview pass resolves multisampled attachments into single-sample swapchain images
		if ( vkSampleCount == VK_SAMPLE_COUNT_1_BIT || !( supported & ~VK_SAMPLE_COUNT_1_BIT ) )
			return XR_ERROR_FEATURE_UNSUPPORTED;

		if ( !( supported & vkSampleCount ) )
		{
			const auto requested = vkSampleCount;
			for ( auto count : { VK_SAMPLE_COUNT_2_BIT, VK_SAMPLE_COUNT_4_BIT, VK_SAMPLE_COUNT_8_BIT, VK_SAMPLE_COUNT_16_BIT, VK_SAMPLE_COUNT_32_BIT, VK_SAMPLE_COUNT_64_BIT } )
				if ( supported & count )
				{
					vkSampleCount = count;
					break;
				}

			LogWarning( XRLIB_NAME, "Requested %u MSAA samples, using %u", static_cast< unsigned >( requested ), static_cast< unsigned >( vkSampleCount ) );
		}

		// Create color swapchain
		XrSwapchainCreateInfo xrSwapchainCreateInfo { XR_TYPE_SWAPCHAIN_CREATE_INFO };
		xrSwapchainCreateInfo.format = m_vkColorFormat;
		xrSwapchainCreateInfo.usageFlags = XR_SWAPCHAIN_USAGE_SAMPLED_BIT | XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;
		xrSwapchainCreateInfo.arraySize = k_EyeCount;
		const auto ScaledExtent = [ this ]( uint32_t unRecommended, uint32_t unMax ) { return std::clamp( (uint32_t) std::lround( unRecommended * fResolutionScale ), 1u, unMax ); };

		xrSwapchainCreateInfo.width = m_unTextureWidth = ScaledExtent( m_vecEyeConfigs[ 0 ].recommendedImageRectWidth, m_vecEyeConfigs[ 0 ].maxImageRectWidth );
		xrSwapchainCreateInfo.height = m_unTextureHeight = ScaledExtent( m_vecEyeConfigs[ 0 ].recommendedImageRectHeight, m_vecEyeConfigs[ 0 ].maxImageRectHeight );
		xrSwapchainCreateInfo.mipCount = unMipCount;
		xrSwapchainCreateInfo.faceCount = unFaceCount;
		xrSwapchainCreateInfo.sampleCount = 1;

		XrSwapchainCreateInfoFoveationFB xrFoveationCI { XR_TYPE_SWAPCHAIN_CREATE_INFO_FOVEATION_FB };
		xrFoveationCI.flags = XR_SWAPCHAIN_CREATE_FOVEATION_FRAGMENT_DENSITY_MAP_BIT_FB;

		if ( m_bFoveated )
			xrSwapchainCreateInfo.next = &xrFoveationCI;

		XR_RETURN_ON_ERROR( xrCreateSwapchain( m_pSession->GetXrSession(), &xrSwapchainCreateInfo, &m_xrColorSwapchain ) );

		if ( !bSubmitDepth )
			return XR_SUCCESS;

		xrSwapchainCreateInfo.next = nullptr;
		xrSwapchainCreateInfo.format = m_vkDepthFormat;
		xrSwapchainCreateInfo.usageFlags = XR_SWAPCHAIN_USAGE_SAMPLED_BIT | XR_SWAPCHAIN_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;

		XR_RETURN_ON_ERROR( xrCreateSwapchain( m_pSession->GetXrSession(), &xrSwapchainCreateInfo, &m_xrDepthSwapchain ) );

		return XR_SUCCESS;
	}

	XrResult CStereoRender::CreateSwapchainImages( std::vector< XrSwapchainImageVulkan2KHR > &outSwapchainImages, XrSwapchain xrSwapchain ) 
	{ 
		// Validate swpachain
		if ( xrSwapchain == XR_NULL_HANDLE )
			return XR_ERROR_CALL_ORDER_INVALID;

		// Determine number of swapchain images generated by the runtime
		uint32_t unNumOfSwapchainImages = 0;
		XR_RETURN_ON_ERROR( xrEnumerateSwapchainImages( xrSwapchain, unNumOfSwapchainImages, &unNumOfSwapchainImages, nullptr ) );

		// Create swapchain images
		outSwapchainImages.clear();
		outSwapchainImages.resize( unNumOfSwapchainImages, { XR_TYPE_SWAPCHAIN_IMAGE_VULKAN2_KHR } );

		if ( m_bFoveated && xrSwapchain == m_xrColorSwapchain )
		{
			m_vecSwapchainDensityMaps.clear();
			m_vecSwapchainDensityMaps.resize( unNumOfSwapchainImages, { XR_TYPE_SWAPCHAIN_IMAGE_FOVEATION_VULKAN_FB } );

			for ( uint32_t i = 0; i < unNumOfSwapchainImages; i++ )
				outSwapchainImages[ i ].next = &m_vecSwapchainDensityMaps[ i ];
		}

		XR_RETURN_ON_ERROR ( xrEnumerateSwapchainImages(
			xrSwapchain,
			unNumOfSwapchainImages,
			&unNumOfSwapchainImages, 
			reinterpret_cast< XrSwapchainImageBaseHeader * >( outSwapchainImages.data() ) ) );

		// Fall back to unfoveated rendering if any image lacks a density map
		if ( m_bFoveated && xrSwapchain == m_xrColorSwapchain )
		{
			for ( uint32_t i = 0; i < unNumOfSwapchainImages; i++ )
			{
				const auto &densityMap = m_vecSwapchainDensityMaps[ i ];
				outSwapchainImages[ i ].next = nullptr;
				LogInfo( XRLIB_NAME, "Swapchain image %i density map %p (%ix%i)", i, (void *) densityMap.image, densityMap.width, densityMap.height );

				if ( densityMap.image == VK_NULL_HANDLE )
					m_bFoveated = false;
			}

			if ( !m_bFoveated )
				LogWarning( XRLIB_NAME, "The runtime didn't return fragment density maps for the swapchain, rendering at full resolution" );
		}

		// Log swapchain creation 
		if ( CheckLogLevelVerbose( GetMinLogLevel() ) )
			LogVerbose( "", "Swapchain created with %i images.", unNumOfSwapchainImages );

		return XR_SUCCESS;
	}

	XrResult CStereoRender::CreateRenderPass( VkRenderPass &outRenderPass, bool bUseVisMask ) 
	{ 
		// Setup render pass artifacts - render targets
		XR_RETURN_ON_ERROR( InitRendering_Multiview() );

		// Create render pass
		XR_RETURN_ON_ERROR( CreateRenderPass_Multiview( bUseVisMask ) );
		outRenderPass = vecRenderPasses.back();

		// Create frame buffers for this render pass
		XR_RETURN_ON_ERROR( CreateFramebuffers_Multiview( outRenderPass ) );

		return XR_SUCCESS;
	}

	XrResult CStereoRender::InitRendering_Multiview() 
	{ 
		XR_RETURN_ON_ERROR( CreateRenderTargets_Multiview() );

		VkSamplerCreateInfo samplerCI = GenerateImageSamplerCI();
		XR_RETURN_ON_ERROR( CreateRenderTargetSamplers( samplerCI ) ); 

		return XR_SUCCESS; 
	}

	XrResult CStereoRender::CreateRenderTargets_Multiview( 
		VkImageViewCreateFlags colorCreateFlags, 
		VkImageViewCreateFlags depthCreateFlags, 
		void *pColorNext,
		void *pDepthNext,
		VkAllocationCallbacks *pCallbacks ) 
	{ 
		// Call order validation
		if ( m_vecSwapchainColorImages.empty() || ( bSubmitDepth && m_vecSwapchainDepthImages.empty() ) )
			return XR_ERROR_CALL_ORDER_INVALID;

		if ( GetLogicalDevice() == VK_NULL_HANDLE )
			return XR_ERROR_CALL_ORDER_INVALID;

		if ( m_vkRenderCommandPool == VK_NULL_HANDLE )
			return XR_ERROR_CALL_ORDER_INVALID;

		// Swapchain image count
		uint32_t unSwapchainImageCount = (uint32_t) m_vecSwapchainColorImages.size();

		// Create render targets
		for ( uint32_t i = 0; i < unSwapchainImageCount; i++ )
		{
			m_vecMultiviewRenderTargets.push_back( {} );

			// Create msaa color image, custom settings for multiview/MSAA
			VkImageCreateInfo msaaImageCI { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
			msaaImageCI.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
			msaaImageCI.imageType = VK_IMAGE_TYPE_2D;
			msaaImageCI.format = m_vkColorFormat;
			msaaImageCI.extent.width = m_unTextureWidth;
			msaaImageCI.extent.height = m_unTextureHeight;
			msaaImageCI.extent.depth = 1;
			msaaImageCI.mipLevels = 1;
			msaaImageCI.arrayLayers = k_EyeCount;		 
			msaaImageCI.samples = vkSampleCount;
			msaaImageCI.tiling = VK_IMAGE_TILING_OPTIMAL;
			msaaImageCI.usage = VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
			msaaImageCI.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			msaaImageCI.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

			VkImage msaaImage;
			VkDeviceMemory msaaMemory;
			VK_CHECK_RESULT( vkCreateImage( GetLogicalDevice(), &msaaImageCI, nullptr, &msaaImage ) );

			// Get memory requirements and allocate
			VkMemoryRequirements memRequirements;
			vkGetImageMemoryRequirements( GetLogicalDevice(), msaaImage, &memRequirements );

			VkMemoryAllocateInfo allocInfo {};
			allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			allocInfo.allocationSize = memRequirements.size;
			allocInfo.memoryTypeIndex = vkutils::FindMemoryTypeWithFallback( GetPhysicalDevice(), memRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT );

			VK_CHECK_RESULT( vkAllocateMemory( GetLogicalDevice(), &allocInfo, nullptr, &msaaMemory ) );
			VK_CHECK_RESULT( vkBindImageMemory( GetLogicalDevice(), msaaImage, msaaMemory, 0 ) );

			m_vecMultiviewRenderTargets.back().vkMSAAColorTexture = msaaImage;
			m_vecMultiviewRenderTargets.back().vkMSAAColorMemory = msaaMemory;

			// Runtime provided image becomes msaa resolve target
			m_vecMultiviewRenderTargets.back().vkColorTexture = m_vecSwapchainColorImages[ i ].image;

			// Create MSAA image view
			VkImageViewCreateInfo msaaViewCI { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
			msaaViewCI.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
			msaaViewCI.image = msaaImage;
			msaaViewCI.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY; 
			msaaViewCI.format = m_vkColorFormat;
			msaaViewCI.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			msaaViewCI.subresourceRange.baseMipLevel = 0;
			msaaViewCI.subresourceRange.levelCount = 1;
			msaaViewCI.subresourceRange.baseArrayLayer = 0;
			msaaViewCI.subresourceRange.layerCount = k_EyeCount; 

			VK_CHECK_RESULT( vkCreateImageView( GetLogicalDevice(), &msaaViewCI, nullptr, &m_vecMultiviewRenderTargets.back().vkMSAAColorView ) );

			if ( m_bFoveated )
			{
				VkImageViewCreateInfo densityMapViewCI { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
				densityMapViewCI.image = m_vecSwapchainDensityMaps[ i ].image;
				densityMapViewCI.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
				densityMapViewCI.format = VK_FORMAT_R8G8_UNORM;
				densityMapViewCI.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
				densityMapViewCI.subresourceRange.levelCount = 1;
				densityMapViewCI.subresourceRange.layerCount = k_EyeCount;

				VK_CHECK_RESULT( vkCreateImageView( GetLogicalDevice(), &densityMapViewCI, nullptr, &m_vecMultiviewRenderTargets.back().vkDensityMapView ) );
			}

			// Color image view (image from openxr runtime, will be used as the msaa resolve image)
			VkImageViewCreateInfo imageViewCI { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
			imageViewCI.pNext = pColorNext;
			imageViewCI.flags = colorCreateFlags;
			imageViewCI.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
			imageViewCI.format = m_vkColorFormat;

			imageViewCI.subresourceRange = {};
			imageViewCI.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			imageViewCI.subresourceRange.baseMipLevel = 0;
			imageViewCI.subresourceRange.levelCount = 1;
			imageViewCI.subresourceRange.baseArrayLayer = 0;
			imageViewCI.subresourceRange.layerCount = k_EyeCount;

			imageViewCI.image = m_vecMultiviewRenderTargets.back().vkColorTexture;
			
			VkResult result = vkCreateImageView( 
				GetLogicalDevice(), 
				&imageViewCI, 
				pCallbacks, 
				&m_vecMultiviewRenderTargets.back().vkColorImageDescriptor.imageView );
			if ( result != VK_SUCCESS )
				return XR_ERROR_RUNTIME_FAILURE;

			// Create MSAA depth image
			VkImageCreateInfo msaaDepthCI { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
			msaaDepthCI.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
			msaaDepthCI.imageType = VK_IMAGE_TYPE_2D;
			msaaDepthCI.format = m_vkDepthFormat;
			msaaDepthCI.extent.width = m_unTextureWidth;
			msaaDepthCI.extent.height = m_unTextureHeight;
			msaaDepthCI.extent.depth = 1;
			msaaDepthCI.mipLevels = 1;
			msaaDepthCI.arrayLayers = k_EyeCount;
			msaaDepthCI.samples = vkSampleCount;
			msaaDepthCI.tiling = VK_IMAGE_TILING_OPTIMAL;
			msaaDepthCI.usage = VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
			msaaDepthCI.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			msaaDepthCI.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

			VkImage msaaDepthImage;
			VkDeviceMemory msaaDepthMemory;
			VK_CHECK_RESULT( vkCreateImage( GetLogicalDevice(), &msaaDepthCI, nullptr, &msaaDepthImage ) );

			// Get memory requirements and allocate
			VkMemoryRequirements depthMemRequirements;
			vkGetImageMemoryRequirements( GetLogicalDevice(), msaaDepthImage, &depthMemRequirements );

			VkMemoryAllocateInfo depthAllocInfo {};
			depthAllocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			depthAllocInfo.allocationSize = depthMemRequirements.size;
			depthAllocInfo.memoryTypeIndex = vkutils::FindMemoryTypeWithFallback( GetPhysicalDevice(), depthMemRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT );

			VK_CHECK_RESULT( vkAllocateMemory( GetLogicalDevice(), &depthAllocInfo, nullptr, &msaaDepthMemory ) );
			VK_CHECK_RESULT( vkBindImageMemory( GetLogicalDevice(), msaaDepthImage, msaaDepthMemory, 0 ) );

			m_vecMultiviewRenderTargets.back().vkMSAADepthTexture = msaaDepthImage;
			m_vecMultiviewRenderTargets.back().vkMSAADepthMemory = msaaDepthMemory;

			// Create MSAA depth view
			VkImageViewCreateInfo msaaDepthViewCI { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
			msaaDepthViewCI.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
			msaaDepthViewCI.image = msaaDepthImage;
			msaaDepthViewCI.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
			msaaDepthViewCI.format = m_vkDepthFormat;
			msaaDepthViewCI.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT | ( m_pSession->GetVulkan()->IsStencilFormat( m_vkDepthFormat ) ? VK_IMAGE_ASPECT_STENCIL_BIT : 0 );
			msaaDepthViewCI.subresourceRange.baseMipLevel = 0;
			msaaDepthViewCI.subresourceRange.levelCount = 1;
			msaaDepthViewCI.subresourceRange.baseArrayLayer = 0;
			msaaDepthViewCI.subresourceRange.layerCount = k_EyeCount;

			VK_CHECK_RESULT( vkCreateImageView( GetLogicalDevice(), &msaaDepthViewCI, nullptr, &m_vecMultiviewRenderTargets.back().vkMSAADepthView ) );

			// Depth acquisition is independent of the colour image index
			for ( const auto &depthImage : m_vecSwapchainDepthImages )
			{
				imageViewCI.pNext = pDepthNext;
				imageViewCI.flags = depthCreateFlags;
				imageViewCI.format = m_vkDepthFormat;
				imageViewCI.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT | ( m_pSession->GetVulkan()->IsStencilFormat( m_vkDepthFormat ) ? VK_IMAGE_ASPECT_STENCIL_BIT : 0 );
				imageViewCI.image = depthImage.image;
				VkImageView view = VK_NULL_HANDLE;
				result = vkCreateImageView( GetLogicalDevice(), &imageViewCI, pCallbacks, &view );
				if ( result != VK_SUCCESS )
					return XR_ERROR_RUNTIME_FAILURE;
				m_vecMultiviewRenderTargets.back().depthViews.push_back( view );
			}
			if ( !m_vecSwapchainDepthImages.empty() )
			{
				m_vecMultiviewRenderTargets.back().vkDepthTexture = m_vecSwapchainDepthImages.front().image;
				m_vecMultiviewRenderTargets.back().vkDepthImageView = m_vecMultiviewRenderTargets.back().depthViews.front();
			}
		}

		return XR_SUCCESS;
	}

	XrResult CStereoRender::CreateRenderTargetSamplers( VkSamplerCreateInfo &samplerCI, VkAllocationCallbacks *pCallbacks ) 
	{ 
		if ( m_vecMultiviewRenderTargets.size() != m_vecSwapchainColorImages.size() )
			return XR_ERROR_CALL_ORDER_INVALID;

		if ( GetLogicalDevice() == VK_NULL_HANDLE )
			return XR_ERROR_CALL_ORDER_INVALID;

		if ( samplerCI.sType != VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO )
			return XR_ERROR_VALIDATION_FAILURE;

		for ( auto &renderTarget : m_vecMultiviewRenderTargets )
		{
			VkResult result = vkCreateSampler( GetLogicalDevice(), &samplerCI, pCallbacks, &renderTarget.vkColorImageDescriptor.sampler );
			if ( result != VK_SUCCESS )
				return XR_ERROR_RUNTIME_FAILURE;
		}

		return XR_SUCCESS; 
	}

	VkResult CStereoRender::CreateDescriptorPool( 
		VkDescriptorPool &outPool, 
		std::vector< VkDescriptorPoolSize > &poolSizes, 
		uint32_t maxSets, 
		VkDescriptorPoolCreateFlags flags,
		void *pNext ) 
	{ 
		VkDescriptorPoolCreateInfo poolInfo = {
			VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
			pNext,
			flags,
			maxSets,
			static_cast<uint32_t>( poolSizes.size() ), 
			poolSizes.data() };

		return vkCreateDescriptorPool( GetLogicalDevice(), &poolInfo, nullptr, &outPool );
	}

	XrResult CStereoRender::CreateRenderPass_Multiview( bool bUseVisMask )
	{
		if ( m_vecMultiviewRenderTargets.size() != m_vecSwapchainColorImages.size() )
			return XR_ERROR_CALL_ORDER_INVALID;

		if ( GetLogicalDevice() == VK_NULL_HANDLE )
			return XR_ERROR_CALL_ORDER_INVALID;

		m_bUseVisMask = bUseVisMask && m_pSession->GetVulkan()->IsStencilFormat( m_vkDepthFormat );

		// Define Attachment Descriptions (Color, Depth-Stencil)
		std::vector< VkAttachmentDescription2 > vecAttachmentDescriptions;

		// Color attachment (MSAA - shader output)
		VkAttachmentDescription2 colorAttachment = GenerateColorAttachmentDescription();
		colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		colorAttachment.samples = vkSampleCount;
		vecAttachmentDescriptions.push_back( colorAttachment );

		// The resolve overwrites the runtime colour image
		VkAttachmentDescription2 resolveColorAttachment = GenerateColorAttachmentDescription();
		resolveColorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
		resolveColorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		vecAttachmentDescriptions.push_back( resolveColorAttachment );

		// Depth/stencil attachment (MSAA - shader output)
		VkAttachmentDescription2 depthStencilAttachment = GenerateDepthAttachmentDescription();
		depthStencilAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		depthStencilAttachment.samples = vkSampleCount;
		vecAttachmentDescriptions.push_back( depthStencilAttachment );

		// Resolve depth only when submitting it to the runtime
		if ( bSubmitDepth )
		{
			VkAttachmentDescription2 resolveDepthStencilAttachment = GenerateDepthAttachmentDescription();
			resolveDepthStencilAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
			resolveDepthStencilAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			resolveDepthStencilAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			resolveDepthStencilAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE; // OpenXR consumes the resolved depth
			vecAttachmentDescriptions.push_back( resolveDepthStencilAttachment );
		}

		if ( m_bFoveated )
		{
			VkAttachmentDescription2 densityMapAttachment { VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2 };
			densityMapAttachment.format = VK_FORMAT_R8G8_UNORM;
			densityMapAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
			densityMapAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			densityMapAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			densityMapAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			densityMapAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			densityMapAttachment.initialLayout = VK_IMAGE_LAYOUT_FRAGMENT_DENSITY_MAP_OPTIMAL_EXT;
			densityMapAttachment.finalLayout = VK_IMAGE_LAYOUT_FRAGMENT_DENSITY_MAP_OPTIMAL_EXT;
			vecAttachmentDescriptions.push_back( densityMapAttachment );
		}

		// Define Subpass Descriptions
		std::vector< VkSubpassDescription2 > vecSubpassDescriptions;

		if ( m_bUseVisMask ) // If visibility mask is enabled, create a stencil subpass
		{
			// Left eye stencil setup (no color output, writes to stencil buffer)
			VkAttachmentReference2 stencilReference = { VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2 };
			stencilReference.attachment = 2; // Index of depth-stencil attachment
			stencilReference.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

			VkSubpassDescription2 stencilSubpass = { VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2 };
			stencilSubpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
			stencilSubpass.colorAttachmentCount = 0;					// No color output
			stencilSubpass.pDepthStencilAttachment = &stencilReference; // Use depth-stencil attachment for stencil
			stencilSubpass.viewMask = k_unStereoViewMask;
			vecSubpassDescriptions.push_back( stencilSubpass );

			// Right eye stencil setup
			vecSubpassDescriptions.push_back( stencilSubpass );
		}

		// Main subpass (depth & color render)
		VkAttachmentReference2 colorReference = { VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2 };
		colorReference.attachment = 0; // Index of color attachment (msaa)
		colorReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		VkAttachmentReference2 resolveColorReference = { VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2 };
		resolveColorReference.attachment = 1; // Index of color resolve attachment
		resolveColorReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		VkAttachmentReference2 depthStencilReference = { VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2 };
		depthStencilReference.attachment = 2; // Index of depth attachment (msaa)
		depthStencilReference.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		VkAttachmentReference2 resolveDepthStencilReference = { VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2 };
		resolveDepthStencilReference.attachment = 3; // Index of depth resolve attachment
		resolveDepthStencilReference.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		VkSubpassDescriptionDepthStencilResolve depthStencilResolve = { VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_DEPTH_STENCIL_RESOLVE };
		depthStencilResolve.pNext = nullptr;												
		depthStencilResolve.depthResolveMode = VK_RESOLVE_MODE_MIN_BIT;				
		depthStencilResolve.stencilResolveMode = VK_RESOLVE_MODE_NONE;			
		depthStencilResolve.pDepthStencilResolveAttachment = &resolveDepthStencilReference; // Reference to the resolve attachment

		VkSubpassDescription2 mainSubpass = { VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2 };
		mainSubpass.pNext = bSubmitDepth ? &depthStencilResolve : nullptr;
		mainSubpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		mainSubpass.colorAttachmentCount = 1;
		mainSubpass.pColorAttachments = &colorReference;			  // Reference to color attachment
		mainSubpass.pResolveAttachments = &resolveColorReference;	  // Reference to color resolve attachment
		mainSubpass.pDepthStencilAttachment = &depthStencilReference; // Reference to depth stencil attachment
		mainSubpass.viewMask = k_unStereoViewMask;

		vecSubpassDescriptions.push_back( mainSubpass );

		// Define Subpass Dependencies
		std::vector< VkSubpassDependency2 > vecSubpassDependencies;

		if ( m_bUseVisMask ) 
		{
			// External dependency before the render pass (from VK_SUBPASS_EXTERNAL to subpass 0)
			vecSubpassDependencies.push_back( { VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2 } );
			vecSubpassDependencies.back().srcSubpass = VK_SUBPASS_EXTERNAL;
			vecSubpassDependencies.back().dstSubpass = 0; // First subpass (stencil setup)
			vecSubpassDependencies.back().srcStageMask = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
			vecSubpassDependencies.back().dstStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
			vecSubpassDependencies.back().srcAccessMask = VK_ACCESS_MEMORY_READ_BIT;
			vecSubpassDependencies.back().dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT; // Stencil write
			vecSubpassDependencies.back().dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

			// Internal dependency (between left eye stencil subpass and right eye stencil subpass)
			vecSubpassDependencies.push_back( { VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2 } );
			vecSubpassDependencies.back().srcSubpass = 0;																			  // First subpass (stencil setup)
			vecSubpassDependencies.back().dstSubpass = 1;																			  // Second subpass (main rendering)
			vecSubpassDependencies.back().srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;									  // Write to depth/stencil
			vecSubpassDependencies.back().dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;								  // Color output stage
			vecSubpassDependencies.back().srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;								  // Stencil write
			vecSubpassDependencies.back().dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT; // Color attachment read/write
			vecSubpassDependencies.back().dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

			// Internal dependency (between right eye stencil subpass and main rendering subpass)
			vecSubpassDependencies.push_back( { VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2 } );
			vecSubpassDependencies.back().srcSubpass = 1;																			  // Second stencil subpass (right eye)
			vecSubpassDependencies.back().dstSubpass = 2;																			  // Main rendering subpass
			vecSubpassDependencies.back().srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;									  // Write to depth/stencil
			vecSubpassDependencies.back().dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;								  // Color output stage
			vecSubpassDependencies.back().srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;								  // Stencil write
			vecSubpassDependencies.back().dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT; // Color attachment read/write
			vecSubpassDependencies.back().dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

			// External dependency after the render pass (from main rendering subpass to VK_SUBPASS_EXTERNAL)
			vecSubpassDependencies.push_back( { VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2 } );
			vecSubpassDependencies.back().srcSubpass = 2; // Last subpass (main rendering)
			vecSubpassDependencies.back().dstSubpass = VK_SUBPASS_EXTERNAL;
			vecSubpassDependencies.back().srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;								  // Final color output stage
			vecSubpassDependencies.back().dstStageMask = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;										  // Synchronize with external operations
			vecSubpassDependencies.back().srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT; // Color write
			vecSubpassDependencies.back().dstAccessMask = VK_ACCESS_MEMORY_READ_BIT;												  // Read after the render pass
			vecSubpassDependencies.back().dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
		}
		else // Dependencies for a single subpass
		{
			// External dependency before the render pass
			vecSubpassDependencies.push_back( { VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2 } );
			vecSubpassDependencies.back().srcSubpass = VK_SUBPASS_EXTERNAL;
			vecSubpassDependencies.back().dstSubpass = 0;	// Single subpass
			vecSubpassDependencies.back().srcStageMask = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT; // Wait for memory to be ready
			vecSubpassDependencies.back().dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;	 // Color output and depth/stencil tests
			vecSubpassDependencies.back().srcAccessMask = VK_ACCESS_MEMORY_READ_BIT; // Read memory before render pass
			vecSubpassDependencies.back().dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT; // Read/write for color and depth/stencil
			vecSubpassDependencies.back().dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

			// External dependency after the render pass
			vecSubpassDependencies.push_back( { VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2 } );
			vecSubpassDependencies.back().srcSubpass = 0; // Single subpass
			vecSubpassDependencies.back().dstSubpass = VK_SUBPASS_EXTERNAL;
			vecSubpassDependencies.back().srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;	 // Color output and depth/stencil tests
			vecSubpassDependencies.back().dstStageMask = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;	// Synchronize with external operations
			vecSubpassDependencies.back().srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT; // Read/write for color and depth/stencil
			vecSubpassDependencies.back().dstAccessMask = VK_ACCESS_MEMORY_READ_BIT; // Read after the render pass
			vecSubpassDependencies.back().dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
		}

		// Create the Render Pass
		VkRenderPassFragmentDensityMapCreateInfoEXT densityMapCI { VK_STRUCTURE_TYPE_RENDER_PASS_FRAGMENT_DENSITY_MAP_CREATE_INFO_EXT };
		densityMapCI.fragmentDensityMapAttachment = { (uint32_t) vecAttachmentDescriptions.size() - 1, VK_IMAGE_LAYOUT_FRAGMENT_DENSITY_MAP_OPTIMAL_EXT };

		VkRenderPassCreateInfo2 renderPassCI = GenerateRenderPassCI( vecAttachmentDescriptions, vecSubpassDescriptions, vecSubpassDependencies, 0, m_bFoveated ? &densityMapCI : nullptr );

		// (A) Add Multiview to Render Pass (legacy, for vulkan 1.1, values are now in subpassdescription and renderpass ci)
		//VkRenderPassMultiviewCreateInfo multiviewCI = GenerateMultiviewCI();
		//renderPassCI.pNext = &multiviewCI;

		// (B) Adjustments to multiview if vismask is enabled (legacy, for vulkan 1.1, values are now in subpassdescription and renderpass ci)
		//if ( m_bUseVisMask )
		//{
		//	std::array< uint32_t, 3 > subpassViewMasks = {
		//		this->k_unStereoViewMask,
		//		this->k_unStereoViewMask,
		//		this->k_unStereoViewMask,
		//	};
		//	multiviewCI.pViewMasks = subpassViewMasks.data();
		//	multiviewCI.subpassCount = 3;
		//}

		// Create the Render Pass
		VkResult result = AddRenderPass( &renderPassCI );
		if ( !VK_CHECK_SUCCESS( result ) )
		{
			LogError( LOG_CATEGORY_DEFAULT, "Error creating render pass!" );
			return XR_ERROR_VALIDATION_FAILURE;
		}

		return XR_SUCCESS;
	}

	XrResult CStereoRender::CreateFramebuffers_Multiview( VkRenderPass vkRenderPass ) 
	{ 
		assert( vkRenderPass != VK_NULL_HANDLE );

		if ( m_vecMultiviewRenderTargets.empty() )
			return XR_ERROR_CALL_ORDER_INVALID;

		if ( GetLogicalDevice() == VK_NULL_HANDLE )
			return XR_ERROR_CALL_ORDER_INVALID;

		for ( auto &renderTarget : m_vecMultiviewRenderTargets )
		{
			std::array< VkImageView, 4 > arrImageViews { VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE };
			renderTarget.SetImageViewArray( arrImageViews );

			std::vector< VkImageView > depthViews( renderTarget.depthViews.begin(), renderTarget.depthViews.end() );

			if ( depthViews.empty() )
				depthViews.push_back( VK_NULL_HANDLE );

			for ( auto depthView : depthViews )
			{
				arrImageViews[ 3 ] = depthView;
				VkFramebufferCreateInfo frameBufferCI = GenerateMultiviewFrameBufferCI( arrImageViews, vkRenderPass );

				std::vector< VkImageView > vecImageViews( arrImageViews.begin(), arrImageViews.end() );

				if ( depthView == VK_NULL_HANDLE )
					vecImageViews.pop_back();

				if ( m_bFoveated )
					vecImageViews.push_back( renderTarget.vkDensityMapView );

				frameBufferCI.attachmentCount = (uint32_t) vecImageViews.size();
				frameBufferCI.pAttachments = vecImageViews.data();
				VkFramebuffer framebuffer = VK_NULL_HANDLE;
				if ( vkCreateFramebuffer( GetLogicalDevice(), &frameBufferCI, nullptr, &framebuffer ) != VK_SUCCESS )
					return XR_ERROR_RUNTIME_FAILURE;
				renderTarget.framebuffers.push_back( framebuffer );
			}
			renderTarget.vkFrameBuffer = renderTarget.framebuffers.front();
		}

		return XR_SUCCESS; 
	}

	VkAttachmentDescription2 CStereoRender::GenerateColorAttachmentDescription() 
	{ 
		VkAttachmentDescription2 outDesc { VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2 };
		outDesc.format = m_vkColorFormat;
		outDesc.samples = vkSampleCount;
		outDesc.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		outDesc.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		outDesc.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		outDesc.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		outDesc.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		outDesc.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		return outDesc;
	}

	VkAttachmentDescription2 CStereoRender::GenerateDepthAttachmentDescription()
	{
		VkAttachmentDescription2 outDesc { VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2 };
		outDesc.format = m_vkDepthFormat;
		outDesc.samples = vkSampleCount;
		outDesc.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;

		if ( m_bUseVisMask )
		{
			// Stencil operations are required when using a visibility mask.
			outDesc.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			outDesc.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
			outDesc.stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
		}
		else
		{

			// Discard depth after the pass. Clear stencil for app masks
			outDesc.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			outDesc.stencilLoadOp = m_pSession->GetVulkan()->IsStencilFormat( m_vkDepthFormat ) ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			outDesc.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		}

		outDesc.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		outDesc.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		return outDesc;
	}

	VkSubpassDescription CStereoRender::GenerateSubpassDescription() 
	{ 
		VkSubpassDescription outDesc {};
		outDesc.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		outDesc.pDepthStencilAttachment = GetDepthAttachmentReference();
		outDesc.colorAttachmentCount = 1;
		outDesc.pColorAttachments = GetColorAttachmentReference();

		return outDesc;
	}

	VkRenderPassMultiviewCreateInfo CStereoRender::GenerateMultiviewCI() 
	{ 
		VkRenderPassMultiviewCreateInfo multiviewCI { VK_STRUCTURE_TYPE_RENDER_PASS_MULTIVIEW_CREATE_INFO };
		multiviewCI.pNext = nullptr;
		multiviewCI.subpassCount = 1;
		
		multiviewCI.pViewMasks = &this->k_unStereoViewMask;
		multiviewCI.correlationMaskCount = 1;
		multiviewCI.pCorrelationMasks = &this->k_unStereoConcurrentMask;

		multiviewCI.dependencyCount = 0;
		multiviewCI.pViewOffsets = nullptr;

		return multiviewCI;
	}

	VkRenderPassCreateInfo2
		CStereoRender::GenerateRenderPassCI( 
			std::vector< VkAttachmentDescription2 > &vecAttachmentDescriptions, 
			std::vector< VkSubpassDescription2 > &vecSubpassDescriptions, 
			std::vector< VkSubpassDependency2 > &vecSubpassDependencies,
			const VkRenderPassCreateFlags vkCreateFlags,
			const void *pNext ) 
	{ 
		VkRenderPassCreateInfo2 renderPassCI { VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2 };
		renderPassCI.pNext = pNext;
		renderPassCI.flags = vkCreateFlags;
		renderPassCI.attachmentCount = vecAttachmentDescriptions.empty() ? 0 : (uint32_t) vecAttachmentDescriptions.size();
		renderPassCI.pAttachments = vecAttachmentDescriptions.empty() ? nullptr : vecAttachmentDescriptions.data();
		renderPassCI.subpassCount = vecSubpassDescriptions.empty() ? 0 : (uint32_t) vecSubpassDescriptions.size();
		renderPassCI.pSubpasses = vecSubpassDescriptions.empty() ? nullptr : vecSubpassDescriptions.data();
		renderPassCI.dependencyCount = vecSubpassDependencies.empty() ? 0 : (uint32_t) vecSubpassDependencies.size();
		renderPassCI.pDependencies = vecSubpassDependencies.empty() ? nullptr : vecSubpassDependencies.data();
		renderPassCI.correlatedViewMaskCount = 1;
		renderPassCI.pCorrelatedViewMasks = &this->k_unStereoConcurrentMask;

		return renderPassCI;
	}

	VkFramebufferCreateInfo	CStereoRender::GenerateMultiviewFrameBufferCI( 
			std::array< VkImageView, 4 > &arrImageViews,
			VkRenderPass vkRenderPass, 
			VkFramebufferCreateFlags vkCreateFlags, 	
			const void *pNext ) 
	{ 
		assert( vkRenderPass != VK_NULL_HANDLE );

		VkFramebufferCreateInfo frameBufferCI { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
		frameBufferCI.pNext = pNext;
		frameBufferCI.flags = vkCreateFlags;
		frameBufferCI.width = m_unTextureWidth;
		frameBufferCI.height = m_unTextureHeight;
		frameBufferCI.renderPass = vkRenderPass;
		frameBufferCI.attachmentCount = (uint32_t) arrImageViews.size();
		frameBufferCI.pAttachments = arrImageViews.data();
		frameBufferCI.layers = 1; // must be one when using multiview

		return frameBufferCI;
	}

	VkSamplerCreateInfo CStereoRender::GenerateImageSamplerCI( VkSamplerCreateFlags flags, void *pNext ) 
	{ 
		VkSamplerCreateInfo samplerCI { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
		samplerCI.pNext = pNext;
		samplerCI.flags = flags;
		samplerCI.magFilter = VK_FILTER_LINEAR;
		samplerCI.minFilter = VK_FILTER_LINEAR;
		samplerCI.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
		samplerCI.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		samplerCI.addressModeV = samplerCI.addressModeU;
		samplerCI.addressModeW = samplerCI.addressModeU;
		samplerCI.mipLodBias = 0.0f;
		samplerCI.minLod = 0.0f;
		samplerCI.maxLod = 1.0f;
		samplerCI.anisotropyEnable = VK_TRUE;
		samplerCI.maxAnisotropy = 1.0f;
		samplerCI.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;

		return samplerCI;
	}

	VkPipelineColorBlendAttachmentState CStereoRender::GenerateColorBlendAttachment( bool bEnableAlphaBlending ) 
	{ 
		VkPipelineColorBlendAttachmentState colorBlendAttachment {};
		colorBlendAttachment.blendEnable = bEnableAlphaBlending ? VK_TRUE : VK_FALSE;
		colorBlendAttachment.srcColorBlendFactor = bEnableAlphaBlending ? VK_BLEND_FACTOR_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
		colorBlendAttachment.dstColorBlendFactor = bEnableAlphaBlending ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ZERO;
		colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
		colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
		colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
		colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
		colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

		return colorBlendAttachment;
	}

	VkPipelineLayoutCreateInfo CStereoRender::GeneratePipelineLayoutCI(
		std::vector< VkPushConstantRange > &vecPushConstantRanges,
		std::vector< VkDescriptorSetLayout > &vecDescriptorSetLayouts,
		VkPipelineLayoutCreateFlags createFlags,
		void *pNext )
	{
		VkPipelineLayoutCreateInfo pipelineCI { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
		pipelineCI.pNext = pNext;
		pipelineCI.flags = createFlags;
		pipelineCI.pushConstantRangeCount = vecPushConstantRanges.empty() ? 0 : (uint32_t) vecPushConstantRanges.size();
		pipelineCI.pPushConstantRanges = vecPushConstantRanges.empty() ? nullptr : vecPushConstantRanges.data();
		pipelineCI.setLayoutCount = vecDescriptorSetLayouts.empty() ? 0 : (uint32_t) vecDescriptorSetLayouts.size();
		pipelineCI.pSetLayouts = vecDescriptorSetLayouts.empty() ? nullptr : vecDescriptorSetLayouts.data();

		return pipelineCI;
	}

	VkPipelineVertexInputStateCreateInfo CStereoRender::GeneratePipelineStateCI_VertexInput(
		std::vector< VkVertexInputBindingDescription > &vecVertexBindingDescriptions,
		std::vector< VkVertexInputAttributeDescription > &vecVertexAttributeDescriptions,
		VkPipelineVertexInputStateCreateFlags createFlags,
		void *pNext )
	{
		VkPipelineVertexInputStateCreateInfo outVertexInputCI { VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
		outVertexInputCI.pNext = pNext;
		outVertexInputCI.flags = createFlags;
		outVertexInputCI.vertexBindingDescriptionCount = vecVertexBindingDescriptions.empty() ? 0 : (uint32_t) vecVertexBindingDescriptions.size();
		outVertexInputCI.pVertexBindingDescriptions = vecVertexBindingDescriptions.empty() ? nullptr : vecVertexBindingDescriptions.data();
		outVertexInputCI.vertexAttributeDescriptionCount = vecVertexAttributeDescriptions.empty() ? 0 : (uint32_t) vecVertexAttributeDescriptions.size();
		outVertexInputCI.pVertexAttributeDescriptions = vecVertexAttributeDescriptions.empty() ? nullptr : vecVertexAttributeDescriptions.data();

		return outVertexInputCI;
	}

	VkPipelineInputAssemblyStateCreateInfo CStereoRender::GeneratePipelineStateCI_Assembly( 
		VkPrimitiveTopology topology, 
		VkBool32 primitiveRestartEnable, 
		VkPipelineInputAssemblyStateCreateFlags createFlags, 
		void *pNext )
	{
		VkPipelineInputAssemblyStateCreateInfo outInputAssemblyCI { VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
		outInputAssemblyCI.pNext = pNext;
		outInputAssemblyCI.flags = createFlags;
		outInputAssemblyCI.topology = topology;
		outInputAssemblyCI.primitiveRestartEnable = primitiveRestartEnable;
		
		return outInputAssemblyCI;
	}

	VkPipelineTessellationStateCreateInfo CStereoRender::GeneratePipelineStateCI_TesselationCI( 
		uint32_t patchControlPoints, 
		VkPipelineTessellationStateCreateFlags createFlags, 
		void *pNext )
	{
		VkPipelineTessellationStateCreateInfo tesselationCI { VK_STRUCTURE_TYPE_PIPELINE_TESSELLATION_STATE_CREATE_INFO };
		tesselationCI.pNext = pNext;
		tesselationCI.flags = createFlags;
		tesselationCI.patchControlPoints = patchControlPoints;
		
		return tesselationCI;
	}

	VkPipelineViewportStateCreateInfo CStereoRender::GeneratePipelineStateCI_ViewportCI( 
		std::vector< VkViewport > &vecViewports, 
		std::vector< VkRect2D > &vecScissors, 
		VkPipelineViewportStateCreateFlags createFlags, void *pNext )
	{
		VkPipelineViewportStateCreateInfo viewportCI { VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
		viewportCI.pNext = pNext;
		viewportCI.flags = createFlags;
		viewportCI.viewportCount = vecViewports.empty() ? 0 : (uint32_t) vecViewports.size();
		viewportCI.pViewports = vecViewports.empty() ? nullptr : vecViewports.data();
		viewportCI.scissorCount = vecScissors.empty() ? 0 : (uint32_t) vecScissors.size();
		viewportCI.pScissors = vecScissors.empty() ? nullptr : vecScissors.data();

		return viewportCI;
	}

	VkPipelineRasterizationStateCreateInfo CStereoRender::GeneratePipelineStateCI_RasterizationCI(
		VkPolygonMode polygonMode,
		VkCullModeFlags cullMode,
		VkFrontFace frontFace,
		float lineWidth,
		VkBool32 depthClampEnable,
		float depthBiasClamp,
		VkBool32 depthBiasEnable,
		float depthBiasConstantFactor,
		float depthBiasSlopeFactor,
		VkBool32 rasterizerDiscardEnable,
		VkPipelineRasterizationStateCreateFlags createFlags,
		void *pNext )
	{
		VkPipelineRasterizationStateCreateInfo rasterizationCI { VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
		rasterizationCI.pNext = pNext;
		rasterizationCI.flags = createFlags;
		rasterizationCI.polygonMode = polygonMode;
		rasterizationCI.cullMode = cullMode;
		rasterizationCI.frontFace = frontFace;
		rasterizationCI.lineWidth = lineWidth;
		rasterizationCI.depthClampEnable = depthClampEnable;
		rasterizationCI.depthBiasEnable = depthBiasEnable;
		rasterizationCI.depthBiasClamp = depthBiasClamp;
		rasterizationCI.depthBiasConstantFactor = depthBiasConstantFactor;
		rasterizationCI.depthBiasSlopeFactor = depthBiasSlopeFactor;
		rasterizationCI.rasterizerDiscardEnable = rasterizerDiscardEnable;

		return rasterizationCI;
	}

	VkPipelineMultisampleStateCreateInfo CStereoRender::GeneratePipelineStateCI_MultisampleCI(
		VkSampleCountFlagBits rasterizationSamples,
		VkBool32 sampleShadingEnable,
		float minSampleShading,
		VkSampleMask *pSampleMask,
		VkBool32 alphaToCoverageEnable,
		VkBool32 alphaToOneEnable,
		VkPipelineMultisampleStateCreateFlags createFlags,
		void *pNext )
	{
		VkPipelineMultisampleStateCreateInfo multisampleCI { VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
		multisampleCI.pNext = pNext;
		multisampleCI.flags = createFlags;
		multisampleCI.rasterizationSamples = rasterizationSamples == VK_SAMPLE_COUNT_FLAG_BITS_MAX_ENUM ? vkSampleCount : rasterizationSamples;
		multisampleCI.sampleShadingEnable = sampleShadingEnable && bSampleShading && m_pSession->GetVulkan()->vkPhysicalDeviceFeatures.sampleRateShading;
		multisampleCI.minSampleShading = minSampleShading;
		multisampleCI.pSampleMask = pSampleMask;
		multisampleCI.alphaToCoverageEnable = alphaToCoverageEnable;
		multisampleCI.alphaToOneEnable = alphaToOneEnable;

		return multisampleCI;
	}

	VkPipelineDepthStencilStateCreateInfo CStereoRender::GeneratePipelineStateCI_DepthStencilCI(
		VkBool32 depthTestEnable,
		VkBool32 depthWriteEnable,
		VkCompareOp depthCompareOp,
		VkBool32 depthBoundsTestEnable,
		VkBool32 stencilTestEnable,
		VkStencilOpState front,
		VkStencilOpState back,
		float minDepthBounds,
		float maxDepthBounds,
		VkPipelineDepthStencilStateCreateFlags createFlags,
		void *pNext )
	{
		VkPipelineDepthStencilStateCreateInfo depthStencilCI { VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
		depthStencilCI.pNext = pNext;
		depthStencilCI.flags = createFlags;
		depthStencilCI.depthTestEnable = depthTestEnable;
		depthStencilCI.depthWriteEnable = depthWriteEnable;
		depthStencilCI.depthCompareOp = depthCompareOp;
		depthStencilCI.depthBoundsTestEnable = depthBoundsTestEnable;
		depthStencilCI.stencilTestEnable = stencilTestEnable;
		depthStencilCI.front = front;
		depthStencilCI.back = back;
		depthStencilCI.minDepthBounds = minDepthBounds;
		depthStencilCI.maxDepthBounds = maxDepthBounds;
		
		return depthStencilCI;
	}

	VkPipelineColorBlendStateCreateInfo CStereoRender::GeneratePipelineStateCI_ColorBlendCI(
		std::vector< VkPipelineColorBlendAttachmentState > &vecColorBlendAttachmentStates,
		VkBool32 logicOpEnable,
		VkLogicOp logicOp,
		VkPipelineColorBlendStateCreateFlags createFlags,
		void *pNext )
	{
		VkPipelineColorBlendStateCreateInfo colorBlendCI { VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
		colorBlendCI.pNext = pNext;
		colorBlendCI.flags = createFlags;
		colorBlendCI.attachmentCount = vecColorBlendAttachmentStates.empty() ? 0 : (uint32_t)vecColorBlendAttachmentStates.size();
		colorBlendCI.pAttachments = vecColorBlendAttachmentStates.empty() ? nullptr : vecColorBlendAttachmentStates.data();
		colorBlendCI.logicOpEnable = logicOpEnable;
		colorBlendCI.logicOp = logicOp;
		
		return colorBlendCI;
	}

	VkPipelineDynamicStateCreateInfo CStereoRender::GeneratePipelineStateCI_DynamicStateCI( 
		std::vector< VkDynamicState > &vecDynamicStates, 
		VkPipelineDynamicStateCreateFlags createFlags, 
		void *pNext )
	{
		VkPipelineDynamicStateCreateInfo dynamicStateCI { VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO };
		dynamicStateCI.pNext = pNext;
		dynamicStateCI.flags = createFlags;
		dynamicStateCI.dynamicStateCount = vecDynamicStates.empty() ? 0 : (uint32_t) vecDynamicStates.size();
		dynamicStateCI.pDynamicStates = vecDynamicStates.empty() ? nullptr : vecDynamicStates.data();

		return dynamicStateCI;
	}

	VkResult CStereoRender::CreateGraphicsPipeline(
		VkPipelineLayout &outPipelineLayout,
		VkPipeline &outPipeline,
		VkRenderPass renderPass,
		std::vector< VkPipelineShaderStageCreateInfo > &vecShaderStages,
		const VkPipelineVertexInputStateCreateInfo *pVertexInputCI,
		const VkPipelineInputAssemblyStateCreateInfo *pInputAssemblyCI,
		const VkPipelineTessellationStateCreateInfo *pTessellationCI,
		const VkPipelineViewportStateCreateInfo *pViewportStateCI,
		const VkPipelineRasterizationStateCreateInfo *pRasterizationCI,
		const VkPipelineMultisampleStateCreateInfo *pMultisampleCI,
		const VkPipelineDepthStencilStateCreateInfo *pDepthStencilCI,
		const VkPipelineColorBlendStateCreateInfo *pColorBlendCI,
		const VkPipelineDynamicStateCreateInfo *pDynamicStateCI,
		const VkPipelineCache pipelineCache,
		const uint32_t unSubpassIndex,
		const VkPipelineCreateFlags createFlags,
		const void *pNext,
		const VkAllocationCallbacks *pCallbacks )
	{
		assert( GetLogicalDevice() != VK_NULL_HANDLE );

		VkGraphicsPipelineCreateInfo pipelineCI { VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
		pipelineCI.pNext = pNext;
		pipelineCI.flags = createFlags;

		pipelineCI.layout = outPipelineLayout;
		pipelineCI.renderPass = renderPass;
		pipelineCI.subpass = unSubpassIndex;

		pipelineCI.stageCount = (uint32_t) vecShaderStages.size();
		pipelineCI.pStages = vecShaderStages.data();
		pipelineCI.pVertexInputState = pVertexInputCI;
		pipelineCI.pInputAssemblyState = pInputAssemblyCI;
		pipelineCI.pTessellationState = pTessellationCI;
		pipelineCI.pViewportState = pViewportStateCI;
		pipelineCI.pRasterizationState = pRasterizationCI;
		pipelineCI.pMultisampleState = pMultisampleCI;
		pipelineCI.pDepthStencilState = pDepthStencilCI;
		pipelineCI.pColorBlendState = pColorBlendCI;

		// Dynamic viewport and scissor allow per-frame size changes without rebuilding pipelines
		std::vector< VkDynamicState > vecDynamicStates;

		if ( pDynamicStateCI && pDynamicStateCI->pDynamicStates )
			vecDynamicStates.assign( pDynamicStateCI->pDynamicStates, pDynamicStateCI->pDynamicStates + pDynamicStateCI->dynamicStateCount );

		for ( const VkDynamicState dynamicState : { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR } )
			if ( std::find( vecDynamicStates.begin(), vecDynamicStates.end(), dynamicState ) == vecDynamicStates.end() )
				vecDynamicStates.push_back( dynamicState );

		VkPipelineDynamicStateCreateInfo dynamicStateCI { VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO };
		dynamicStateCI.pNext = pDynamicStateCI ? pDynamicStateCI->pNext : nullptr;
		dynamicStateCI.flags = pDynamicStateCI ? pDynamicStateCI->flags : 0;
		dynamicStateCI.dynamicStateCount = (uint32_t) vecDynamicStates.size();
		dynamicStateCI.pDynamicStates = vecDynamicStates.data();
		pipelineCI.pDynamicState = &dynamicStateCI;

		return vkCreateGraphicsPipelines( GetLogicalDevice(), pipelineCache, 1, &pipelineCI, pCallbacks, &outPipeline );
	}

	VkResult CStereoRender::CreateGraphicsPipeline_Stencil(
		#ifdef XR_USE_PLATFORM_ANDROID
				AAssetManager *assetManager,
		#endif
		uint32_t unSubpassIndex,
		VkPipelineLayout &outPipelineLayout,
		VkPipeline &outPipeline,
		VkRenderPass vkRenderPass,
		std::string sVertexShaderFilename,
		std::string sFragmentShaderFilename )
	{
		assert( GetLogicalDevice() != VK_NULL_HANDLE );
		assert( vkRenderPass != VK_NULL_HANDLE );
		assert( !sVertexShaderFilename.empty() );
		assert( !sFragmentShaderFilename.empty() );

		// Create descriptor set layout for joint matrices
		VkDescriptorSetLayoutBinding jointMatricesBinding = {
			0,								   // binding
			VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, // descriptorType
			1,								   // descriptorCount
			VK_SHADER_STAGE_VERTEX_BIT,		   // stageFlags
			nullptr							   // pImmutableSamplers
		};

		VkDescriptorSetLayoutCreateInfo dsLayoutCI = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 1, &jointMatricesBinding };

		VkDescriptorSetLayout jointMatricesSetLayout;
		vkCreateDescriptorSetLayout( GetLogicalDevice(), &dsLayoutCI, nullptr, &jointMatricesSetLayout );

		// Now include this in your pipeline layout creation
		std::vector< VkDescriptorSetLayout > vecLayouts = { jointMatricesSetLayout };

		// Create pipeline layout with push constant definitions for the shader
		std::vector< VkPushConstantRange > vecPCRs = { { VK_SHADER_STAGE_VERTEX_BIT, 0, k_pcrSize } };

		VkPipelineLayoutCreateInfo pipelineLayoutCI = GeneratePipelineLayoutCI( vecPCRs, vecLayouts );
		VkResult result = vkCreatePipelineLayout( GetLogicalDevice(), &pipelineLayoutCI, nullptr, &outPipelineLayout );
		if ( !VK_CHECK_SUCCESS( result ) )
			return result;

		// Setup shader set
		SShaderSet *pShaders = new SShaderSet( sVertexShaderFilename, sFragmentShaderFilename );

		#ifdef XR_USE_PLATFORM_ANDROID
				pShaders->Init( assetManager, GetLogicalDevice() );
		#else
				pShaders->Init( GetLogicalDevice() );
		#endif

		// Define shader vertex inputs
		pShaders->vertexBindings.push_back( { 0, sizeof( XrVector2f ), VK_VERTEX_INPUT_RATE_VERTEX } );
		pShaders->vertexAttributes.push_back( { 0, 0, VK_FORMAT_R32G32_SFLOAT } );

		auto vertexInputCI = GeneratePipelineStateCI_VertexInput( pShaders->vertexBindings, pShaders->vertexAttributes );

		// Define viewport
		std::vector< VkViewport > vecViewports { { 0.0f, 0.0f, (float) GetTextureWidth(), (float) GetTextureHeight(), 0.0f, 1.0f } }; // Will invert y after projection
		std::vector< VkRect2D > vecScissors { { { 0, 0 }, GetTextureExtent() } };

		auto viewportCI = GeneratePipelineStateCI_ViewportCI( vecViewports, vecScissors );

		// Define other pipeline states
		auto assemblyCI = GeneratePipelineStateCI_Assembly();
		auto multisampleCI = GeneratePipelineStateCI_MultisampleCI();
		auto depthStencilCI = GeneratePipelineStateCI_DepthStencilCI();

		auto rasterizationCI = GeneratePipelineStateCI_RasterizationCI();
		rasterizationCI.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
		rasterizationCI.cullMode = VK_CULL_MODE_NONE;

		// Configure Depth
		if ( m_pSession->GetVulkan()->IsDepthFormat( m_vkDepthFormat ) )
		{
			// Enable depth testing and writing
			depthStencilCI.depthTestEnable = VK_FALSE;			
			depthStencilCI.depthWriteEnable = VK_FALSE;			
			depthStencilCI.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

			// Enable stencil test
			depthStencilCI.stencilTestEnable = VK_TRUE;

			// Stencil op state
			depthStencilCI.front.failOp = VK_STENCIL_OP_KEEP;
			depthStencilCI.front.passOp = VK_STENCIL_OP_REPLACE;  
			depthStencilCI.front.depthFailOp = VK_STENCIL_OP_KEEP;
			depthStencilCI.front.compareOp = VK_COMPARE_OP_ALWAYS;
			depthStencilCI.front.compareMask = 0xFF;			   // Test all bits
			depthStencilCI.front.writeMask = 0xFF;				   // Write all bits to stencil buffer
			depthStencilCI.front.reference = 1;					   

			depthStencilCI.back = depthStencilCI.front;			   // Use the same configuration for back face

			// Depth bounds - no testing to save a bit of overhead
			depthStencilCI.depthBoundsTestEnable = VK_FALSE;
		}

		// Create graphics pipeline
		result = CreateGraphicsPipeline(
			outPipelineLayout, 
			outPipeline, 
			vkRenderPass, 
			pShaders->stages, 
			&vertexInputCI, 
			&assemblyCI, 
			nullptr, 
			&viewportCI, 
			&rasterizationCI, 
			&multisampleCI, 
			&depthStencilCI, 
			nullptr,
			nullptr,
			VK_NULL_HANDLE,
			unSubpassIndex); 

		if ( !VK_CHECK_SUCCESS( result ) )
			return result;

		// Cleanup
		delete pShaders;
		return VK_SUCCESS;
	}

	VkResult CStereoRender::CreateGraphicsPipeline_Stencils(
		#ifdef XR_USE_PLATFORM_ANDROID
				AAssetManager *assetManager,
		#endif
		VkPipelineLayout &outPipelineLayout,
		std::vector< VkPipeline > &outPipelines,
		VkRenderPass vkRenderPass,
		std::vector< std::string > vecVertexShaders,
		std::vector< std::string > vecFragmentShaders )
	{
		assert( vecVertexShaders.size() == vecFragmentShaders.size() );
		VkResult result = VK_SUCCESS;

		outPipelines.clear();
		for ( uint32_t i = 0; i < vecVertexShaders.size(); i++ )
		{
			outPipelines.push_back( VK_NULL_HANDLE );
			result = CreateGraphicsPipeline_Stencil(
			#ifdef XR_USE_PLATFORM_ANDROID
				assetManager,
			#endif
				i,
				outPipelineLayout,
				outPipelines[ i ],
				vkRenderPass,
				vecVertexShaders[ i ],
				vecFragmentShaders[ i ] );

			if ( !VK_CHECK_SUCCESS( result ) )
				break;
		}

		return result;
	}

	VkResult CStereoRender::CreateGraphicsPipeline_Primitives( 
		#ifdef XR_USE_PLATFORM_ANDROID
			AAssetManager *assetManager,
		#endif
		VkPipelineLayout &outPipelineLayout,
		VkPipeline &outPipeline,
		VkRenderPass vkRenderPass,
		std::string sVertexShaderFilename,
		std::string sFragmentShaderFilename ) 
	{ 
		assert( GetLogicalDevice() && vkRenderPass && !sVertexShaderFilename.empty() && !sFragmentShaderFilename.empty() );

		// Create pipeline layout if needed
		if ( outPipelineLayout == VK_NULL_HANDLE )
		{
			std::vector< VkPushConstantRange > pcRanges = { GetEyeMatricesPushConstant() };
			std::vector< VkDescriptorSetLayout > vecDescriptorSetLayouts;
			VkPipelineLayoutCreateInfo layoutCI = GeneratePipelineLayoutCI( pcRanges, vecDescriptorSetLayouts );
			VK_CHECK_RESULT( vkCreatePipelineLayout( GetLogicalDevice(), &layoutCI, nullptr, &outPipelineLayout ) );
		}

		// Setup shader set with primitive vertex attributes
		SShaderSet *pShaders = new SShaderSet( sVertexShaderFilename, sFragmentShaderFilename );
		SetupPrimitiveVertexAttributes( *pShaders );

		#ifdef XR_USE_PLATFORM_ANDROID
			pShaders->Init( assetManager, GetLogicalDevice() );
		#else
			pShaders->Init( GetLogicalDevice() );
		#endif

		// Create pipeline state
		SPipelineStateInfo state = CreateDefaultPipelineState( 
			pShaders->vertexBindings, 
			pShaders->vertexAttributes, 
			GetTextureWidth(), 
			GetTextureHeight() );
		state.rasterization.frontFace = VK_FRONT_FACE_CLOCKWISE;

		ConfigureDepthStencil( state.depthStencil, m_bUseVisMask, m_vkDepthFormat );

		// Create pipeline
		VkResult result = CreateGraphicsPipeline(
			outPipelineLayout,
			outPipeline,
			vkRenderPass,
			pShaders->stages,
			&state.vertexInput,
			&state.assembly,
			nullptr,
			&state.viewport,
			&state.rasterization,
			&state.multisample,
			&state.depthStencil,
			&state.colorBlend,
			&state.dynamicState,
			VK_NULL_HANDLE,
			m_bUseVisMask ? 2 : 0 );

		delete pShaders;
		return result;
	}

	static void RecordStencilReference( CRenderInfo *pRenderInfo, uint32_t unPipeline, const SPipelineStateInfo &state )
	{
		const auto &dynamic = state.dynamicState;

		for ( uint32_t i = 0; dynamic.pDynamicStates && i < dynamic.dynamicStateCount; ++i )
		{
			if ( dynamic.pDynamicStates[ i ] == VK_DYNAMIC_STATE_STENCIL_REFERENCE )
			{
				pRenderInfo->vecStencilReferences[ unPipeline ] = state.depthStencil.front.reference;
				return;
			}
		}
	}

	// Rebind the copied Vulkan structs to their own backing arrays
	static void RebindPipelineState( SPipelineStateInfo &copy, const SPipelineStateInfo &source )
	{
		if ( source.viewport.pViewports == source.viewports.data() )
			copy.viewport.pViewports = copy.viewports.data();

		if ( source.viewport.pScissors == source.scissors.data() )
			copy.viewport.pScissors = copy.scissors.data();

		if ( source.colorBlend.pAttachments == source.colorBlendAttachments.data() )
			copy.colorBlend.pAttachments = copy.colorBlendAttachments.data();

		if ( source.dynamicState.pDynamicStates == source.dynamicStates.data() )
			copy.dynamicState.pDynamicStates = copy.dynamicStates.data();
	}

	VkResult CStereoRender::CreateGraphicsPipeline_PBR( 		
	#ifdef XR_USE_PLATFORM_ANDROID
		AAssetManager *assetManager,
	#endif 
		SPipelines &outPipelines, 
		uint32_t &outPipelineIndex,
		CRenderInfo *pRenderInfo,
		uint32_t unPbrDescriptorPoolCount,
		VkRenderPass vkRenderPass, 
		std::string sVertexShaderFilename, 
		std::string sFragmentShaderFilename,
		bool bCreateAsMainPBRPipeline,
		bool bEnableSkinning )
	{
		assert( pRenderInfo && unPbrDescriptorPoolCount > 0 );

		if ( bEnableSkinning && !bCreateAsMainPBRPipeline )
			return VK_ERROR_INITIALIZATION_FAILED;

		auto shaders = std::make_shared< SShaderSet >( sVertexShaderFilename, sFragmentShaderFilename );
		SetupPBRVertexAttributes( *shaders );

		#ifdef XR_USE_PLATFORM_ANDROID
		shaders->Init( assetManager, GetLogicalDevice() );
		#else
		shaders->Init( GetLogicalDevice() );
		#endif

		if ( bCreateAsMainPBRPipeline )
		{
			VK_CHECK_RESULT( SetupPBRDescriptors( outPipelines, pRenderInfo, unPbrDescriptorPoolCount ) );
			outPipelines.pbrLayout = pRenderInfo->AddNewLayout();
		}

		outPipelineIndex = pRenderInfo->AddNewPipeline();
		if ( bCreateAsMainPBRPipeline )
		{
			outPipelines.pbr = outPipelineIndex;
		}

		std::vector< VkDescriptorSetLayout > layouts = { pRenderInfo->pDescriptors->GetDescriptorSetLayout( outPipelines.pbrFragmentDescriptorLayout ), pRenderInfo->pDescriptors->GetDescriptorSetLayout( pRenderInfo->lightingLayoutId ) };

		if ( bEnableSkinning )
		{
			const std::vector< SDescriptorBinding > bindings {
				{ 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT },
				{ 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT },
				{ 2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT },
				{ 3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT } };
			VK_CHECK_RETURN( pRenderInfo->pDescriptors->CreateDescriptorSetLayout( outPipelines.skinningDescriptorLayout, bindings ) );
			layouts.push_back( pRenderInfo->pDescriptors->GetDescriptorSetLayout( outPipelines.skinningDescriptorLayout ) );
		}

		if ( outPipelines.pbrAppDescriptorLayout == UINT32_MAX && !outPipelines.pbrAppBindings.empty() )
			VK_CHECK_RETURN( pRenderInfo->pDescriptors->CreateDescriptorSetLayout( outPipelines.pbrAppDescriptorLayout, outPipelines.pbrAppBindings ) );

		if ( outPipelines.pbrAppDescriptorLayout != UINT32_MAX )
		{
			outPipelines.pbrAppSet = static_cast< uint32_t >( layouts.size() );
			layouts.push_back( pRenderInfo->pDescriptors->GetDescriptorSetLayout( outPipelines.pbrAppDescriptorLayout ) );
		}

		for ( const auto unLayout : outPipelines.pbrExtraDescriptorLayouts )
			layouts.push_back( pRenderInfo->pDescriptors->GetDescriptorSetLayout( unLayout ) );

		SPipelineCreationParams params { 
			.renderPass = vkRenderPass, 
			.useVisMask = m_bUseVisMask, 
			.depthFormat = m_vkDepthFormat, 
			.subpassIndex = static_cast< uint32_t >( m_bUseVisMask ? 2 : 0 ) 
		};

		auto &layout = pRenderInfo->vecPipelineLayouts[ outPipelines.pbrLayout ];
		if ( layout == VK_NULL_HANDLE )
		{

			// Reject layouts exceeding the device's bound descriptor set limit before pipeline creation
			VkPhysicalDeviceProperties properties;
			vkGetPhysicalDeviceProperties( GetPhysicalDevice(), &properties );
			uint32_t unMaxSets = properties.limits.maxBoundDescriptorSets;

			if ( outPipelines.pbrMaxDescriptorSets > 0 )
				unMaxSets = std::min( unMaxSets, outPipelines.pbrMaxDescriptorSets );

			if ( layouts.size() > unMaxSets )
			{
				LogError( XRLIB_NAME, "The PBR pipeline layout needs %u descriptor sets, past the limit of %u", static_cast< uint32_t >( layouts.size() ), unMaxSets );
				return VK_ERROR_TOO_MANY_OBJECTS;
			}

			std::vector< VkPushConstantRange > ranges { GetEyeMatricesPushConstant() };
			auto layoutCI = GeneratePipelineLayoutCI( ranges, layouts );
			VK_CHECK_RETURN( vkCreatePipelineLayout( GetLogicalDevice(), &layoutCI, nullptr, &layout ) );
		}

		std::array< uint32_t, 8 > variants {};
		for ( uint32_t i = 0; i < variants.size(); ++i )
		{
			variants[ i ] = i == 0 ? outPipelineIndex : pRenderInfo->AddNewPipeline();
			auto state = CreateDefaultPipelineState( shaders->vertexBindings, shaders->vertexAttributes, GetTextureWidth(), GetTextureHeight() );
			ConfigureDepthStencil( state.depthStencil, params.useVisMask, params.depthFormat );
			state.rasterization.cullMode = ( i & 2 ) ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT;
			state.rasterization.frontFace = ( i & 4 ) ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE;
			if ( i & 1 )
			{
				state.depthStencil.depthWriteEnable = VK_FALSE;
				auto &blend = state.colorBlendAttachments.front();
				blend.blendEnable = VK_TRUE;
				blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
				blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
				blend.colorBlendOp = VK_BLEND_OP_ADD;
				blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
				blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
				blend.alphaBlendOp = VK_BLEND_OP_ADD;
			}

			if ( m_pPipelineWorkers )
			{

				// Keep shared shaders alive through the last variant build
				auto pState = std::make_shared< SPipelineStateInfo >( state );
				RebindPipelineState( *pState, state );
				m_pPipelineWorkers->Queue(
					variants[ i ],
					[ this, shaders, pState, vkLayout = layout, vkRenderPass, unSubpass = params.subpassIndex ]( VkPipeline &outPipeline ) mutable
					{
						return CreateGraphicsPipeline(
							vkLayout,
							outPipeline,
							vkRenderPass,
							shaders->stages,
							&pState->vertexInput,
							&pState->assembly,
							nullptr,
							&pState->viewport,
							&pState->rasterization,
							&pState->multisample,
							&pState->depthStencil,
							&pState->colorBlend,
							&pState->dynamicState,
							VK_NULL_HANDLE,
							unSubpass );
					} );
				continue;
			}

			VK_CHECK_RETURN( CreateGraphicsPipeline(
				layout,
				pRenderInfo->vecGraphicsPipelines[ variants[ i ] ],
				vkRenderPass,
				shaders->stages,
				&state.vertexInput,
				&state.assembly,
				nullptr,
				&state.viewport,
				&state.rasterization,
				&state.multisample,
				&state.depthStencil,
				&state.colorBlend,
				&state.dynamicState,
				VK_NULL_HANDLE,
				params.subpassIndex ) );
		}
		pRenderInfo->materialPipelines[ outPipelineIndex ] = variants;
		return VK_SUCCESS;
	}

	void CStereoRender::StartPipelineWorkers( uint32_t unThreads )
	{
		if ( !unThreads || m_pPipelineWorkers )
			return;

		try
		{
			m_pPipelineWorkers = std::make_unique< CPipelineWorkers >( GetLogicalDevice(), unThreads );
		}
		catch ( const std::exception &error )
		{
			LogWarning( XRLIB_NAME, "Building pipelines synchronously: %s", error.what() );
		}
	}

	void CStereoRender::StopPipelineWorkers() { m_pPipelineWorkers.reset(); }

	VkResult CStereoRender::CollectPipelines( CRenderInfo *pRenderInfo )
	{
		assert( pRenderInfo );

		if ( !m_pPipelineWorkers )
			return VK_SUCCESS;

		VkResult result = VK_SUCCESS;

		bool bInstalled = false;

		for ( const auto &built : m_pPipelineWorkers->Collect() )
		{
			pRenderInfo->vecGraphicsPipelines[ built.unPipelineIndex ] = built.vkPipeline;
			bInstalled = true;

			if ( built.result != VK_SUCCESS && result == VK_SUCCESS )
				result = built.result;
		}

		if ( bInstalled )
			pRenderInfo->SyncPipelineAliases();

		return result;
	}

	VkResult CStereoRender::WaitForPipelines( CRenderInfo *pRenderInfo )
	{
		if ( m_pPipelineWorkers )
			m_pPipelineWorkers->Wait();

		return CollectPipelines( pRenderInfo );
	}

	uint32_t CStereoRender::GetQueuedPipelineCount() { return m_pPipelineWorkers ? m_pPipelineWorkers->GetQueuedCount() : 0; }
	uint32_t CStereoRender::GetInstalledPipelineCount() { return m_pPipelineWorkers ? m_pPipelineWorkers->GetCollectedCount() : 0; }
	double CStereoRender::GetPipelineBuildMs() { return m_pPipelineWorkers ? m_pPipelineWorkers->GetBuildMs() : 0; }

	VkResult CStereoRender::CreateGraphicsPipeline_CustomPBR(
		#ifdef XR_USE_PLATFORM_ANDROID
			AAssetManager *assetManager,
		#endif 
		SPipelines &outPipelines,
		uint32_t &outPipelineIndex,
		CRenderInfo *pRenderInfo,
		VkRenderPass vkRenderPass,
		const std::string &sVertexShaderFilename,
		const std::string &sFragmentShaderFilename,
		SPipelineStateInfo &pipelineState,
		bool bCreateAsMainPBRPipeline,
		uint32_t unDescriptorPoolCount )
	{
		assert( pRenderInfo && !sVertexShaderFilename.empty() && !sFragmentShaderFilename.empty() );

		// Caller-owned arrays and extension chains must be consumed before returning
		const auto &state = pipelineState;
		const bool borrowed = state.viewport.pNext || state.colorBlend.pNext || state.rasterization.pNext || state.dynamicState.pNext || state.assembly.pNext || state.multisample.pNext || state.depthStencil.pNext || state.multisample.pSampleMask ||
							  ( state.viewport.pViewports && state.viewport.pViewports != state.viewports.data() ) || ( state.viewport.pScissors && state.viewport.pScissors != state.scissors.data() ) ||
							  ( state.colorBlend.pAttachments && state.colorBlend.pAttachments != state.colorBlendAttachments.data() ) || ( state.dynamicState.pDynamicStates && state.dynamicState.pDynamicStates != state.dynamicStates.data() );

		if ( m_pPipelineWorkers && !bCreateAsMainPBRPipeline && !borrowed )
		{
			outPipelineIndex = pRenderInfo->AddNewPipeline();
			RecordStencilReference( pRenderInfo, outPipelineIndex, pipelineState );
			auto pState = std::make_shared< SPipelineStateInfo >( pipelineState );
			RebindPipelineState( *pState, pipelineState );
			m_pPipelineWorkers->Queue(
				outPipelineIndex,
				[ =, this, vkLayout = pRenderInfo->vecPipelineLayouts[ outPipelines.pbrLayout ], unSubpass = static_cast< uint32_t >( m_bUseVisMask ? 2 : 0 ) ]( VkPipeline &outPipeline ) mutable
				{
					SShaderSet shaders( sVertexShaderFilename, sFragmentShaderFilename );
					SetupPBRVertexAttributes( shaders );

#ifdef XR_USE_PLATFORM_ANDROID
					shaders.Init( assetManager, GetLogicalDevice() );
#else
					shaders.Init( GetLogicalDevice() );
#endif

					pState->vertexInput = GeneratePipelineStateCI_VertexInput( shaders.vertexBindings, shaders.vertexAttributes );
					return CreateGraphicsPipeline(
						vkLayout,
						outPipeline,
						vkRenderPass,
						shaders.stages,
						&pState->vertexInput,
						&pState->assembly,
						nullptr,
						&pState->viewport,
						&pState->rasterization,
						&pState->multisample,
						&pState->depthStencil,
						&pState->colorBlend,
						&pState->dynamicState,
						VK_NULL_HANDLE,
						unSubpass );
				} );
			return VK_SUCCESS;
		}

		SShaderSet shaders( sVertexShaderFilename, sFragmentShaderFilename );
		SetupPBRVertexAttributes( shaders );

		#ifdef XR_USE_PLATFORM_ANDROID
		shaders.Init( assetManager, GetLogicalDevice() );
		#else
		shaders.Init( GetLogicalDevice() );
		#endif

		auto vertexInput = GeneratePipelineStateCI_VertexInput( shaders.vertexBindings, shaders.vertexAttributes );

		std::vector< VkDescriptorSetLayout > layouts;
		if ( bCreateAsMainPBRPipeline )
		{
			VK_CHECK_RESULT( SetupPBRDescriptors( outPipelines, pRenderInfo, unDescriptorPoolCount ) );
			layouts.push_back( pRenderInfo->pDescriptors->GetDescriptorSetLayout( outPipelines.pbrFragmentDescriptorLayout ) );

			outPipelines.pbrLayout = pRenderInfo->AddNewLayout();
		}

		outPipelineIndex = pRenderInfo->AddNewPipeline();
		RecordStencilReference( pRenderInfo, outPipelineIndex, pipelineState );

		if ( bCreateAsMainPBRPipeline )
		{
			outPipelines.pbr = outPipelineIndex;
		}

		return CreateGraphicsPipeline(
			pRenderInfo->vecPipelineLayouts[ outPipelines.pbrLayout ],
			pRenderInfo->vecGraphicsPipelines[ outPipelineIndex ],
			vkRenderPass,
			shaders.stages,
			&vertexInput,
			&pipelineState.assembly,
			nullptr,
			&pipelineState.viewport,
			&pipelineState.rasterization,
			&pipelineState.multisample,
			&pipelineState.depthStencil,
			&pipelineState.colorBlend,
			&pipelineState.dynamicState,
			VK_NULL_HANDLE,
			m_bUseVisMask ? 2 : 0 );
	}

	VkResult CStereoRender::CreateGraphicsPipeline(
		VkPipelineLayout &outLayout, 
		VkPipeline &outPipeline, 
		VkRenderPass vkRenderPass, 
		std::vector< VkDescriptorSetLayout > &vecLayouts,
		SShaderSet *pShaderSet_WillBeDestroyed ) 
	{ 
		assert( GetLogicalDevice() != VK_NULL_HANDLE && vkRenderPass != VK_NULL_HANDLE && pShaderSet_WillBeDestroyed );

		// Create pipeline layout if needed
		if ( outLayout == VK_NULL_HANDLE && !vecLayouts.empty() )
		{
			std::vector< VkPushConstantRange > vecPCRs = { GetEyeMatricesPushConstant() };
			VkPipelineLayoutCreateInfo layoutCI = GeneratePipelineLayoutCI( vecPCRs, vecLayouts );
			VK_CHECK_RESULT( vkCreatePipelineLayout( GetLogicalDevice(), &layoutCI, nullptr, &outLayout ) );
		}

		// Create default pipeline state
		SPipelineStateInfo state = CreateDefaultPipelineState( 
			pShaderSet_WillBeDestroyed->vertexBindings, 
			pShaderSet_WillBeDestroyed->vertexAttributes, 
			GetTextureWidth(), 
			GetTextureHeight() );

		// Configure depth-stencil state
		ConfigureDepthStencil( state.depthStencil, m_bUseVisMask, m_vkDepthFormat );

		// Create pipeline
		VkResult result = CreateGraphicsPipeline(
			outLayout,
			outPipeline,
			vkRenderPass,
			pShaderSet_WillBeDestroyed->stages,
			&state.vertexInput,
			&state.assembly,
			nullptr,
			&state.viewport,
			&state.rasterization,
			&state.multisample,
			&state.depthStencil,
			&state.colorBlend,
			&state.dynamicState,
			VK_NULL_HANDLE,
			static_cast< uint32_t > ( m_bUseVisMask ? 2 : 0 ) );

		delete pShaderSet_WillBeDestroyed;
		return result;
	}

	SPipelineStateInfo CStereoRender::CreateDefaultPipelineState( 
		std::vector< VkVertexInputBindingDescription > &bindings, 
		std::vector< VkVertexInputAttributeDescription > &attributes, 
		uint32_t textureWidth, 
		uint32_t textureHeight )
	{
		SPipelineStateInfo info = CreateDefaultPipelineState( textureWidth, textureHeight );
		info.vertexInput = GeneratePipelineStateCI_VertexInput( bindings, attributes ); 
		return info;
	}

	SPipelineStateInfo CStereoRender::CreateDefaultPipelineState( uint32_t textureWidth, uint32_t textureHeight ) 
	{ 
		SPipelineStateInfo info;

		info.viewports = { { 0.0f, 0.0f, (float) textureWidth, (float) textureHeight, 0.0f, 1.0f } };
		info.scissors = { { { 0, 0 }, { textureWidth, textureHeight } } };

		info.viewport = GeneratePipelineStateCI_ViewportCI( info.viewports, info.scissors );
		info.colorBlendAttachments = { GenerateColorBlendAttachment() };
		info.colorBlend = GeneratePipelineStateCI_ColorBlendCI( info.colorBlendAttachments );
		info.dynamicState = GeneratePipelineStateCI_DynamicStateCI( info.dynamicStates );
		info.assembly = GeneratePipelineStateCI_Assembly();
		info.rasterization = GeneratePipelineStateCI_RasterizationCI();
		info.rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
		info.multisample = GeneratePipelineStateCI_MultisampleCI();
		info.depthStencil = GeneratePipelineStateCI_DepthStencilCI();

		return info;
	}

	void CStereoRender::ConfigureDepthStencil( 
		VkPipelineDepthStencilStateCreateInfo &outDepthStencilCI, 
		bool bUseVisMask, 
		VkFormat depthFormat ) 
	{
		if ( m_pSession->GetVulkan()->IsDepthFormat( depthFormat ) )
		{
			outDepthStencilCI.depthTestEnable = VK_TRUE;
			outDepthStencilCI.depthWriteEnable = VK_TRUE;
			outDepthStencilCI.depthCompareOp = VK_COMPARE_OP_LESS;
			outDepthStencilCI.stencilTestEnable = bUseVisMask ? VK_TRUE : VK_FALSE;
			outDepthStencilCI.depthBoundsTestEnable = VK_FALSE;

			if ( bUseVisMask )
			{
				VkStencilOpState stencilState { 
					.failOp = VK_STENCIL_OP_KEEP, 
					.passOp = VK_STENCIL_OP_KEEP, 
					.depthFailOp = VK_STENCIL_OP_KEEP, 
					.compareOp = VK_COMPARE_OP_NOT_EQUAL, 
					.compareMask = 0xFF,	// Use all stencil bits
					.writeMask = 0x00,		// Disable writes to stencil bits
					.reference = 1 };

				outDepthStencilCI.front = stencilState;
				outDepthStencilCI.back = stencilState;
			}
		}
	}

	VkResult CStereoRender::SetupPBRDescriptors( 
		SPipelines &outPipelines, 
		CRenderInfo *pRenderInfo, 
		uint32_t poolCount ) 
	{ 

		// Expose material data to vertex shaders for mesh deformation
		std::vector< SDescriptorBinding > pbrBindings = {
			{ 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
		{ 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT },
		{ 2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT },
		{ 3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT },
		{ 4, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT },
		{ 5, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT } };

		VK_CHECK_RESULT( pRenderInfo->pDescriptors->CreateDescriptorSetLayout( outPipelines.pbrFragmentDescriptorLayout, pbrBindings ) );

		// Materials get one set per frame in flight
		const uint32_t unFrames = pRenderInfo->GetFramesInFlight();
		VK_CHECK_RESULT( pRenderInfo->pDescriptors->CreateDescriptorPool( outPipelines.pbrFragmentDescriptorPool, outPipelines.pbrFragmentDescriptorLayout, poolCount * unFrames ) );

		// Setup lighting descriptors
		std::array< VkDescriptorPoolSize, 2 > lightingPoolSizes { VkDescriptorPoolSize { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, unFrames }, VkDescriptorPoolSize { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 3 * unFrames } };

		VkDescriptorPoolCreateInfo lightingPoolInfo { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = unFrames, .poolSizeCount = uint32_t( lightingPoolSizes.size() ), .pPoolSizes = lightingPoolSizes.data() };

		VK_CHECK_RESULT( pRenderInfo->pDescriptors->CreateDescriptorPool( pRenderInfo->lightingPoolId, lightingPoolInfo ) );

		std::vector< SDescriptorBinding > lightingBindings = {
			{ 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT },
			{ 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT },
			{ 2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT },
			{ 3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT } };

		VK_CHECK_RESULT( pRenderInfo->pDescriptors->CreateDescriptorSetLayout( pRenderInfo->lightingLayoutId, lightingBindings ) );

		pRenderInfo->SetupSceneLighting();

		return VK_SUCCESS;
	}

	void CStereoRender::SetupPrimitiveVertexAttributes( SShaderSet &shaderSet ) 
	{
		// Vertex data binding
		shaderSet.vertexBindings = { { 0, sizeof( SColoredVertex ), VK_VERTEX_INPUT_RATE_VERTEX }, { 1, sizeof( XrMatrix4x4f ), VK_VERTEX_INPUT_RATE_INSTANCE } };

		// Vertex attributes
		uint32_t sizeFloat = sizeof( float );
		shaderSet.vertexAttributes = {
			{ 0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof( SColoredVertex, position ) },
			{ 1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof( SColoredVertex, color ) },
			{ 2, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 0 },
			{ 3, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 4 * sizeFloat },
			{ 4, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 8 * sizeFloat },
			{ 5, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 12 * sizeFloat } };
	}

	void CStereoRender::SetupPBRVertexAttributes( SShaderSet &shaderSet ) 
	{
		shaderSet.vertexBindings = { { 0, sizeof( SMeshVertex ), VK_VERTEX_INPUT_RATE_VERTEX }, { 1, sizeof( XrMatrix4x4f ), VK_VERTEX_INPUT_RATE_INSTANCE } };

		shaderSet.vertexAttributes = {
			{ 0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof( SMeshVertex, position ) },
			{ 1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof( SMeshVertex, normal ) },
			{ 2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof( SMeshVertex, tangent ) },
			{ 3, 0, VK_FORMAT_R32G32_SFLOAT, offsetof( SMeshVertex, uv0 ) },
			{ 4, 0, VK_FORMAT_R32G32_SFLOAT, offsetof( SMeshVertex, uv1 ) },
			{ 5, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof( SMeshVertex, color0 ) },
			{ 12, 0, VK_FORMAT_R32_SFLOAT, offsetof( SMeshVertex, colorAlpha ) },
			{ 6, 0, VK_FORMAT_R32G32B32A32_SINT, offsetof( SMeshVertex, joints ) },
			{ 7, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof( SMeshVertex, weights ) },
			{ 8, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 0 },
			{ 9, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 16 },
			{ 10, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 32 },
			{ 11, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 48 } };
	}

	VkResult CStereoRender::CreateBasePipeline( 
		VkPipelineLayout &outLayout, 
		VkPipeline &outPipeline, 
		SShaderSet *pShaderSet, 
		const SPipelineCreationParams &params, 
		std::vector< VkDescriptorSetLayout > &layouts ) 
	{ 
		
		if ( outLayout == VK_NULL_HANDLE && !layouts.empty() )
		{
			std::vector< VkPushConstantRange > pcRanges = { GetEyeMatricesPushConstant() };
			VkPipelineLayoutCreateInfo layoutCI = GeneratePipelineLayoutCI( pcRanges, layouts );
			VK_CHECK_RESULT( vkCreatePipelineLayout( GetLogicalDevice(), &layoutCI, nullptr, &outLayout ) );
		}

		SPipelineStateInfo state = CreateDefaultPipelineState( 
			pShaderSet->vertexBindings, 
			pShaderSet->vertexAttributes, 
			GetTextureWidth(), 
			GetTextureHeight() );

		ConfigureDepthStencil( state.depthStencil, params.useVisMask, params.depthFormat );

		return CreateGraphicsPipeline(
			outLayout,
			outPipeline,
			params.renderPass,
			pShaderSet->stages,
			&state.vertexInput,
			&state.assembly,
			nullptr,
			&state.viewport,
			&state.rasterization,
			&state.multisample,
			&state.depthStencil,
			&state.colorBlend,
			&state.dynamicState,
			VK_NULL_HANDLE,
			params.subpassIndex );
	}

	VkResult CStereoRender::AddRenderPass( VkRenderPassCreateInfo2 *renderPassCI, VkAllocationCallbacks *pAllocator ) 
	{ 
		assert( renderPassCI );

		vecRenderPasses.push_back( VK_NULL_HANDLE );

		VkResult result = vkCreateRenderPass2( GetLogicalDevice(), renderPassCI, nullptr, &vecRenderPasses.back() ); 
		if ( result != VK_SUCCESS )
		{
			vecRenderPasses.pop_back();
			return result;
		}

		return VK_SUCCESS;
	}

	XrResult CStereoRender::RenderFrame( const VkRenderPass renderPass, CRenderInfo *pRenderInfo, std::vector< CPlane2D * > &stencils )
	{
		if ( XR_FAILED( m_xrFrameError ) )
			return m_xrFrameError;

		XrResult result = m_pSession->StartFrame( &pRenderInfo->state.frameState );
		if ( XR_FAILED( result ) )
			return result;
		return EndRenderFrame( renderPass, pRenderInfo, stencils );
	}

	bool CStereoRender::StartRenderFrame( CRenderInfo* pRenderInfo ) 
	{
		if ( XR_FAILED( m_xrFrameError ) )
			return false;

		if ( !XR_UNQUALIFIED_SUCCESS( m_pSession->StartFrame( &pRenderInfo->state.frameState ) ) )
			return false;

		return true;
	}

	XrResult CStereoRender::EndRenderFrame( const VkRenderPass renderPass, CRenderInfo *pRenderInfo, std::vector< CPlane2D * > &stencils )
	{
		auto &state = pRenderInfo->state;
		state.frameLayers.clear();
		bool colorReady = false;
		bool depthReady = false;

		// Failed frames submit no layers and must never reuse unfinished GPU resources
		auto FailFrame = [ & ]( XrResult failure )
		{
			const VkResult idle = vkDeviceWaitIdle( GetLogicalDevice() );
			if ( idle == VK_SUCCESS && colorReady )
				m_pSession->ReleaseFrameImage( GetColorSwapchain() );
			if ( idle == VK_SUCCESS && depthReady )
				m_pSession->ReleaseFrameImage( GetDepthSwapchain() );

			state.frameLayers.clear();
			for ( auto &view : state.projectionLayerViews )
				view.next = nullptr;
			const XrResult endResult = m_pSession->EndFrame( &state.frameState, state.frameLayers, state.environmentBlendMode );
			LogError( "xrvk", "Frame failed: %d, GPU idle: %d, end frame: %d", failure, idle, endResult );
			m_xrFrameError = XR_FAILED( failure ) ? failure : XR_ERROR_RUNTIME_FAILURE;
			return m_xrFrameError;
		};
		auto FailGPU = [ & ]( VkResult failure )
		{
			LogError( "xrvk", "Frame Vulkan operation failed: %d", failure );
			return FailFrame( XR_ERROR_RUNTIME_FAILURE );
		};
		VkResult gpuResult = VK_SUCCESS;
		// Per-eye next-chain storage must survive until xrEndFrame returns.
		std::vector< XrCompositionLayerDepthInfoKHR > depthInfos( k_EyeCount );

		// Render frame
		if ( state.frameState.shouldRender )
		{
#if defined( _WIN32 ) && defined( RENDERDOC_ENABLE )
			if ( rdoc_api && rdoc_api->GetNumCaptures() < RENDERDOC_FRAME_SAMPLES )
			{
				rdoc_api->StartFrameCapture( RENDERDOC_DEVICEPOINTER_FROM_VKINSTANCE( m_pSession->GetVulkan()->GetVkInstance() ), NULL );
				LogDebug( "RENDERDOC", "Renderdoc capture started for frame: %i", rdoc_api->GetNumCaptures() + 1 );
			}
#endif

			// Update eye view pose, fov, etc
			const XrResult viewsResult = m_pSession->UpdateEyeStates( m_vecEyeViews, state.eyeProjectionMatrices, &state.sharedEyeState, &state.frameState, m_pSession->GetAppSpace(), state.nearZ, state.farZ );
			if ( viewsResult != XR_SUCCESS )
				return FailFrame( viewsResult );

			// DRAW CALLS
			if ( state.sharedEyeState.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT )
			{
				// Update Hmd pose
				const XrResult poseResult = m_pSession->UpdateHmdPose( state.frameState.predictedDisplayTime );
				if ( poseResult != XR_SUCCESS )
					return FailFrame( poseResult );
				m_pSession->GetHmdPose( state.hmdPose );

				// Wait each acquired image separately so partial acquisition can be unwound
				XrResult imageResult = m_pSession->AcquireFrameImage( &state.unCurrentSwapchainImage_Color, GetColorSwapchain() );
				if ( imageResult != XR_SUCCESS )
					return FailFrame( imageResult );
				imageResult = m_pSession->WaitForFrameImage( GetColorSwapchain(), XR_INFINITE_DURATION );
				if ( imageResult != XR_SUCCESS )
					return FailFrame( imageResult );
				colorReady = true;

				if ( GetDepthSwapchain() )
				{
					imageResult = m_pSession->AcquireFrameImage( &state.unCurrentSwapchainImage_Depth, GetDepthSwapchain() );
					if ( imageResult != XR_SUCCESS )
						return FailFrame( imageResult );
					imageResult = m_pSession->WaitForFrameImage( GetDepthSwapchain(), XR_INFINITE_DURATION );
					if ( imageResult != XR_SUCCESS )
						return FailFrame( imageResult );
					depthReady = true;
				}
				else
					state.unCurrentSwapchainImage_Depth = 0;

				// Update frame layers (eye projection views)
				for ( uint32_t i = 0; i < k_EyeCount; i++ )
				{
					state.projectionLayerViews[ i ].pose = m_vecEyeViews[ i ].pose;
					state.projectionLayerViews[ i ].fov = m_vecEyeViews[ i ].fov;
					state.projectionLayerViews[ i ].subImage.swapchain = GetColorSwapchain();
					state.projectionLayerViews[ i ].subImage.imageArrayIndex = i;
					state.projectionLayerViews[ i ].subImage.imageRect.offset = { 0, 0 };
					state.projectionLayerViews[ i ].subImage.imageRect.extent = GetTexutreExtent2Di();
					state.projectionLayerViews[ i ].next = nullptr;
				}

				UpdateRenderExtent( pRenderInfo );
				const auto renderExtent = GetRenderExtent();
				const XrExtent2Di renderExtent2Di { static_cast< int32_t >( renderExtent.width ), static_cast< int32_t >( renderExtent.height ) };

				for ( uint32_t i = 0; i < k_EyeCount; i++ )
				{
					state.projectionLayerViews[ i ].subImage.imageRect.extent = renderExtent2Di;

					auto &depthInfo = depthInfos[ i ];
					depthInfo.type = XR_TYPE_COMPOSITION_LAYER_DEPTH_INFO_KHR;
					depthInfo.subImage.swapchain = GetDepthSwapchain();
					depthInfo.subImage.imageArrayIndex = i;
					depthInfo.subImage.imageRect.offset = state.imageRectOffsets[ i ];
					depthInfo.subImage.imageRect.extent = renderExtent2Di;
					depthInfo.minDepth = state.minDepth;
					depthInfo.maxDepth = state.maxDepth;
					depthInfo.nearZ = state.nearZ;
					depthInfo.farZ = state.farZ;

					state.projectionLayerViews[ i ].next = GetDepthSwapchain() && GetAppInstance()->IsExtensionEnabled( XR_KHR_COMPOSITION_LAYER_DEPTH_EXTENSION_NAME ) ? &depthInfo : nullptr;
				}

				// Calculate view projection matrices for each eye
				CalculateViewMatrices( state.eyeViewMatrices, &state.eyeScale );

				XrMatrix4x4f_Multiply( &state.eyeVPs[ k_Left ], &state.eyeProjectionMatrices[ k_Left ], &state.eyeViewMatrices[ k_Left ] );
				XrMatrix4x4f_Multiply( &state.eyeVPs[ k_Right ], &state.eyeProjectionMatrices[ k_Right ], &state.eyeViewMatrices[ k_Right ] );

				// Transform draws into app space and eye positions back into scene space
				XrMatrix4x4f sceneInverse;
				XrMatrix4x4f_Invert( &sceneInverse, &state.sceneTransform );
				for ( uint32_t i = 0; i < 2; ++i )
				{
					const XrMatrix4x4f viewProjection = state.eyeVPs[ i ];
					XrMatrix4x4f_Multiply( &state.eyeVPs[ i ], &viewProjection, &state.sceneTransform );
				}

				if ( pRenderInfo->pSceneLighting )
				{
					for ( uint32_t i = 0; i < 2; ++i )
					{
						XrVector3f position;
						XrMatrix4x4f_TransformVector3f( &position, &sceneInverse, &m_vecEyeViews[ i ].pose.position );
						pRenderInfo->pSceneLighting->eyePositions[ i ] = { position.x, position.y, position.z, 1.f };
					}
					pRenderInfo->pSceneLighting->outputSRGB = m_vkColorFormat == VK_FORMAT_R8G8B8A8_SRGB || m_vkColorFormat == VK_FORMAT_B8G8R8A8_SRGB;
				}

				// Wait for the GPU to finish the last frame that used this frame in flight
				gpuResult = WaitForFrameInFlight( pRenderInfo );
				if ( gpuResult != VK_SUCCESS )
					return FailGPU( gpuResult );

				gpuResult = pRenderInfo->UpdateFrameBuffers( m_unFrameIndex );
				if ( gpuResult != VK_SUCCESS )
					return FailGPU( gpuResult );

				// Begin draw commands for rendering
				const VkCommandBuffer commands = GetFrameCommandBuffer();
				gpuResult = BeginDraw( state.unCurrentSwapchainImage_Color, state.clearValues, true, renderPass, VK_SUBPASS_CONTENTS_INLINE, state.unCurrentSwapchainImage_Depth );
				if ( gpuResult != VK_SUCCESS )
					return FailGPU( gpuResult );

				// Draw vismask (if activated)
				if ( m_bUseVisMask && stencils.size() == 2 )
				{
					for ( size_t eyeIndex = 0; eyeIndex < stencils.size(); ++eyeIndex )
					{
						// Push constants for the vertex shader
						vkCmdPushConstants( commands, pRenderInfo->stencilLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, k_pcrSize, state.eyeProjectionMatrices.data() );

						// Set stencil reference to write to the stencil mask
						vkCmdSetStencilReference( commands, VK_STENCIL_FACE_FRONT_AND_BACK, 1 );

						// Bind the vismask pipeline
						vkCmdBindPipeline( commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pRenderInfo->stencilPipelines[ eyeIndex ] );

						// Bind vismask vertices and indices for the current eye
						VkDeviceSize offsets[] = { 0 };

						// Bind the index buffer for the current eye stencil
						vkCmdBindIndexBuffer( commands, stencils[ eyeIndex ]->GetIndexBuffer()->GetVkBuffer(), 0, VK_INDEX_TYPE_UINT16 );

						// Bind the vertex buffer for the current eye stencil
						vkCmdBindVertexBuffers( commands, 0, 1, stencils[ eyeIndex ]->GetVertexBuffer()->GetVkBufferPtr(), offsets );

						// Draw the stencil for the current eye
						vkCmdDrawIndexed(
							commands,
							static_cast< uint32_t >( stencils[ eyeIndex ]->GetIndices()->size() ), // Number of indices to draw
							1,																	   // Instance count
							0,																	   // First index
							0,																	   // Vertex offset
							0																	   // First instance
						);

						if ( eyeIndex == 0 )
						{
							// Transition to the right eye subpass
							vkCmdNextSubpass( commands, VK_SUBPASS_CONTENTS_INLINE );
						}
					}

					// Transition to the next subpass for main rendering
					vkCmdNextSubpass( commands, VK_SUBPASS_CONTENTS_INLINE );
				}

				// This frame's buffers are free to update now that WaitForFrameInFlight has returned
				const XrTime renderTime = state.frameState.predictedDisplayTime;
				for ( auto &renderable : pRenderInfo->vecRenderables )
				{
					if ( !renderable->isVisible )
						continue;

					for ( uint32_t i = 0; i < renderable->instances.size(); i++ )
						renderable->UpdateModelMatrix( i, m_pSession->GetAppSpace(), renderTime );

					gpuResult = renderable->UpdateFrameBuffers( state.unFrameIndex );
					if ( gpuResult != VK_SUCCESS )
						return FailGPU( gpuResult );
				}

				// Background, opaque, transparent back to front, then post scene in list order
				std::vector< SMaterialDraw > sections;
				std::vector< SQueuedDraw > draws;
				for ( auto *renderable : pRenderInfo->vecRenderables )
				{
					if ( !renderable->isVisible )
						continue;

					auto *model = dynamic_cast< CRenderModel * >( renderable );
					if ( model && !model->materialSections.empty() && pRenderInfo->materialPipelines.contains( model->graphicsPipelineIndex ) )
					{
						sections.clear();
						model->CollectDraws( sections, *pRenderInfo );
						for ( const auto &section : sections )
							draws.push_back( { model, section.section, section.instance, section.depth, section.blend ? ERenderQueue::Transparent : ERenderQueue::Opaque } );

						continue;
					}

					// Custom renderables draw every instance at once, so sort by their average origin
					float depth = 0.f;
					if ( renderable->renderQueue == ERenderQueue::Transparent && !renderable->instanceMatrices.empty() )
					{
						XrVector3f centre {};
						for ( const auto &matrix : renderable->instanceMatrices )
							centre = { centre.x + matrix.m[ 12 ], centre.y + matrix.m[ 13 ], centre.z + matrix.m[ 14 ] };

						const float count = static_cast< float >( renderable->instanceMatrices.size() );
						centre = { centre.x / count, centre.y / count, centre.z / count };

						XrVector3f left, right;
						XrMatrix4x4f_TransformVector3f( &left, &state.eyeViewMatrices[ k_Left ], &centre );
						XrMatrix4x4f_TransformVector3f( &right, &state.eyeViewMatrices[ k_Right ], &centre );
						depth = -( left.z + right.z ) * .5f;
					}

					draws.push_back( { renderable, UINT32_MAX, UINT32_MAX, depth, renderable->renderQueue } );
				}

				SortQueuedDraws( draws );
				for ( const auto &draw : draws )
				{
					if ( draw.section == UINT32_MAX )
						draw.pRenderable->Draw( commands, *pRenderInfo );
					else
						static_cast< CRenderModel * >( draw.pRenderable )->DrawSection( commands, *pRenderInfo, draw.section, draw.instance );
				}

				// Submit draw calls to gpu
				gpuResult = SubmitDraw();
				if ( gpuResult != VK_SUCCESS )
					return FailGPU( gpuResult );

				// Release the swapchian image to let the openxr runtime know we're through with it
				imageResult = m_pSession->ReleaseFrameImage( GetColorSwapchain() );
				colorReady = false;
				if ( imageResult != XR_SUCCESS )
					return FailFrame( imageResult );

				if ( GetDepthSwapchain() )
				{
					imageResult = m_pSession->ReleaseFrameImage( GetDepthSwapchain() );
					depthReady = false;
					if ( imageResult != XR_SUCCESS )
						return FailFrame( imageResult );
				}
			}

			// Assemble frame layers

			// Pre application layers
			if ( !state.preAppFrameLayers.empty() )
			{
				for ( XrCompositionLayerBaseHeader *layer : state.preAppFrameLayers )
					state.frameLayers.push_back( layer );
			}

			// Application layers
			state.projectionLayer.next = nullptr;
			state.projectionLayer.layerFlags = state.compositionLayerFlags;

			state.projectionLayer.space = m_pSession->GetAppSpace();
			state.projectionLayer.viewCount = (uint32_t) state.projectionLayerViews.size();
			state.projectionLayer.views = state.projectionLayerViews.data();

			if ( state.sharedEyeState.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT )
				state.frameLayers.push_back( reinterpret_cast< XrCompositionLayerBaseHeader * >( &state.projectionLayer ) );

			// Post application layers
			if ( !state.postAppFrameLayers.empty() )
			{
				for ( XrCompositionLayerBaseHeader *layer : state.postAppFrameLayers )
					state.frameLayers.push_back( layer );
			}
		}

		// End frame
		const XrResult result = m_pSession->EndFrame( &state.frameState, state.frameLayers, state.environmentBlendMode );
		state.frameLayers.clear();
		for ( auto &view : state.projectionLayerViews )
			view.next = nullptr;

		#if defined( _WIN32 ) && defined( RENDERDOC_ENABLE )
			if ( rdoc_api && rdoc_api->GetNumCaptures() < RENDERDOC_FRAME_SAMPLES )
			{
				if ( rdoc_api->EndFrameCapture( RENDERDOC_DEVICEPOINTER_FROM_VKINSTANCE( m_pSession->GetVulkan()->GetVkInstance() ), NULL ) )
					LogDebug( "RENDERDOC", "Renderdoc capture ended for frame: %i", rdoc_api->GetNumCaptures() );
				else
					LogError( "RENDERDOC", "FAILED FRAME CAPTURE for frame: %i", rdoc_api->GetNumCaptures() + 1 );
			}
		#endif
			if ( XR_FAILED( result ) )
				m_xrFrameError = result;
			return result;
	}

	// Clamp the recommended projection extent to the configured floor and swapchain size
	void CStereoRender::UpdateRenderExtent( CRenderInfo *pRenderInfo )
	{
		m_renderExtent = { 0, 0 };

		if ( !m_fnRecommendedResolution )
			return;

		auto &state = pRenderInfo->state;
		XrCompositionLayerProjection layer { XR_TYPE_COMPOSITION_LAYER_PROJECTION };
		layer.space = m_pSession->GetAppSpace();
		layer.viewCount = static_cast< uint32_t >( state.projectionLayerViews.size() );
		layer.views = state.projectionLayerViews.data();

		XrRecommendedLayerResolutionGetInfoMETA info { XR_TYPE_RECOMMENDED_LAYER_RESOLUTION_GET_INFO_META };
		info.layer = reinterpret_cast< const XrCompositionLayerBaseHeader * >( &layer );
		info.predictedDisplayTime = state.frameState.predictedDisplayTime;
		XrRecommendedLayerResolutionMETA recommended { XR_TYPE_RECOMMENDED_LAYER_RESOLUTION_META };

		if ( XR_FAILED( m_fnRecommendedResolution( m_pSession->GetXrSession(), &info, &recommended ) ) || !recommended.isValid )
			return;

		const float fFloor = std::clamp( fMinRenderScale, 0.1f, 1.0f );
		const auto Fit = [ fFloor ]( int32_t nRecommended, uint32_t unTexture )
		{
			const uint32_t unLeast = std::max( 1u, static_cast< uint32_t >( std::ceil( static_cast< float >( unTexture ) * fFloor ) ) );
			return std::clamp( static_cast< uint32_t >( std::max( nRecommended, 1 ) ), unLeast, unTexture );
		};

		m_renderExtent = { Fit( recommended.recommendedImageDimensions.width, m_unTextureWidth ), Fit( recommended.recommendedImageDimensions.height, m_unTextureHeight ) };
	}

	VkResult CStereoRender::BeginDraw(
		const uint32_t unSwpachainImageIndex,
		std::vector< VkClearValue > &vecClearValues,
		const bool startCommandBufferRecording,
		const VkRenderPass renderpass,
		const VkSubpassContents subpass,
		const uint32_t unDepthImageIndex )
	{
		if ( m_vecFramesInFlight.empty() || unSwpachainImageIndex >= m_vecMultiviewRenderTargets.size() || ( renderpass && unDepthImageIndex >= m_vecMultiviewRenderTargets[ unSwpachainImageIndex ].framebuffers.size() ) )
			return VK_ERROR_INITIALIZATION_FAILED;

		if ( startCommandBufferRecording )
		{
			// Set command buffer to recording
			VkCommandBufferBeginInfo cmdBeginInfo { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
			VK_CHECK_RETURN( vkBeginCommandBuffer( GetFrameCommandBuffer(), &cmdBeginInfo ) );
		}

		if ( renderpass != VK_NULL_HANDLE )
		{
			// Set render pass begin info
			VkRenderPassBeginInfo renderPassBeginInfo { VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO };
			renderPassBeginInfo.clearValueCount = (uint32_t) vecClearValues.size();
			renderPassBeginInfo.pClearValues = vecClearValues.data();
			renderPassBeginInfo.renderPass = renderpass;
			renderPassBeginInfo.framebuffer = m_vecMultiviewRenderTargets.at( unSwpachainImageIndex ).framebuffers.at( unDepthImageIndex );
			renderPassBeginInfo.renderArea.offset = { 0, 0 };
			renderPassBeginInfo.renderArea.extent = GetRenderExtent();

			// Start render pass
			vkCmdBeginRenderPass( GetFrameCommandBuffer(), &renderPassBeginInfo, subpass );

			const auto extent = GetRenderExtent();
			const VkViewport viewport { 0.0f, 0.0f, static_cast< float >( extent.width ), static_cast< float >( extent.height ), 0.0f, 1.0f };
			const VkRect2D scissor { { 0, 0 }, extent };
			vkCmdSetViewport( GetFrameCommandBuffer(), 0, 1, &viewport );
			vkCmdSetScissor( GetFrameCommandBuffer(), 0, 1, &scissor );
		}
		return VK_SUCCESS;
	}

	VkResult CStereoRender::WaitForFrameInFlight( CRenderInfo *pRenderInfo, const uint64_t timeoutNs )
	{
		const uint32_t unCount = pRenderInfo->GetFramesInFlight();
		if ( m_vecFramesInFlight.size() != unCount )
		{
			VK_CHECK_RETURN( CreateFramesInFlight( unCount ) );
		}

		// Earlier frames in flight can keep rendering while this one is recorded
		m_unFrameIndex = ( m_unFrameIndex + 1 ) % unCount;

		// Only a submitted frame has a fence to wait on
		auto &frame = m_vecFramesInFlight[ m_unFrameIndex ];
		if ( frame.bPending )
		{
			VK_CHECK_RETURN( vkWaitForFences( GetLogicalDevice(), 1, &frame.vkFence, VK_TRUE, timeoutNs ) );
			frame.bPending = false;
		}

		return vkResetCommandBuffer( frame.vkCommandBuffer, 0 );
	}

	VkResult CStereoRender::SubmitDraw()
	{
		if ( m_vecFramesInFlight.empty() )
			return VK_ERROR_INITIALIZATION_FAILED;

		// End render recording
		auto &frame = m_vecFramesInFlight[ m_unFrameIndex ];
		vkCmdEndRenderPass( frame.vkCommandBuffer );
		VK_CHECK_RETURN( vkEndCommandBuffer( frame.vkCommandBuffer ) );
		VK_CHECK_RETURN( vkResetFences( GetLogicalDevice(), 1, &frame.vkFence ) );

		// Execute render commands (requires exclusive access to vkQueue)
		// OpenXR only needs the work submitted before the swapchain images are released, so there's no CPU wait here
		VkSubmitInfo submitInfo { VK_STRUCTURE_TYPE_SUBMIT_INFO };
		submitInfo.commandBufferCount = 1;
		submitInfo.pCommandBuffers = &frame.vkCommandBuffer;
		VK_CHECK_RETURN( vkQueueSubmit( GetAppSession()->GetVulkan()->GetVkQueue_Graphics(), 1, &submitInfo, frame.vkFence ) );

		frame.bPending = true;
		return VK_SUCCESS;
	}

	VkResult CStereoRender::CreateFramesInFlight( uint32_t unCount )
	{
		DestroyFramesInFlight();
		m_vecFramesInFlight.resize( unCount );

		for ( auto &frame : m_vecFramesInFlight )
		{
			VkCommandBufferAllocateInfo commandBufferAlloc { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
			commandBufferAlloc.commandPool = m_vkRenderCommandPool;
			commandBufferAlloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
			commandBufferAlloc.commandBufferCount = 1;
			VkResult result = vkAllocateCommandBuffers( GetLogicalDevice(), &commandBufferAlloc, &frame.vkCommandBuffer );
			if ( result != VK_SUCCESS )
			{
				DestroyFramesInFlight();
				return result;
			}

			VkFenceCreateInfo fenceCI { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
			result = vkCreateFence( GetLogicalDevice(), &fenceCI, nullptr, &frame.vkFence );
			if ( result != VK_SUCCESS )
			{
				DestroyFramesInFlight();
				return result;
			}
		}

		m_unFrameIndex = unCount - 1;
		return VK_SUCCESS;
	}

	void CStereoRender::DestroyFramesInFlight()
	{
		if ( m_vecFramesInFlight.empty() )
			return;

		const VkDevice device = GetLogicalDevice();
		vkDeviceWaitIdle( device );

		for ( auto &frame : m_vecFramesInFlight )
		{
			if ( frame.vkCommandBuffer )
				vkFreeCommandBuffers( device, m_vkRenderCommandPool, 1, &frame.vkCommandBuffer );

			if ( frame.vkFence )
				vkDestroyFence( device, frame.vkFence, nullptr );
		}

		m_vecFramesInFlight.clear();
		m_unFrameIndex = 0;
	}

	void CStereoRender::CalculateViewMatrices( std::array< XrMatrix4x4f, 2 > &outViewMatrices, const XrVector3f *eyeScale ) 
	{
		std::vector< XrMatrix4x4f > eyeViews;
		eyeViews.resize( outViewMatrices.size() );
		for ( uint32_t i = 0; i < outViewMatrices.size(); i++ )
		{
			XrMatrix4x4f_CreateTranslationRotationScale( &eyeViews[ i ], &m_vecEyeViews[ i ].pose.position, &m_vecEyeViews[ i ].pose.orientation, eyeScale );
			XrMatrix4x4f_InvertRigidBody( &outViewMatrices[ i ], &eyeViews[ i ] );
		}
	}

	VkDescriptorPool CStereoRender::CreateDescriptorPool( 
		const std::vector< VkDescriptorPoolSize > &poolSizes, 
		uint32_t maxSets, 
		VkDescriptorPoolCreateFlags flags, 
		const void *pNext )
	{
		// Create descriptor pool create info
		VkDescriptorPoolCreateInfo poolInfo = {
			VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
			pNext,
			flags,
			maxSets,
			static_cast< uint32_t >( poolSizes.size() ),
			poolSizes.data() };

		// Create descriptor pool
		VkDescriptorPool descriptorPool;
		if ( vkCreateDescriptorPool( GetLogicalDevice(), &poolInfo, nullptr, &descriptorPool ) != VK_SUCCESS )
		{
			throw std::runtime_error( "Failed to create descriptor pool!" );
		}

		return descriptorPool;
	}

	VkDescriptorSet CStereoRender::UpdateDescriptorSets(
		VkDescriptorPool descriptorPool,
		std::vector< VkDescriptorSetLayout > &setLayouts,
		const std::vector< VkDescriptorBufferInfo > &bufferInfos,
		const std::vector< VkDescriptorImageInfo > &imageInfos,
		const std::vector< VkBufferView > &texelBufferViews,
		const std::vector< VkDescriptorType > &descriptorTypes,
		const std::vector< uint32_t > &bindings,
		const void *pNextAllocate,
		const void *pNextWrite )
	{
		// Allocate descriptor set
		VkDescriptorSetAllocateInfo allocInfo = { 
			VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 
			pNextAllocate, 
			descriptorPool,
			static_cast< uint32_t >( setLayouts.size() ), 
			setLayouts.data() };

		VkDescriptorSet descriptorSet;
		if ( vkAllocateDescriptorSets( GetLogicalDevice(), &allocInfo, &descriptorSet ) != VK_SUCCESS )
		{
			throw std::runtime_error( "Failed to allocate descriptor sets!" );
		}

		// Prepare write descriptor sets
		std::vector< VkWriteDescriptorSet > descriptorWrites;
		descriptorWrites.reserve( descriptorTypes.size() );

		for ( size_t i = 0; i < descriptorTypes.size(); ++i )
		{
			VkWriteDescriptorSet writeSet = {
				VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
				pNextWrite,
				descriptorSet,
				bindings[ i ],
				0,
				1,
				descriptorTypes[ i ],
				descriptorTypes[ i ] == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ? &imageInfos[ i ] : nullptr,
				descriptorTypes[ i ] == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER ? &bufferInfos[ i ] : nullptr,
				descriptorTypes[ i ] == VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER ? &texelBufferViews[ i ] : nullptr };
			descriptorWrites.push_back( writeSet );
		}

		// Update descriptor set
		vkUpdateDescriptorSets( GetLogicalDevice(), static_cast< uint32_t >( descriptorWrites.size() ), descriptorWrites.data(), 0, nullptr );

		return descriptorSet;
	}

	VkPhysicalDevice CStereoRender::GetPhysicalDevice() 
	{ 
		return m_pSession->GetVulkan()->GetVkPhysicalDevice(); 
	}

	VkDevice CStereoRender::GetLogicalDevice() 
	{ 
		return m_pSession->GetVulkan()->GetVkLogicalDevice(); 
	}

} // namespace xrlib
