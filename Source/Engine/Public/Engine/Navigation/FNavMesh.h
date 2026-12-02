/**
 * @file FNavMesh.h
 * @brief 빌드한 Detour 내비메시를 소유합니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Types.h"
#include "Engine/Navigation/FNavMeshDebugGeometry.h"
#include "Engine/Navigation/FNavPath.h"

#include <memory>

class dtNavMesh;

namespace Core {
    class FArchive;
}

namespace Engine {

    /**
     * @brief dtCreateNavMeshData가 만든 타일 하나의 데이터입니다.
     * @ingroup Engine
     */
    struct FNavTileData {
        /**
         * @brief Detour 할당자로 데이터를 해제합니다.
         */
        struct FDeleter {
            /**
             * @brief 데이터를 해제합니다.
             */
            void operator()(unsigned char* Data) const;
        };

        /**
         * @brief 타일 격자 좌표를 머리말에 담은 데이터입니다.
         */
        std::unique_ptr<unsigned char, FDeleter> mData{};

        /**
         * @brief 데이터의 바이트 크기입니다.
         */
        int mSize{};
    };

    /**
     * @brief 여러 타일로 이루어진 dtNavMesh의 소유자입니다.
     * @details 내부 좌표는 Recast의 Y-up이며, 엔진 좌표 (x, y, z)는 (x, z, y)에 대응합니다.
     * @ingroup Engine
     */
    class FNavMesh {
    public:
        /**
         * @brief 걸을 수 있는 폴리곤에 지정하는 플래그입니다. 경로 질의의 포함 플래그에 있어야 합니다.
         */
        static constexpr unsigned short WalkableFlag{1};

        /**
         * @brief 길찾기 점을 내비메시에 붙일 때 허용하는 수평 거리(m)입니다.
         */
        static constexpr float SnapHorizontalDistance{1.0f};

        /**
         * @brief 길찾기 점을 내비메시에 붙일 때 허용하는 높이 차(m)입니다.
         * @details 다른 층에 붙지 않게 작게 잡되, 계단에서 내비메시가 바닥과 어긋나는 만큼은 허용합니다.
         */
        static constexpr float SnapVerticalDistance{0.5f};

    public:
        /**
         * @brief 비어 있는 내비메시를 구성합니다.
         */
        FNavMesh();

        /**
         * @brief 소유한 내비메시를 해제합니다.
         */
        ~FNavMesh();

        /**
         * @brief 소유권을 옮겨 구성합니다.
         */
        FNavMesh(FNavMesh&&) noexcept;

        /**
         * @brief 소유권을 옮겨 대입합니다.
         */
        FNavMesh& operator=(FNavMesh&&) noexcept;

        FNavMesh(const FNavMesh&) = delete;
        FNavMesh& operator=(const FNavMesh&) = delete;

    public:
        /**
         * @brief 타일들로 내비메시를 교체합니다.
         * @param Origin Recast 좌표의 타일 (0, 0) 최솟값이며 세 칸입니다.
         * @param TileWidth 타일 한 변의 길이(m)입니다.
         * @param Tiles 타일 데이터이며, 성공 여부와 관계없이 소유권을 가져갑니다.
         * @param Error 실패한 이유입니다.
         * @param MaxSearchNodes 길찾기 한 번이 방문할 수 있는 노드 수입니다. 0이면 내비메시 크기에 맞춥니다.
         * @return 성공하면 true입니다. 실패하면 기존 내비메시를 유지합니다.
         */
        bool SetTiles(const float* Origin, float TileWidth, Core::TArray<Engine::FNavTileData> Tiles, Core::FString& Error, Uint32 MaxSearchNodes = 0);

        /**
         * @brief 타일 데이터와 탐색 설정을 저장하거나 불러옵니다.
         * @param[in,out] Archive 모드에 따라 값을 읽거나 쓸 아카이브입니다.
         * @details 불러온 데이터를 쓸 수 없으면 비어 있는 상태가 되며 아카이브에 오류를 남기지 않아 씬은 계속 열립니다.
         */
        void Serialize(Core::FArchive& Archive);

        /**
         * @brief 내비메시가 있는지 반환합니다.
         * @return 빌드한 내비메시가 있으면 true입니다.
         */
        bool IsValid() const;

        /**
         * @brief 전체 폴리곤 수를 반환합니다.
         * @return 내비메시가 없으면 0입니다.
         */
        Uint32 GetPolygonCount() const;

        /**
         * @brief Detour 내비메시를 반환합니다.
         * @return 비소유 주소이며, 없으면 nullptr입니다.
         */
        const dtNavMesh* GetDetourNavMesh() const;

        /**
         * @brief 화면에 표시할 면과 폴리곤 변을 만듭니다.
         * @return 엔진 좌표의 도형이며, 내비메시가 없으면 비어 있습니다.
         * @note 호출할 때마다 새로 만들므로 매 프레임 호출하지 말고 결과를 보관해 사용합니다.
         */
        Engine::FNavMeshDebugGeometry GetDebugGeometry() const;

        /**
         * @brief 두 발 위치 사이의 경로를 구합니다.
         * @param Start 엔진 좌표의 출발 발 위치입니다.
         * @param End 엔진 좌표의 도착 발 위치입니다.
         * @return 상태와 경로점입니다. 도착점에 닿지 못하면 Partial과 가장 가까운 곳까지의 경로입니다.
         * @note 질의 객체와 작업 공간을 재사용하므로 같은 객체를 여러 스레드에서 동시에 호출할 수 없습니다.
         */
        Engine::FNavPath FindPath(const FVector& Start, const FVector& End) const;

    private:
        /**
         * @brief Detour 할당자로 내비메시를 해제합니다.
         */
        struct FDeleter {
            /**
             * @brief 내비메시를 해제합니다.
             */
            void operator()(dtNavMesh* NavMesh) const;
        };

        /**
         * @brief 내비메시 크기에 맞춰 한 번 만들어 두는 질의 객체와 작업 공간입니다.
         */
        struct FQueryContext;

    private:
        /**
         * @brief 소유한 Detour 내비메시입니다.
         */
        std::unique_ptr<dtNavMesh, FDeleter> mNavMesh{};

        /**
         * @brief mNavMesh를 가리키는 길찾기 작업 공간이며, 내비메시와 함께 교체합니다.
         */
        std::unique_ptr<FQueryContext> mQueryContext;

        /**
         * @brief SetTiles에 지정한 탐색 노드 수이며, 저장한 뒤 같은 설정으로 되살리는 데 씁니다.
         */
        Uint32 mMaxSearchNodes{};
    };

}
