/**
 * @file FTriangleVertex.h
 * @brief 단색 보조 삼각형의 GPU 정점 형식을 정의합니다.
 * @ingroup Renderer
 */

#pragma once

#include "Core/ReflectionMacros.h"

#include "Core/Math/FVector4.h"

#include <type_traits>

namespace Renderer {

    /**
     * @brief 월드 위치와 RGBA 색상을 가진 32바이트 정점입니다.
     */
    struct FTriangleVertex {
    public:
        /**
         * @brief 월드 위치 XYZ와 예약값 W입니다.
         */
        FVector4 mPosition{};

        /**
         * @brief 표시할 RGBA 색상입니다.
         */
        FVector4 mColor{};
    };

    static_assert(std::is_standard_layout_v<Renderer::FTriangleVertex> && std::is_trivially_copyable_v<Renderer::FTriangleVertex> && sizeof(Renderer::FTriangleVertex) == 32);

}
