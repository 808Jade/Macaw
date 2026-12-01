/**
 * @file FNavAgentLocation.h
 * @brief 길찾기에 사용할 액터의 위치를 구합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Math/FVector.h"

namespace Engine {

    class AActor;

    /**
     * @brief 액터를 내비메시 위의 점으로 바꾸는 규칙입니다.
     * @ingroup Engine
     */
    class FNavAgentLocation {
    public:
        /**
         * @brief 액터의 발 위치를 반환합니다.
         * @details 메시와 충돌 도형의 월드 경계를 합쳐 XY는 중심, Z는 가장 낮은 값을 사용합니다.
         * @param Actor 위치를 구할 액터입니다.
         * @return 발 위치이며, 메시와 충돌 도형이 없으면 액터 위치입니다.
         */
        static FVector FindFootLocation(const Engine::AActor& Actor);
    };

}
