/**
 * @file ESplatDebugMode.h
 * @brief 스플랫 지형의 디버그 표시 방식입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/Reflection/TNativeEnum.h"
#include "ESplatDebugMode.generated.h"

namespace Engine {

    /**
     * @brief 스플랫 지형이 최종 색 대신 보여 줄 중간 값입니다.
     * @ingroup Engine
     */
    UENUM()
    enum class ESplatDebugMode : Uint8 {
        /**
         * @brief 레이어를 블렌드한 최종 색을 표시합니다.
         */
        None,
        /**
         * @brief 정규화 전 스플랫 맵 RGB를 그대로 표시합니다.
         */
        RawWeights,
        /**
         * @brief 정규화한 가중치 RGB를 표시하고 네 번째 레이어 가중치는 검은색으로 둡니다.
         */
        NormalizedWeights,
        /**
         * @brief 레이어 0의 가중치만 흑백으로 표시합니다.
         */
        Layer0,
        /**
         * @brief 레이어 1의 가중치만 흑백으로 표시합니다.
         */
        Layer1,
        /**
         * @brief 레이어 2의 가중치만 흑백으로 표시합니다.
         */
        Layer2,
        /**
         * @brief 레이어 3의 가중치만 흑백으로 표시합니다.
         */
        Layer3,
        /**
         * @brief 타일링 UV의 소수부를 RG 색으로 표시해 반복 위치를 확인합니다.
         */
        TilingUV,
        /**
         * @brief 지원하는 종류의 개수이며 실제 방식이 아닙니다.
         */
        Count UMETA(Hidden)
    };

}
