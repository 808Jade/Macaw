/**
 * @file FNavMeshBuilder.cpp
 * @brief 타일 빌더로 내비메시 전체를 만드는 구현입니다.
 * @ingroup Engine
 */

#include "Core/Types.h"
#include "Engine/Navigation/FNavMeshBuilder.h"
#include "Engine/Navigation/FNavTileBuilder.h"

#include <memory>
#include <utility>

namespace Engine {

    /**
     * @brief 모든 타일을 만들어 Detour 내비메시로 묶습니다.
     */
    bool Engine::FNavMeshBuilder::Build(const Engine::FNavGeometry& Geometry, const Engine::FNavMeshBuildSettings& Settings, Engine::FNavMesh& NavMesh, Core::FString& Error) {
        std::unique_ptr<Engine::FNavTileBuilder> Builder{Engine::FNavTileBuilder::Create(Geometry, Settings, Error)};

        if (Builder == nullptr) {
            return false;
        }

        Core::TArray<Engine::FNavTileData> Tiles{};

        for (int TileZ{}; TileZ < Builder->GetTileCountZ(); ++TileZ) {
            for (int TileX{}; TileX < Builder->GetTileCountX(); ++TileX) {
                Engine::FNavTileData Tile{};

                if (!Builder->BuildTile(TileX, TileZ, Geometry.mModifiers, Tile, Error)) {
                    return false;
                }

                if (Tile.mData != nullptr) {
                    Tiles.push_back(std::move(Tile));
                }
            }
        }

        if (Tiles.empty()) {
            Error = !Geometry.mBounds.empty() && !Builder->HasFoundSurface() ? "No walkable surface was found inside the navigation bounds volumes" : "No walkable polygon was found";

            return false;
        }

        Engine::FNavMesh Result{};

        if (!Result.SetTiles(Builder->GetOrigin(), Builder->GetTileWidth(), std::move(Tiles), Error, Settings.mMaxSearchNodes)) {
            return false;
        }

        Result.SetBuildSettings(Settings);
        NavMesh = std::move(Result);

        return true;
    }

}
