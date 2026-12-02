/**
 * @file FNavMeshBuildSettings.h
 * @brief 내비메시 빌드 설정입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"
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
         * @details 캡슐 반지름 0.3 m에 PhysX 캐릭터 컨트롤러의 접촉 여유(contactOffset) 0.02 m를 더한 값입니다.
         * 컨트롤러는 이 거리 안으로 들어가지 못하므로, 내비메시가 이보다 가까운 곳까지 길을 내면 가장자리에서 막혀 비비게 됩니다.
         * 침식은 칸 단위로 올림하므로 실제로는 0.4 m(4칸)를 깎습니다.
         */
        Core::FLength mAgentRadius{Core::Literals::operator""_m(0.32L)};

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

        /**
         * @brief 길찾기 한 번이 방문할 수 있는 노드 수입니다.
         * @details 0이면 폴리곤 수에 맞춰 노드 부족으로 경로가 끊기지 않게 합니다. 길이 없을 때의 비용이나 메모리를 제한할 게임만 지정합니다.
         */
        Uint32 mMaxSearchNodes{};

        /**
         * @brief 타일 한 변의 복셀 수입니다.
         * @details 작으면 타일이 많아져 경계에 드는 비용이 늘고, 크면 타일 하나의 정점 상한(65,534)에 걸릴 수 있습니다.
         */
        Uint32 mTileSize{128};
    };

}
