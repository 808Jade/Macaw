/**
 * @file FNavGeometryCollector.h
 * @brief 월드에서 내비메시 입력 형상을 수집합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Math/FMatrix.h"
#include "Engine/Navigation/FNavGeometry.h"

namespace Asset {
    struct FMeshData;
}

namespace Engine {

    class UWorld;

    /**
     * @brief 걷거나 막는 대상이 되는 메시를 월드 좌표의 삼각형으로 모읍니다.
     * @ingroup Engine
     */
    class FNavGeometryCollector {
    public:
        /**
         * @brief 영속 레벨에서 충돌이 켜진 고정 스태틱 메시와 지형, 내비메시 영역 볼륨을 모읍니다.
         * @param World 수집할 월드입니다.
         * @return 수집한 형상과 영역이며, 대상이 없으면 비어 있습니다.
         * @details 충돌 형상이 아니라 렌더 메시를 사용합니다.
         */
        static Engine::FNavGeometry Collect(const Engine::UWorld& World);

        /**
         * @brief 메시 하나를 월드 변환해 형상 뒤에 이어 붙입니다.
         * @param MeshData 로컬 좌표의 메시입니다.
         * @param WorldMatrix 메시의 월드 변환입니다. 좌우가 뒤집히는 변환이면 삼각형 순서를 바로잡습니다.
         * @param Geometry 이어 붙일 형상입니다.
         * @return 추가하면 true입니다. 비어 있거나 인덱스가 잘못된 메시면 false이며 Geometry를 바꾸지 않습니다.
         */
        static bool Append(const Asset::FMeshData& MeshData, const FMatrix& WorldMatrix, Engine::FNavGeometry& Geometry);
    };

}
