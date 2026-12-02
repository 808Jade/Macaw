/**
 * @file LandscapeLOD.cpp
 * @brief LandscapeComponent의 화면 크기로 Geo-mipmapping LOD를 고르는 함수의 구현입니다.
 * @ingroup Renderer
 */

#include "Core/Types.h"
#include "LandscapeLOD.h"
#include "Core/Math/FBox.h"
#include "Core/Math/FMatrix.h"
#include "Core/Math/FVector.h"
#include "Engine/FPrimitiveSceneProxy.h"
#include "Engine/FSceneView.h"

#include <algorithm>
#include <cmath>

namespace Renderer {

    /**
     * @brief 경계 상자를 감싸는 구가 화면에서 차지하는 크기의 제곱을 구합니다.
     */
    float Renderer::LandscapeLOD::ComputeScreenSizeSquared(const Engine::FSceneView& View, const FBox& Bounds) {
        const FVector Center{(Bounds.mMinimum.x + Bounds.mMaximum.x) * 0.5f, (Bounds.mMinimum.y + Bounds.mMaximum.y) * 0.5f, (Bounds.mMinimum.z + Bounds.mMaximum.z) * 0.5f};
        const FVector Diagonal{Bounds.mMaximum.x - Bounds.mMinimum.x, Bounds.mMaximum.y - Bounds.mMinimum.y, Bounds.mMaximum.z - Bounds.mMinimum.z};
        const float RadiusSquared{Diagonal.LengthSquared() * 0.25f};

        // 투영 행렬의 X·Y 배율은 FOV(직교면 화면 폭)를 담고 있어, 줌하면 같은 거리에서도 화면 크기가 커집니다.
        const float ScreenMultiple{std::max(0.5f * View.mProjection(0, 0), 0.5f * View.mProjection(1, 1))};
        const float ScreenMultipleSquared{ScreenMultiple * ScreenMultiple};

        if (View.mOrthographic) {
            return ScreenMultipleSquared * RadiusSquared;
        }

        // 카메라가 중심에 닿아도 0으로 나누지 않도록 1cm를 최소 거리로 둡니다(언리얼의 max(1, d²)를 미터로 옮긴 값).
        const float DistanceSquared{std::max(View.mLocation.DistanceSquared(Center), 1.0e-4f)};

        return ScreenMultipleSquared * RadiusSquared / DistanceSquared;
    }

    /**
     * @brief 화면 크기의 제곱으로 실수 LOD를 구합니다.
     */
    float Renderer::LandscapeLOD::ComputeLODFromScreenSize(const Engine::FLandscapeSceneProxyData& Landscape, float ScreenSizeSquared, Uint32 LastLOD) {
        if (LastLOD == 0) {
            return 0.0f;
        }

        const float LOD0ScreenSize{Landscape.mLOD0ScreenSize};
        const float LOD1ScreenSize{LOD0ScreenSize / Landscape.mLOD0DistributionSetting};
        const float LOD0Squared{LOD0ScreenSize * LOD0ScreenSize};
        const float LOD1Squared{LOD1ScreenSize * LOD1ScreenSize};
        const float DistributionSquared{Landscape.mLODDistributionSetting * Landscape.mLODDistributionSetting};

        // 마지막 LOD 경계 = LOD1 ÷ Dist^(LastLOD - 1)이며, 이보다 작으면 더 계산하지 않고 마지막 LOD입니다.
        const float LastLODScreenSize{LOD1ScreenSize / std::pow(Landscape.mLODDistributionSetting, static_cast<float>(LastLOD - 1))};

        if (ScreenSizeSquared <= LastLODScreenSize * LastLODScreenSize) {
            return static_cast<float>(LastLOD);
        }

        // LOD 0과 LOD 1 사이는 화면 크기 제곱에 대해 선형입니다. LOD0보다 크면 0입니다.
        if (ScreenSizeSquared > LOD1Squared) {
            return (LOD0Squared - std::min(ScreenSizeSquared, LOD0Squared)) / (LOD0Squared - LOD1Squared);
        }

        // 그 아래는 화면 크기가 Dist배 작아질 때마다 LOD가 1씩 올라갑니다.
        return 1.0f + std::log(LOD1Squared / ScreenSizeSquared) / std::log(DistributionSquared);
    }

    /**
     * @brief ForcedLOD와 체커보드 설정을 반영해 컴포넌트를 그릴 실수 LOD를 고릅니다.
     */
    float Renderer::LandscapeLOD::SelectLOD(const Engine::FLandscapeSceneProxyData& Landscape, const Engine::FSceneView& View, const FBox& Bounds, Uint32 LODCount) {
        const Uint32 LastLOD{LODCount - 1};

        if (Landscape.mForcedLOD >= 0) {
            const Uint32 ComponentSizeQuads{std::max(Landscape.mSubsectionSizeQuads * Landscape.mNumSubsections, 1u)};
            const Uint32 ComponentX{Landscape.mSectionBaseX / ComponentSizeQuads};
            const Uint32 ComponentY{Landscape.mSectionBaseY / ComponentSizeQuads};

            if (Landscape.mForcedLODCheckerboard && (ComponentX + ComponentY) % 2 == 0) {
                return 0.0f;
            }

            return static_cast<float>(std::min(static_cast<Uint32>(Landscape.mForcedLOD), LastLOD));
        }

        const float LOD{ComputeLODFromScreenSize(Landscape, ComputeScreenSizeSquared(View, Bounds), LastLOD)};

        if (!std::isfinite(LOD)) {
            return 0.0f;
        }

        // 언리얼과 같이 인덱스 구간은 호출하는 쪽이 floor(LOD)로 고르고, 소수부는 모핑 비율로 씁니다.
        return std::clamp(LOD, 0.0f, static_cast<float>(LastLOD));
    }

}
