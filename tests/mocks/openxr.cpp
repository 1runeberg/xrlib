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
#include <mocks/openxr.hpp>

using xrlib::test::SOpenXRMock;

thread_local SOpenXRMock *SOpenXRMock::pCurrent = nullptr;

SOpenXRMock::SOpenXRMock()
{
	assert( !pCurrent );
	pCurrent = this;
}

SOpenXRMock::~SOpenXRMock() { pCurrent = nullptr; }

XRAPI_ATTR XrResult XRAPI_CALL xrGetInstanceProcAddr( XrInstance xrInstance, const char *pccName, PFN_xrVoidFunction *pfnFunction )
{
	*pfnFunction = nullptr;
	auto *pMock = SOpenXRMock::pCurrent;
	if ( !pMock || xrInstance != pMock->xrInstance )
		return XR_ERROR_HANDLE_INVALID;

	const auto it = pMock->functions.find( pccName );
	if ( it == pMock->functions.end() )
		return XR_ERROR_FUNCTION_UNSUPPORTED;

	*pfnFunction = it->second;
	return XR_SUCCESS;
}

XRAPI_ATTR XrResult XRAPI_CALL xrEnumerateInstanceExtensionProperties( const char *pccLayer, uint32_t unCapacity, uint32_t *pCount, XrExtensionProperties *pProperties )
{
	if ( !SOpenXRMock::pCurrent )
		return XR_ERROR_RUNTIME_UNAVAILABLE;

	if ( pccLayer )
		return XR_ERROR_API_LAYER_NOT_PRESENT;

	const auto &extensions = SOpenXRMock::pCurrent->vecExtensions;
	*pCount = static_cast< uint32_t >( extensions.size() );
	if ( !unCapacity )
		return XR_SUCCESS;

	if ( unCapacity < *pCount )
		return XR_ERROR_SIZE_INSUFFICIENT;

	std::copy( extensions.begin(), extensions.end(), pProperties );
	return XR_SUCCESS;
}

XRAPI_ATTR XrResult XRAPI_CALL xrGetSystemProperties( XrInstance xrInstance, XrSystemId xrSystemId, XrSystemProperties *pProperties )
{
	auto *pMock = SOpenXRMock::pCurrent;
	if ( !pMock || xrInstance != pMock->xrInstance )
		return XR_ERROR_HANDLE_INVALID;

	if ( !pMock->getSystemProperties )
		return XR_ERROR_SYSTEM_INVALID;

	return pMock->getSystemProperties( xrSystemId, pProperties );
}

XRAPI_ATTR XrResult XRAPI_CALL xrStringToPath( XrInstance xrInstance, const char *pccPath, XrPath *pPath )
{
	auto *pMock = SOpenXRMock::pCurrent;
	if ( !pMock || xrInstance != pMock->xrInstance )
		return XR_ERROR_HANDLE_INVALID;

	if ( XR_FAILED( pMock->xrPathResult ) )
		return pMock->xrPathResult;

	// Reuse the same XrPath for each occurrence of a binding (zero is XR_NULL_PATH)
	auto &vecPaths = pMock->vecPaths;
	const auto it = std::find( vecPaths.begin(), vecPaths.end(), pccPath );
	*pPath = static_cast< XrPath >( it - vecPaths.begin() ) + 1;

	if ( it == vecPaths.end() )
		vecPaths.emplace_back( pccPath );

	return XR_SUCCESS;
}

XRAPI_ATTR XrResult XRAPI_CALL xrSuggestInteractionProfileBindings( XrInstance xrInstance, const XrInteractionProfileSuggestedBinding *pBindings )
{
	auto *pMock = SOpenXRMock::pCurrent;
	if ( !pMock || xrInstance != pMock->xrInstance )
		return XR_ERROR_HANDLE_INVALID;

	pMock->xrSuggestion = *pBindings;
	pMock->vecBindings.clear();

	if ( pBindings->countSuggestedBindings )
		pMock->vecBindings.assign( pBindings->suggestedBindings, pBindings->suggestedBindings + pBindings->countSuggestedBindings );

	pMock->xrSuggestion.suggestedBindings = pMock->vecBindings.data();
	return pMock->xrSuggestResult;
}
