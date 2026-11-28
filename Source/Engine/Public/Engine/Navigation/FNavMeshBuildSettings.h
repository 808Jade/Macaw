/**
 * @file FNavMeshBuildSettings.h
 * @brief 내비메시 빌드 설정입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Literals/QuantityTypes.h"
#include "Core/Literals/UnitLiterals.h"

namespace Engine {

    /**
     * @brief 이동할 캐릭터의 크기와 복셀 정밀도입니다.
     * @details 기본값은 Third Person 템플릿의 캡슐과 이동 컨트롤러 설정에 맞춥니다.
     * @ingroup Engine
     */
    struct FNavMeshBuildSettings {
        /**
         * @brief 수평 복셀의 한 변 길이입니다.
         */
        Core::FLength mCellSize{Core::Literals::operator""_m(0.1L)};

        /**
         * @brief 복셀의 높이입니다.
         */
        Core::FLength mCellHeight{Core::Literals::operator""_m(0.05L)};

        /**
         * @brief 벽에서 띄울 캐릭터 반지름입니다.
         */
        Core::FLength mAgentRadius{Core::Literals::operator""_m(0.3L)};

        /**
         * @brief 지나갈 수 있는 최소 천장 높이인 캐릭터 키입니다.
         */
        Core::FLength mAgentHeight{Core::Literals::operator""_m(1.8L)};

        /**
         * @brief 오르내릴 수 있는 턱의 최대 높이입니다.
         */
        Core::FLength mAgentMaxClimb{Core::Literals::operator""_m(0.35L)};

        /**
         * @brief 걸을 수 있는 최대 경사입니다.
         */
        Core::FAngle mAgentMaxSlope{Core::Literals::operator""_deg(45.0L)};
    };

}
