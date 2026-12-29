#pragma once

#include <archimedes/Math.h>

namespace arch::gfx {

/// @brief
struct VertexData {
	/// @brief Vertex screen position
	float3 position{};
	/// @brief Vertex UV position
	float2 uv{};
};

} // namespace arch::gfx
