/**
 * @file FNavMesh.cpp
 * @brief Detour 내비메시 소유의 구현입니다.
 * @ingroup Engine
 */

#include "Core/Types.h"
#include "Engine/Navigation/FNavMesh.h"

#include <recastnavigation/DetourAlloc.h>
#include <recastnavigation/DetourNavMesh.h>
#include <recastnavigation/DetourStatus.h>

#include <utility>

namespace Engine {

    /**
     * @brief Detour 할당자로 내비메시를 해제합니다.
     */
    void Engine::FNavMesh::FDeleter::operator()(dtNavMesh* NavMesh) const {
        dtFreeNavMesh(NavMesh);
    }

    /**
     * @brief 비어 있는 내비메시를 구성합니다.
     */
    Engine::FNavMesh::FNavMesh() = default;

    /**
     * @brief 소유한 내비메시를 해제합니다.
     */
    Engine::FNavMesh::~FNavMesh() = default;

    /**
     * @brief 소유권을 옮겨 구성합니다.
     */
    Engine::FNavMesh::FNavMesh(FNavMesh&&) noexcept = default;

    /**
     * @brief 소유권을 옮겨 대입합니다.
     */
    Engine::FNavMesh& Engine::FNavMesh::operator=(FNavMesh&&) noexcept = default;

    /**
     * @brief 타일 데이터로 내비메시를 교체합니다.
     */
    bool Engine::FNavMesh::SetTileData(unsigned char* Data, int DataSize, Core::FString& Error) {
        std::unique_ptr<dtNavMesh, FDeleter> NavMesh{dtAllocNavMesh()};

        // DT_TILE_FREE_DATA로 초기화에 성공한 뒤에는 내비메시가 데이터를 해제합니다.
        if (NavMesh == nullptr || Data == nullptr || dtStatusFailed(NavMesh->init(Data, DataSize, DT_TILE_FREE_DATA))) {
            dtFree(Data);
            Error = "Detour could not initialize the navigation mesh";

            return false;
        }

        mNavMesh = std::move(NavMesh);

        return true;
    }

    /**
     * @brief 내비메시가 있는지 반환합니다.
     */
    bool Engine::FNavMesh::IsValid() const {
        return mNavMesh != nullptr;
    }

    /**
     * @brief 모든 타일의 폴리곤 수를 더합니다.
     */
    Uint32 Engine::FNavMesh::GetPolygonCount() const {
        const dtNavMesh* NavMesh{mNavMesh.get()};
        Uint32 Count{};

        if (NavMesh == nullptr) {
            return Count;
        }

        for (int Index{}; Index < NavMesh->getMaxTiles(); ++Index) {
            const dtMeshTile* Tile{NavMesh->getTile(Index)};

            if (Tile != nullptr && Tile->header != nullptr) {
                Count += static_cast<Uint32>(Tile->header->polyCount);
            }
        }

        return Count;
    }

    /**
     * @brief Detour 내비메시를 반환합니다.
     */
    const dtNavMesh* Engine::FNavMesh::GetDetourNavMesh() const {
        return mNavMesh.get();
    }

}
