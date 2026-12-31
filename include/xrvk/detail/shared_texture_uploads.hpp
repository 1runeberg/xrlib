// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <span>
#include <vulkan/vulkan.h>

namespace xrlib::detail
{
	void CompleteSharedTextureUploads( VkDevice device, std::span< const VkImage > images );
}
