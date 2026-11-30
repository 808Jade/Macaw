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

#include <cmath>
#include <limits>
#include <utility>

namespace Engine {

    namespace {

        /**
         * @brief Recast 좌표 (x, 높이, z)를 엔진 좌표 (x, y, 높이)로 바꿉니다.
         */
        FVector ToEngine(const float* Position) {
            return FVector{Position[0], Position[2], Position[1]};
        }

        /**
         * @brief 점과 선분 사이의 수평 거리 제곱을 반환합니다.
         */
        float DistanceSquared2D(const float* Point, const float* Start, const float* End) {
            const float EdgeX{End[0] - Start[0]};
            const float EdgeZ{End[2] - Start[2]};
            const float LengthSquared{EdgeX * EdgeX + EdgeZ * EdgeZ};
            float Alpha{LengthSquared > 0.0f ? ((Point[0] - Start[0]) * EdgeX + (Point[2] - Start[2]) * EdgeZ) / LengthSquared : 0.0f};

            Alpha = std::fmin(std::fmax(Alpha, 0.0f), 1.0f);

            const float X{Start[0] + EdgeX * Alpha - Point[0]};
            const float Z{Start[2] + EdgeZ * Alpha - Point[2]};

            return X * X + Z * Z;
        }

        /**
         * @brief detail 변이 놓인 폴리곤 변의 번호를 찾습니다. 없으면 -1입니다.
         */
        int FindPolyEdge(const dtMeshTile& Tile, const dtPoly& Poly, const float* Start, const float* End) {
            // detail 정점은 외곽 변 위에서 만들어지므로 부동소수점 오차만 허용합니다.
            constexpr float Tolerance{0.01f * 0.01f};
            int Result{-1};
            float Closest{std::numeric_limits<float>::max()};

            for (int Edge{}; Edge < Poly.vertCount; ++Edge) {
                const float* A{&Tile.verts[Poly.verts[Edge] * 3]};
                const float* B{&Tile.verts[Poly.verts[(Edge + 1) % Poly.vertCount] * 3]};
                const float StartDistance{DistanceSquared2D(Start, A, B)};
                const float EndDistance{DistanceSquared2D(End, A, B)};

                if (StartDistance <= Tolerance && EndDistance <= Tolerance && StartDistance + EndDistance < Closest) {
                    Closest = StartDistance + EndDistance;
                    Result = Edge;
                }
            }

            return Result;
        }

    }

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

    /**
     * @brief 모든 폴리곤의 detail 삼각형과 변을 표시용 도형으로 만듭니다.
     */
    Engine::FNavMeshDebugGeometry Engine::FNavMesh::GetDebugGeometry() const {
        const dtNavMesh* NavMesh{mNavMesh.get()};
        Engine::FNavMeshDebugGeometry Geometry{};

        if (NavMesh == nullptr) {
            return Geometry;
        }

        for (int TileIndex{}; TileIndex < NavMesh->getMaxTiles(); ++TileIndex) {
            const dtMeshTile* Tile{NavMesh->getTile(TileIndex)};

            if (Tile == nullptr || Tile->header == nullptr) {
                continue;
            }

            for (int PolyIndex{}; PolyIndex < Tile->header->polyCount; ++PolyIndex) {
                const dtPoly& Poly{Tile->polys[PolyIndex]};

                if (Poly.getType() == DT_POLYTYPE_OFFMESH_CONNECTION) {
                    continue;
                }

                const dtPolyDetail& Detail{Tile->detailMeshes[PolyIndex]};

                for (int TriangleIndex{}; TriangleIndex < Detail.triCount; ++TriangleIndex) {
                    const unsigned char* Triangle{&Tile->detailTris[(Detail.triBase + TriangleIndex) * 4]};
                    const float* Vertices[3]{};

                    // detail 인덱스는 폴리곤 꼭짓점이 먼저이고, 그다음이 높이 보정용 추가 정점입니다.
                    for (int Corner{}; Corner < 3; ++Corner) {
                        Vertices[Corner] = Triangle[Corner] < Poly.vertCount
                            ? &Tile->verts[Poly.verts[Triangle[Corner]] * 3]
                            : &Tile->detailVerts[(Detail.vertBase + Triangle[Corner] - Poly.vertCount) * 3];
                        Geometry.mTriangles.push_back(ToEngine(Vertices[Corner]));
                    }

                    for (int Edge{}; Edge < 3; ++Edge) {
                        // 폴리곤 외곽에 놓인 detail 변만 사용하면 선이 지면의 높이를 따라갑니다.
                        if ((dtGetDetailTriEdgeFlags(Triangle[3], Edge) & DT_DETAIL_EDGE_BOUNDARY) == 0) {
                            continue;
                        }

                        const float* Start{Vertices[Edge]};
                        const float* End{Vertices[(Edge + 1) % 3]};
                        const int PolyEdge{FindPolyEdge(*Tile, Poly, Start, End)};

                        if (PolyEdge < 0) {
                            continue;
                        }

                        Core::TArray<FVector>& Edges{Poly.neis[PolyEdge] == 0 ? Geometry.mBoundaryEdges : Geometry.mInnerEdges};

                        Edges.push_back(ToEngine(Start));
                        Edges.push_back(ToEngine(End));
                    }
                }
            }
        }

        return Geometry;
    }

}
