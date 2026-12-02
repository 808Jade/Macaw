/**
 * @file FNavTileBuilder.h
 * @brief 준비해 둔 형상으로 내비메시 타일을 하나씩 만듭니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"
#include "Core/Math/FBox.h"
#include "Engine/Navigation/FNavGeometry.h"
#include "Engine/Navigation/FNavMesh.h"
#include "Engine/Navigation/FNavMeshBuildSettings.h"

#include <memory>
#include <utility>

namespace Engine {

    /**
     * @brief 형상을 한 번 변환하고 타일 격자에 나눠 담아 두었다가, 요청한 타일만 다시 만드는 빌더입니다.
     * @details 전체 빌드와 런타임 부분 재빌드가 같은 코드를 쓰도록 FNavMeshBuilder가 이 클래스로 모든 타일을 만듭니다.
     * 격자는 형상과 영역으로 정해지므로, 이미 만든 내비메시를 고치려면 같은 형상과 설정으로 만들어야 타일이 맞물립니다.
     * @ingroup Engine
     */
    class FNavTileBuilder {
    public:
        /**
         * @brief 타일 격자 좌표 하나입니다. first는 X, second는 Z(엔진의 Y 방향)입니다.
         */
        using FTileCoordinate = std::pair<int, int>;

    public:
        /**
         * @brief 변환한 형상을 해제합니다.
         */
        ~FNavTileBuilder();

        FNavTileBuilder(const FNavTileBuilder&) = delete;
        FNavTileBuilder& operator=(const FNavTileBuilder&) = delete;

    public:
        /**
         * @brief 형상을 검증하고 변환해 타일 격자를 정합니다.
         * @param Geometry 엔진 좌표(Z-up)의 삼각형 형상입니다. 영역이 있으면 그 안쪽에만 폴리곤을 만듭니다.
         * @param Settings 캐릭터 크기와 복셀 정밀도입니다.
         * @param Error 실패한 단계와 이유입니다.
         * @return 만든 빌더이며, 실패하면 nullptr입니다.
         */
        static std::unique_ptr<FNavTileBuilder> Create(const Engine::FNavGeometry& Geometry, const Engine::FNavMeshBuildSettings& Settings, Core::FString& Error);

        /**
         * @brief 타일 하나를 만듭니다.
         * @param TileX 타일의 X 격자 좌표입니다.
         * @param TileZ 타일의 Z 격자 좌표입니다.
         * @param Blockers 걸을 수 없게 막을 엔진 좌표의 회전한 상자입니다.
         * @param[out] Tile 만든 타일입니다. 걸을 수 있는 폴리곤이 없으면 데이터가 비어 있습니다.
         * @param Error 실패한 단계와 이유입니다.
         * @return 빌드를 마치면 true입니다. 폴리곤이 없는 것은 실패가 아닙니다.
         */
        bool BuildTile(int TileX, int TileZ, const Core::TArray<Engine::FNavBlockerBox>& Blockers, Engine::FNavTileData& Tile, Core::FString& Error);

        /**
         * @brief 영역의 영향이 닿는 타일을 목록에 덧붙입니다.
         * @param Region 엔진 좌표의 영역입니다.
         * @param[in,out] Tiles 이미 있는 좌표는 다시 넣지 않습니다.
         * @details 이웃 타일의 경계 여유 안에 들어오는 타일까지 포함합니다.
         */
        void CollectTiles(const FBox& Region, Core::TArray<FTileCoordinate>& Tiles) const;

        /**
         * @brief 내비메시 격자가 이 빌더의 격자와 같은지 확인합니다.
         * @param NavMesh 비교할 내비메시입니다.
         * @return 원점과 타일 크기가 같으면 true입니다.
         */
        bool MatchesGrid(const Engine::FNavMesh& NavMesh) const;

        /**
         * @brief 타일 (0, 0)의 Recast 좌표 최솟값을 반환합니다.
         * @return 세 칸의 비소유 주소입니다.
         */
        const float* GetOrigin() const;

        /**
         * @brief 타일 한 변의 길이(m)를 반환합니다.
         */
        float GetTileWidth() const;

        /**
         * @brief 마지막으로 만든 타일들 가운데 걸을 수 있는 바닥이 있던 적이 있는지 반환합니다.
         */
        bool HasFoundSurface() const;

        /**
         * @brief X 방향 타일 수를 반환합니다.
         */
        int GetTileCountX() const;

        /**
         * @brief Z 방향 타일 수를 반환합니다.
         */
        int GetTileCountZ() const;

    private:
        /**
         * @brief 빈 빌더를 구성합니다. Create로만 만듭니다.
         */
        FNavTileBuilder();

        /**
         * @brief Recast 자료형을 이 헤더에서 숨기는 내부 상태입니다.
         */
        struct FState;

    private:
        /**
         * @brief 변환한 형상과 격자 설정입니다.
         */
        std::unique_ptr<FState> mState;
    };

}
