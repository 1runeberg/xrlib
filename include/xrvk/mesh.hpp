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


#pragma once

#define MAX_JOINT_COUNT 64
#define JOINT_INFLUENCE_COUNT 4

#include <vector>
#include <array>
#include <filesystem>
#include <fstream>
#include <cfloat>
#include <functional>
#include <algorithm>
#include <stdexcept>

#include <xrvk/renderables.hpp>
#include <xrvk/texture.hpp>

namespace xrlib
{
	class CAnimation;

	// Material texture flags
	static constexpr uint32_t TEXTURE_BASE_COLOR_BIT = 0x01u;
	static constexpr uint32_t TEXTURE_METALLIC_ROUGH_BIT = 0x02u;
	static constexpr uint32_t TEXTURE_NORMAL_BIT = 0x04u;
	static constexpr uint32_t TEXTURE_EMISSIVE_BIT = 0x08u;
	static constexpr uint32_t TEXTURE_OCCLUSION_BIT = 0x10u;

	static constexpr uint32_t TEXTURE_UV1_SHIFT = 8u;   // Bits 8-12 select TEXCOORD_1 for each texture slot
	static constexpr uint32_t TEXTURE_BASE_COLOR_SRGB_BIT = 1u << 16;
	static constexpr uint32_t TEXTURE_EMISSIVE_SRGB_BIT = 1u << 17;

	// Alpha modes packed into texture flags (using bits 24-25)
	static constexpr uint32_t ALPHA_MODE_SHIFT = 24u;
	static constexpr uint32_t ALPHA_MODE_MASK = 0x03u << ALPHA_MODE_SHIFT;

	struct SMeshVertex
	{
		XrVector3f position;
		XrVector3f normal;
		XrVector4f tangent; // W component is the handedness/bitangent sign
		XrVector2f uv0;		// Base color, metallic-roughness, normal maps
		XrVector2f uv1;		// Additional texture coordinates if needed
		XrVector3f color0;
		float colorAlpha = 1.f; // Kept separate so existing RGB vertex assignments remain valid
		uint32_t joints[ JOINT_INFLUENCE_COUNT ] = { 0, 0, 0, 0 };
		float weights[ JOINT_INFLUENCE_COUNT ] = { 0.0f, 0.0f, 0.0f, 0.0f };
	};

	enum class EAlphaMode : uint8_t
	{
		Opaque, // Default, fully opaque
		Mask,	// Alpha testing/cutout using alphaCutoff
		Blend	// Traditional transparency
	};

	struct alignas( 16 ) SMaterialUBO
	{
		alignas( 16 ) float baseColorFactor[ 4 ] = { 1.0f, 1.0f, 1.0f, 1.0f };
		alignas( 16 ) float emissiveFactor[ 4 ] = { 0.0f, 0.0f, 0.0f }; // last value is for padding only
		float metallicFactor = 1.0f;
		float roughnessFactor = 1.0f;
		float alphaCutoff = 0.5f;
		float normalScale = 1.0f;
		uint32_t textureFlags = 0; // Includes alpha mode in bits 24-25
		float occlusionStrength = 1.0f;
		float padding[ 2 ] = { 0.0f, 0.0f };

	    void setTextureFlag( uint32_t flag, bool present ) 
		{ 
			textureFlags = present ? ( textureFlags | flag ) : ( textureFlags & ~flag ); 
		}

		void setAlphaMode( EAlphaMode mode )
		{
			// Clear existing alpha mode bits
			textureFlags &= ~ALPHA_MODE_MASK;

			// Set new alpha mode bits
			textureFlags |= ( static_cast< uint32_t >( mode ) ) << ALPHA_MODE_SHIFT;
		}

		EAlphaMode getAlphaMode() const { return static_cast< EAlphaMode >( ( textureFlags & ALPHA_MODE_MASK ) >> ALPHA_MODE_SHIFT ); }
	};

	static_assert( sizeof( SMaterialUBO ) == 64 );
	static_assert( offsetof( SMaterialUBO, textureFlags ) == 48 );
	static_assert( offsetof( SMaterialUBO, occlusionStrength ) == 52 );

	struct SMaterial : public SMaterialUBO
	{
		// CPU only properties
		int baseColorTexture = -1;
		int metallicRoughnessTexture = -1;
		int normalTexture = -1;
		int occlusionTexture = -1;
		int emissiveTexture = -1;
		bool doubleSided = false;

		uint32_t descriptorsBufferIndex = 0;
		std::vector< VkDescriptorSet > descriptors;

		void resetPadding() 
		{ 
			emissiveFactor[ 3 ] = 0.0f;
			padding[ 0 ] = 0.0f;
			padding[ 1 ] = 0.0f;
		}

		void updateTextureFlags()
		{
			setTextureFlag( TEXTURE_BASE_COLOR_BIT, baseColorTexture >= 0 );
			setTextureFlag( TEXTURE_METALLIC_ROUGH_BIT, metallicRoughnessTexture >= 0 );
			setTextureFlag( TEXTURE_NORMAL_BIT, normalTexture >= 0 );
			setTextureFlag( TEXTURE_EMISSIVE_BIT, emissiveTexture >= 0 );
			setTextureFlag( TEXTURE_OCCLUSION_BIT, occlusionTexture >= 0 );
		}
	};

	struct SMeshSection
	{
		uint32_t firstIndex;
		uint32_t indexCount;
		uint32_t materialIndex;
	};

	struct SSkin
	{
		std::string name;
		std::vector< uint32_t > joints;
		std::vector< XrMatrix4x4f > inverseBindMatrices;
		std::unordered_map< uint32_t, std::vector< uint32_t > > hierarchy;
		std::vector< XrMatrix4x4f > matrices;
		int32_t skeleton = -1; // Index of the root node (if defined)

		void UpdateMatrices( const std::vector< XrQuaternionf > &orientation, const std::vector< XrVector3f > &position, XrVector3f scale = { 1.f, 1.f, 1.f } );

		void UpdateMatrices( const std::vector< XrPosef > &newJointPoses, XrVector3f scale = { 1.f, 1.f, 1.f } );

		// Joint-local matrices in skin joint order, with non-joint ancestors already included
		void UpdateMatrices( XrMatrix4x4f *localMatrices );

	};

	class CRenderModel;

	struct SMaterialDraw
	{
		CRenderModel *pModel;
		uint32_t section;
		uint32_t instance;
		float depth;
		bool blend;
	};

	class CRenderModel : public CRenderable
	{
	  public:

		CRenderModel( 
			CSession *pSession,
			CRenderInfo *pRenderInfo,
			uint16_t pipelineLayoutIdx,
			uint16_t graphicsPipelineIdx,
			uint32_t descriptorLayoutIdx = ( std::numeric_limits< uint32_t >::max )(),
			bool bIsVisible = true,
			XrVector3f xrScale = { 1.f, 1.f, 1.f },
			XrSpace xrSpace = XR_NULL_HANDLE );

		CRenderModel(
			CSession *pSession,
			CRenderInfo *pRenderInfo,
			bool bIsVisible = true,
			XrVector3f xrScale = { 1.f, 1.f, 1.f },
			XrSpace xrSpace = XR_NULL_HANDLE );

		~CRenderModel();

		// Interfaces
		void Reset() override;
		VkResult InitBuffers( bool bReset = false ) override;
		void Draw( const VkCommandBuffer commandBuffer, const CRenderInfo &renderInfo ) override;
		VkResult UpdateFrameBuffers( uint32_t unFrameIndex ) override;
		void CollectDraws( std::vector< SMaterialDraw > &outDraws, const CRenderInfo &renderInfo );
		void DrawSection( VkCommandBuffer commandBuffer, const CRenderInfo &renderInfo, uint32_t unSection, uint32_t unInstance );

		uint32_t LoadMaterial( CRenderInfo *pRenderInfo, uint32_t layoutId, uint32_t poolId, CTextureManager* pTextureManager );

		// outMaterialData points into materials and is valid until that vector is resized
		// Call UpdateMaterials after editing the values
		uint32_t LoadMaterial( std::vector< SMaterialUBO* > &outMaterialData, CRenderInfo *pRenderInfo, uint32_t layoutId, uint32_t poolId, CTextureManager *pTextureManager );

		// Queues loaded material values for each frame in flight
		void UpdateMaterials();

		// Call after InitBuffers without changing the vertex count
		// Vertices are copied into each frame in flight as it's recorded, the first call allocates those copies
		VkResult UpdateVertexBuffer();

		/// <summary>Initialises skinning and morph targets for an exclusively owned model with pAnimation</summary>
		/// <param name="layout">Set 2 layout from a skinning-enabled PBR pipeline</param>
		/// <param name="unPoseCount">Number of poses. Instances use their matching pose index (extra instances reuse the last pose)</param>
		/// <remarks>Call before InitBuffers</remarks>
		VkResult InitSkinning( VkDescriptorSetLayout layout, const XrMatrix4x4f &modelFromAsset, uint32_t unPoseCount = 1 );

		/// <summary>Stores the current animation sample at the given pose index</summary>
		/// <remarks>Each frame in flight receives the pose when recorded</remarks>
		VkResult UpdateSkinning( uint32_t unPose = 0 );

		[[nodiscard]] uint32_t GetPoseCount() const { return m_unPoseCount; }

		// Mesh data
		const VkDeviceSize vertexOffsets[ 1 ] = { 0 };

		std::vector< SMeshVertex > vertices;
		std::vector< uint32_t > indices;

		std::vector< STexture > textures;
		std::vector< SMaterial > materials;
		std::vector< SSkin > skins;

		std::unique_ptr< CAnimation > pAnimation;
		std::vector< SMeshSection > materialSections;

	  private:
		struct SSectionBounds
		{
			XrVector3f lower {};
			XrVector3f upper {};
			std::vector< uint32_t > joints;

			struct SMorphBounds
			{
				uint32_t weight;
				XrVector3f lower {};
				XrVector3f upper {};
			};
			std::vector< SMorphBounds > morphs;
		};

		void UpdateSectionBounds();
		XrVector3f GetSectionCenter( uint32_t unSection, uint32_t unPose ) const;
		std::vector< SSectionBounds > m_vecSectionBounds;

		size_t m_unBufferedVertexCount = 0;

		// A dynamic vertex buffer holds a copy per frame in flight, static ones have a zero frame size
		VkDeviceSize m_unVertexFrameSize = 0;
		uint32_t m_flgDirtyVertexFrames = 0; // Frames still holding older vertices

		// Skinning buffer header, followed by all pose matrices
		struct SSkinningHeader
		{
			XrMatrix4x4f modelFromAsset;
			uint32_t poseMatrices = 0;
			uint32_t poses = 1;
			uint32_t padding[ 2 ] {};
		};

		// Each frame owns its poses and weights. Morph vertices and deltas are shared
		XrMatrix4x4f m_modelFromAsset {};
		std::unique_ptr< CDeviceBuffer > m_pSkinningBuffer;
		std::unique_ptr< CDeviceBuffer > m_pMorphVertexBuffer;
		std::unique_ptr< CDeviceBuffer > m_pMorphDeltaBuffer;
		std::unique_ptr< CDeviceBuffer > m_pMorphWeightBuffer;
		VkDeviceSize m_unSkinningStride = 0;
		VkDeviceSize m_unMorphWeightStride = 0;
		size_t m_unMorphWeightCount = 0; ///< Per pose
		uint32_t m_unPoseCount = 1;
		size_t m_unPoseMatrixCount = 0;
		std::vector< XrMatrix4x4f > m_vecSkinningMatrices; ///< Matrices in pose order
		std::vector< XrMatrix4x4f > m_vecSampledMatrices;  ///< Latest sample before storage
		std::vector< float > m_vecMorphWeights;			   ///< Weights in pose order
		uint32_t m_flgDirtySkinningFrames = 0; // Frames still holding an older pose
		VkDescriptorPool m_vkSkinningPool = VK_NULL_HANDLE;
		std::vector< VkDescriptorSet > m_vecSkinningSets; // One per frame in flight

		// Material UBOs, pFragmentDescriptorsBuffer holds one block of materials per frame in flight
		VkDeviceSize m_unMaterialStride = 0;
		size_t m_unLoadedMaterialCount = 0;
		uint32_t m_flgDirtyMaterialFrames = 0; // Frames still holding older material values

		// Interfaces
		void DeleteBuffers() override;

	};

}
