/**
 * @file FSplatSceneData.h
 * @brief 스플랫 지형을 그릴 때 렌더러가 프리미티브별로 바인딩하는 텍스처와 상수 값입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"
#include "Core/Math/FVector2.h"
#include "Core/Math/FVector4.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/ESplatDebugMode.h"
#include "Engine/ESplatTilingSpace.h"

namespace Asset {
    class UTexture2D;
}

namespace Engine {

    /**
     * @brief 컴포넌트에서 복사한 스플랫 맵, 레이어 텍스처와 타일링 상수입니다. 텍스처가 비어 있으면 렌더러가 중립 기본 텍스처를 씁니다.
     * @ingroup Engine
     */
    struct FSplatSceneData {
    public:
        /**
         * @brief 네 레이어의 가중치를 RGBA로 담은 선형 텍스처입니다.
         */
        CoreUObject::TObjectRef<Asset::UTexture2D> mSplatMap{};

        /**
         * @brief 레이어별 Albedo 텍스처이며 sRGB입니다.
         */
        Core::TStaticArray<CoreUObject::TObjectRef<Asset::UTexture2D>, 4> mLayerAlbedo{};

        /**
         * @brief 레이어별 접선 공간 노멀 텍스처이며 선형입니다.
         */
        Core::TStaticArray<CoreUObject::TObjectRef<Asset::UTexture2D>, 4> mLayerNormal{};

        /**
         * @brief 레이어별 텍스처 한 번 반복의 길이(m)입니다.
         */
        FVector4 mTileLengths{4.0f, 4.0f, 4.0f, 4.0f};

        /**
         * @brief 지형 로컬 X, Y 방향의 전체 길이(m)입니다.
         */
        FVector2 mTerrainSize{1.0f, 1.0f};

        /**
         * @brief 레이어별 타일링 변형 세기(0~1)이며 0이면 변형을 쓰지 않습니다.
         */
        FVector4 mVariationStrength{};

        /**
         * @brief 변형 노이즈 한 칸의 길이(m)입니다.
         */
        float mVariationCellSize{8.0f};

        /**
         * @brief 두 번째 샘플 UV의 회전 각도(도)입니다. 0이면 회전하지 않습니다.
         */
        float mVariationRotation{0.0f};

        /**
         * @brief 타일링 UV를 구하는 좌표 공간입니다.
         */
        Engine::ESplatTilingSpace mTilingSpace{Engine::ESplatTilingSpace::Local};

        /**
         * @brief 최종 색 대신 표시할 중간 값입니다.
         */
        Engine::ESplatDebugMode mDebugMode{Engine::ESplatDebugMode::None};
    };

}
