/**
 * @file FDrawTriangle.h
 * @brief 단색 보조 삼각형입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Math/FVector.h"

namespace Engine {

    /**
     * @brief 월드 좌표의 세 점, 색상과 깊이 검사 정책을 갖는 보조 삼각형입니다.
     * @ingroup Engine
     */
    struct FDrawTriangle {
    public:
        /**
         * @brief 첫 번째 꼭짓점입니다.
         */
        FVector mA{};

        /**
         * @brief 두 번째 꼭짓점입니다.
         */
        FVector mB{};

        /**
         * @brief 세 번째 꼭짓점입니다.
         */
        FVector mC{};

        /**
         * @brief 표시 색상입니다.
         */
        FVector mColor{1.0f, 1.0f, 1.0f};

        /**
         * @brief 불투명도입니다.
         */
        float mOpacity{1.0f};

        /**
         * @brief 장면 깊이에 가려지는지 여부입니다.
         */
        bool mDepthTest{true};
    };

}
