/**
 * @file FNavMeshDebugGeometry.h
 * @brief 내비메시를 화면에 표시할 도형입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"
#include "Core/Math/FVector.h"

namespace Engine {

    /**
     * @brief 엔진 좌표(Z-up) 월드 공간의 내비메시 면과 폴리곤 변입니다.
     * @ingroup Engine
     */
    struct FNavMeshDebugGeometry {
    public:
        /**
         * @brief 면을 이루는 삼각형이며 정점 세 개가 삼각형 하나입니다.
         */
        Core::TArray<FVector> mTriangles{};

        /**
         * @brief 이웃 폴리곤이 없는 바깥 경계이며 정점 두 개가 선분 하나입니다.
         */
        Core::TArray<FVector> mBoundaryEdges{};

        /**
         * @brief 이웃 폴리곤과 맞닿은 안쪽 변이며 정점 두 개가 선분 하나입니다. 양쪽 폴리곤에서 한 번씩 들어갑니다.
         */
        Core::TArray<FVector> mInnerEdges{};
    };

}
