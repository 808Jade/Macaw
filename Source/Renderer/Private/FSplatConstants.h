/**
 * @file FSplatConstants.h
 * @brief 스플랫 지형 셰이더의 상수 버퍼(b6) 레이아웃입니다.
 * @ingroup Renderer
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Math/FVector4.h"

namespace Renderer {

    /**
     * @brief SplatCommon.hlsli의 SplatConstants와 같은 순서·크기의 상수입니다. 변형 파라미터의 W 칸은 후속 기능(고도 규칙, 젖음)용으로 예약합니다.
     * @ingroup Renderer
     */
    struct FSplatConstants {
    public:
        /**
         * @brief 레이어 0~3 텍스처 한 번 반복의 길이(m)입니다.
         */
        FVector4 mTileLengths{4.0f, 4.0f, 4.0f, 4.0f};

        /**
         * @brief XY는 지형 로컬 X, Y 방향 전체 길이(m)입니다.
         */
        FVector4 mTerrainSize{1.0f, 1.0f, 0.0f, 0.0f};

        /**
         * @brief X는 타일링 공간(0 로컬, 1 월드), Y는 디버그 방식 번호입니다.
         */
        FVector4 mParameters{};

        /**
         * @brief 레이어 0~3의 타일링 변형 세기(0~1)입니다.
         */
        FVector4 mVariationStrength{};

        /**
         * @brief X는 변형 노이즈 한 칸의 길이(m), YZ는 두 번째 샘플 UV 회전의 cos, sin이며, W는 눈·젖음 같은 후속 기능용 예비입니다.
         */
        FVector4 mVariationParameters{8.0f, 1.0f, 0.0f, 0.0f};
    };

}
