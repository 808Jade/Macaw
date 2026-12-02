/**
 * @file FNavMeshDebugGeometry.h
 * @brief 내비메시를 화면에 표시할 도형입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"
#include "Core/Math/FVector.h"

namespace Engine {

    class FPrimitiveDrawInterface;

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

        /**
         * @brief 면과 바깥 경계를 그리기 인터페이스에 담습니다. 에디터 뷰포트와 PIE 뷰포트가 같은 모양으로 그리도록 한 곳에 둡니다.
         * @param[in,out] DrawInterface 도형을 받을 인터페이스입니다.
         * @param[in] Thickness 선 굵기의 기준값이며 바깥 경계는 이 값의 3배로 그립니다.
         */
        void Draw(Engine::FPrimitiveDrawInterface& DrawInterface, float Thickness) const;
    };

}
