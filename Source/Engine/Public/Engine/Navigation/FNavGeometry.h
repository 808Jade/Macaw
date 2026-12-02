/**
 * @file FNavGeometry.h
 * @brief 내비메시 빌드에 입력하는 삼각형 형상입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"
#include "Core/Math/FBox.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FVector.h"

#include <cmath>

namespace Engine {

    /**
     * @brief 걸을 수 없게 막을 회전한 상자입니다.
     * @details 월드 축에 정렬한 상자로 바꾸면 기울거나 돌아간 만큼 넓은 자리를 막으므로, 중심·반길이·회전을 그대로 보관합니다.
     * @ingroup Engine
     */
    struct FNavBlockerBox {
        /**
         * @brief 월드 좌표의 상자 중심입니다.
         */
        FVector mCenter{};

        /**
         * @brief 월드 스케일을 곱한, 상자 로컬 축(앞, 오른쪽, 위)별 반길이입니다.
         */
        FVector mHalfExtent{};

        /**
         * @brief 상자의 월드 회전입니다.
         */
        FQuat mRotation{};

        /**
         * @brief 상자를 감싸는 월드 축 정렬 상자를 반환합니다. 어느 타일을 다시 만들지 고르는 데 씁니다.
         * @return 회전한 상자 전체가 들어가는 가장 작은 월드 축 정렬 상자입니다.
         */
        FBox GetBounds() const {
            const FVector Forward{mRotation.ForwardVector()};
            const FVector Right{mRotation.RightVector()};
            const FVector Up{mRotation.UpVector()};
            const FVector Extent{
                std::abs(Forward.x) * mHalfExtent.x + std::abs(Right.x) * mHalfExtent.y + std::abs(Up.x) * mHalfExtent.z,
                std::abs(Forward.y) * mHalfExtent.x + std::abs(Right.y) * mHalfExtent.y + std::abs(Up.y) * mHalfExtent.z,
                std::abs(Forward.z) * mHalfExtent.x + std::abs(Right.z) * mHalfExtent.y + std::abs(Up.z) * mHalfExtent.z};

            return FBox{mCenter - Extent, mCenter + Extent};
        }

        /**
         * @brief 두 상자의 중심, 반길이, 회전이 모두 같은지 비교합니다.
         */
        bool operator==(const FNavBlockerBox& Other) const {
            return mCenter == Other.mCenter && mHalfExtent == Other.mHalfExtent && mRotation == Other.mRotation;
        }
    };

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

        /**
         * @brief 걸을 수 없게 막을 회전한 상자입니다. 상자와 겹치는 바닥은 캐릭터 반지름만큼 주변까지 내비메시에서 빠집니다.
         */
        Core::TArray<FNavBlockerBox> mModifiers{};
    };

}
