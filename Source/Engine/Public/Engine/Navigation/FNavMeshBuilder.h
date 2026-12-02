/**
 * @file FNavMeshBuilder.h
 * @brief Recast로 삼각형 형상에서 내비메시를 만듭니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"
#include "Engine/Navigation/FNavGeometry.h"
#include "Engine/Navigation/FNavMesh.h"
#include "Engine/Navigation/FNavMeshBuildSettings.h"

namespace Engine {

    /**
     * @brief 형상을 정사각형 타일로 나눠 내비메시를 빌드합니다.
     * @ingroup Engine
     */
    class FNavMeshBuilder {
    public:
        /**
         * @brief 걸을 수 있는 면을 골라 내비메시를 만듭니다.
         * @param Geometry 엔진 좌표(Z-up)의 삼각형 형상입니다. 영역이 있으면 그 안쪽에만 폴리곤을 만듭니다.
         * @param Settings 캐릭터 크기와 복셀 정밀도입니다.
         * @param NavMesh 결과를 받습니다.
         * @param Error 실패한 단계와 이유입니다.
         * @return 폴리곤이 하나 이상인 내비메시를 만들면 true입니다. 실패하면 NavMesh를 바꾸지 않습니다.
         */
        static bool Build(const Engine::FNavGeometry& Geometry, const Engine::FNavMeshBuildSettings& Settings, Engine::FNavMesh& NavMesh, Core::FString& Error);
    };

}
