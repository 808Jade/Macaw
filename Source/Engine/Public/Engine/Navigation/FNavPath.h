/**
 * @file FNavPath.h
 * @brief 내비메시 길찾기의 결과입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"
#include "Core/Math/FVector.h"

namespace Engine {

    /**
     * @brief 길찾기가 끝난 상태입니다.
     * @ingroup Engine
     */
    enum class ENavPathStatus : Uint8 {
        /**
         * @brief 도착점까지 이어지는 경로입니다.
         */
        Complete,

        /**
         * @brief 도착점에 닿지 못해 갈 수 있는 가장 가까운 곳까지의 경로입니다.
         */
        Partial,

        /**
         * @brief 빌드한 내비메시가 없습니다.
         */
        NoNavMesh,

        /**
         * @brief 출발점 가까이에 내비메시가 없습니다.
         */
        StartOffMesh,

        /**
         * @brief 도착점 가까이에 내비메시가 없습니다.
         */
        EndOffMesh,

        /**
         * @brief 길찾기 질의 자체가 실패했습니다.
         */
        Failed
    };

    /**
     * @brief 엔진 좌표(Z-up) 월드 공간의 경로입니다.
     * @ingroup Engine
     */
    struct FNavPath {
    public:
        /**
         * @brief 길찾기가 끝난 상태입니다.
         */
        Engine::ENavPathStatus mStatus{Engine::ENavPathStatus::NoNavMesh};

        /**
         * @brief 출발점부터 차례로 놓인 경로점이며 Complete와 Partial에서만 채웁니다.
         */
        Core::TArray<FVector> mPoints{};

        /**
         * @brief Partial이 길이 없어서가 아니라 탐색 한도 때문일 수 있으면 true입니다.
         */
        bool mSearchLimitReached{};
    };

}
