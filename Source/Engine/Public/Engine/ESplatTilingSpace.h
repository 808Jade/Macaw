/**
 * @file ESplatTilingSpace.h
 * @brief 스플랫 지형의 레이어 텍스처 타일링 UV를 계산하는 좌표 공간입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/Reflection/TNativeEnum.h"
#include "ESplatTilingSpace.generated.h"

namespace Engine {

    /**
     * @brief 레이어 텍스처의 타일링 UV를 지형 로컬 위치로 구할지 월드 위치로 구할지 정합니다.
     * @ingroup Engine
     */
    UENUM()
    enum class ESplatTilingSpace : Uint8 {
        /**
         * @brief 지형 로컬 좌표를 쓰며 지형을 옮기거나 회전하거나 크기를 바꿔도 텍스처가 지형에 붙어 따라갑니다.
         */
        Local,
        /**
         * @brief 월드 좌표를 쓰며 지형을 옮기면 텍스처가 월드에 고정된 채 지형 아래에서 미끄러집니다.
         */
        World,
        /**
         * @brief 지원하는 종류의 개수이며 실제 공간이 아닙니다.
         */
        Count UMETA(Hidden)
    };

}
