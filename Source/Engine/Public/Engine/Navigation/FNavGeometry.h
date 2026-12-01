/**
 * @file FNavGeometry.h
 * @brief 내비메시 빌드에 입력하는 삼각형 형상입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"
#include "Core/Math/FBox.h"
#include "Core/Math/FVector.h"

namespace Engine {

    /**
     * @brief 월드 좌표(Z-up)의 정점과 삼각형 인덱스입니다.
     * @details 삼각형 (0,1,2)의 바깥 법선은 (1-0)과 (2-0)의 외적 방향입니다.
     * @ingroup Engine
     */
    struct FNavGeometry {
        /**
         * @brief 월드 좌표의 정점 위치입니다.
         */
        Core::TArray<FVector> mPositions{};

        /**
         * @brief 삼각형마다 세 개씩인 정점 인덱스입니다.
         */
        Core::TArray<Uint32> mIndices{};

        /**
         * @brief 내비메시를 만들 월드 영역입니다. 비어 있으면 형상 전체를 빌드합니다.
         */
        Core::TArray<FBox> mBounds{};
    };

}
