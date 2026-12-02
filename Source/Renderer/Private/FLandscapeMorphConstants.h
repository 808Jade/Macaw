/**
 * @file FLandscapeMorphConstants.h
 * @brief LandscapeComponent를 LOD 모핑으로 그릴 때 정점 셰이더에 넘기는 상수를 선언합니다.
 * @ingroup Renderer
 */

#pragma once

#include "Core/Types.h"

#include <type_traits>

namespace Renderer {

    /**
     * @brief 이번 뷰에서 LandscapeComponent 하나를 그리는 LOD와 모핑 비율이며 LandscapeMorph.hlsli의 LandscapeMorphConstants와 같아야 합니다.
     * @details 정점 셰이더는 정점이 경계 변 위에 있으면 그 변의 LOD와 비율을, 아니면 내부 LOD와 비율을 씁니다.
     *          정점의 마지막 LOD가 그 LOD와 같을 때만 비율만큼 다음 LOD 위치로 옮깁니다.
     * @ingroup Renderer
     */
    struct FLandscapeMorphConstants {
    public:
        /**
         * @brief -X, +X, -Y, +Y 변의 LOD입니다. Asset::FLandscapeComponentLOD::mEdgeLODs와 같습니다.
         */
        Core::TStaticArray<Uint32, 4> mEdgeLODs{};

        /**
         * @brief -X, +X, -Y, +Y 변의 모핑 비율입니다. Asset::FLandscapeComponentLOD::mEdgeMorphAlphas와 같습니다.
         */
        Core::TStaticArray<float, 4> mEdgeMorphAlphas{};

        /**
         * @brief 컴포넌트 내부를 그리는 LOD입니다.
         */
        Uint32 mLOD{};

        /**
         * @brief 컴포넌트 내부 정점의 모핑 비율입니다.
         */
        float mMorphAlpha{};

        /**
         * @brief 16바이트 정렬을 맞추는 빈 칸입니다.
         */
        Core::TStaticArray<float, 2> mPadding{};
    };

    static_assert(std::is_standard_layout_v<Renderer::FLandscapeMorphConstants> && sizeof(Renderer::FLandscapeMorphConstants) == 48);

}
