/**
 * @file FNavMesh.cpp
 * @brief Detour 내비메시 소유의 구현입니다.
 * @ingroup Engine
 */

#include "Core/Types.h"
#include "Engine/Navigation/FNavMesh.h"

#include <recastnavigation/DetourAlloc.h>
#include <recastnavigation/DetourCommon.h>
#include <recastnavigation/DetourNavMesh.h>
#include <recastnavigation/DetourNavMeshQuery.h>
#include <recastnavigation/DetourStatus.h>

#include <algorithm>
#include <cmath>
#include <cstring>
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
         * @brief Detour 할당자로 질의 객체를 해제합니다.
         */
        struct FQueryDeleter {
            /**
             * @brief 질의 객체를 해제합니다.
             */
            void operator()(dtNavMeshQuery* Query) const {
                dtFreeNavMeshQuery(Query);
            }
        };

        /**
         * @brief 폴리곤이 아주 적어도 확보하는 탐색 노드 수입니다. Detour의 노드 해시는 너무 작은 값을 다루지 못합니다.
         */
        constexpr Uint32 MinimumSearchNodes{64};

        /**
         * @brief Detour의 노드 번호가 16비트라 넘을 수 없는 탐색 노드 수입니다.
         */
        constexpr Uint32 MaximumSearchNodes{65535};

        /**
         * @brief 발 위치를 허용 거리 안의 가장 가까운 폴리곤에 붙입니다.
         * @param[out] Reference 붙은 폴리곤입니다.
         * @param[out] Snapped Recast 좌표의 붙은 점입니다.
         * @return 허용 거리 안에 폴리곤이 있으면 true입니다.
         */
        bool SnapToMesh(const dtNavMeshQuery& Query, const dtQueryFilter& Filter, const FVector& Position, dtPolyRef& Reference, float* Snapped) {
            constexpr float Horizontal{Engine::FNavMesh::SnapHorizontalDistance};
            constexpr float Vertical{Engine::FNavMesh::SnapVerticalDistance};
            const float Center[3]{Position.x, Position.z, Position.y};
            const float HalfExtents[3]{Horizontal, Vertical, Horizontal};

            Reference = 0;

            // 찾지 못해도 성공을 반환할 수 있으므로 폴리곤 번호까지 확인합니다.
            if (dtStatusFailed(Query.findNearestPoly(Center, HalfExtents, &Filter, &Reference, Snapped)) || Reference == 0) {
                return false;
            }

            // 검색 상자는 폴리곤의 경계 상자와 겹치는지만 보므로 붙은 점의 거리를 다시 검사합니다.
            const float X{Snapped[0] - Center[0]};
            const float Z{Snapped[2] - Center[2]};

            return std::fabs(Snapped[1] - Center[1]) <= Vertical && X * X + Z * Z <= Horizontal * Horizontal;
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
     * @brief 내비메시 크기에 맞춰 한 번 만들어 두는 질의 객체와 작업 공간입니다.
     */
    struct Engine::FNavMesh::FQueryContext {
        /**
         * @brief 노드 풀을 가진 Detour 질의 객체입니다.
         */
        std::unique_ptr<dtNavMeshQuery, FQueryDeleter> mQuery{};

        /**
         * @brief 찾은 폴리곤 통로를 받는 공간입니다.
         */
        Core::TArray<dtPolyRef> mPolygons{};

        /**
         * @brief 꺾이는 점의 좌표를 받는 공간이며 점마다 세 칸입니다.
         */
        Core::TArray<float> mPoints{};
    };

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
    bool Engine::FNavMesh::SetTileData(unsigned char* Data, int DataSize, Core::FString& Error, Uint32 MaxSearchNodes) {
        std::unique_ptr<dtNavMesh, FDeleter> NavMesh{dtAllocNavMesh()};

        // DT_TILE_FREE_DATA로 초기화에 성공한 뒤에는 내비메시가 데이터를 해제합니다.
        if (NavMesh == nullptr || Data == nullptr || dtStatusFailed(NavMesh->init(Data, DataSize, DT_TILE_FREE_DATA))) {
            dtFree(Data);
            Error = "Detour could not initialize the navigation mesh";

            return false;
        }

        const Uint32 PolygonCount{static_cast<Uint32>(static_cast<const dtNavMesh&>(*NavMesh).getTile(0)->header->polyCount)};
        // 타일이 하나면 폴리곤마다 노드를 하나만 쓰므로, 폴리곤 수만큼 두면 노드가 모자라 경로가 끊기지 않습니다.
        const Uint32 NodeCount{std::clamp(MaxSearchNodes != 0 ? MaxSearchNodes : PolygonCount, MinimumSearchNodes, MaximumSearchNodes)};
        auto Context{std::make_unique<FQueryContext>()};
        Context->mQuery.reset(dtAllocNavMeshQuery());

        if (Context->mQuery == nullptr || dtStatusFailed(Context->mQuery->init(NavMesh.get(), static_cast<int>(NodeCount)))) {
            Error = "Detour could not initialize the path query";

            return false;
        }

        // 통로는 폴리곤을 반복하지 않고, 꺾이는 점은 통로의 경계마다 많아야 두 개로 잡습니다.
        Context->mPolygons.resize(PolygonCount);
        Context->mPoints.resize((static_cast<std::size_t>(PolygonCount) * 2 + 2) * 3);

        mNavMesh = std::move(NavMesh);
        mQueryContext = std::move(Context);

        return true;
    }

    /**
     * @brief 직렬화해 둔 타일 바이트를 Detour 메모리에 복사해 내비메시를 복원합니다.
     */
    bool Engine::FNavMesh::LoadTileData(std::span<const Uint8> Data, Core::FString& Error, Uint32 MaxSearchNodes) {
        if (Data.empty() || Data.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            Error = "Invalid serialized navigation mesh tile size";

            return false;
        }

        const int DataSize{static_cast<int>(Data.size())};
        auto* Copy{static_cast<unsigned char*>(dtAlloc(DataSize, DT_ALLOC_PERM))};

        if (Copy == nullptr) {
            Error = "Cannot allocate Detour navigation mesh tile memory";

            return false;
        }

        std::memcpy(Copy, Data.data(), Data.size());

        return SetTileData(Copy, DataSize, Error, MaxSearchNodes);
    }

    /**
     * @brief 현재 소유한 단일 타일의 직렬화용 원본 바이트 뷰를 반환합니다.
     */
    std::span<const Uint8> Engine::FNavMesh::GetTileData() const {
        const dtNavMesh* NavMesh{mNavMesh.get()};

        if (NavMesh == nullptr || NavMesh->getMaxTiles() <= 0) {
            return {};
        }

        const dtMeshTile* Tile{NavMesh->getTile(0)};

        if (Tile == nullptr || Tile->header == nullptr || Tile->data == nullptr || Tile->dataSize <= 0) {
            return {};
        }

        return {reinterpret_cast<const Uint8*>(Tile->data), static_cast<std::size_t>(Tile->dataSize)};
    }

    /**
     * @brief 소유한 내비메시와 질의 작업 공간을 즉시 해제합니다.
     */
    void Engine::FNavMesh::Reset() {
        mQueryContext.reset();
        mNavMesh.reset();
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

    /**
     * @brief 폴리곤 통로를 찾은 뒤 그 안의 꺾이는 점을 구합니다.
     */
    Engine::FNavPath Engine::FNavMesh::FindPath(const FVector& Start, const FVector& End) const {
        Engine::FNavPath Path{};

        if (mNavMesh == nullptr || mQueryContext == nullptr) {
            return Path;
        }

        Path.mStatus = Engine::ENavPathStatus::Failed;

        dtNavMeshQuery* Query{mQueryContext->mQuery.get()};
        Core::TArray<dtPolyRef>& Polygons{mQueryContext->mPolygons};
        Core::TArray<float>& Points{mQueryContext->mPoints};
        const int MaxPolygons{static_cast<int>(Polygons.size())};
        const int MaxPoints{static_cast<int>(Points.size() / 3)};
        dtQueryFilter Filter{};
        Filter.setIncludeFlags(WalkableFlag);
        Filter.setExcludeFlags(0);

        dtPolyRef StartPolygon{};
        dtPolyRef EndPolygon{};
        float StartPoint[3]{};
        float EndPoint[3]{};

        if (!SnapToMesh(*Query, Filter, Start, StartPolygon, StartPoint)) {
            Path.mStatus = Engine::ENavPathStatus::StartOffMesh;

            return Path;
        }

        if (!SnapToMesh(*Query, Filter, End, EndPolygon, EndPoint)) {
            Path.mStatus = Engine::ENavPathStatus::EndOffMesh;

            return Path;
        }

        int PolygonCount{};
        const dtStatus SearchStatus{Query->findPath(StartPolygon, EndPolygon, StartPoint, EndPoint, &Filter, Polygons.data(), &PolygonCount, MaxPolygons)};

        if (dtStatusFailed(SearchStatus) || PolygonCount <= 0) {
            return Path;
        }

        // 도착할 수 없어도 findPath는 성공하므로 마지막 폴리곤으로 도달 여부를 판단합니다.
        const bool Reached{Polygons[PolygonCount - 1] == EndPolygon};

        if (!Reached) {
            float Clamped[3]{};

            if (dtStatusFailed(Query->closestPointOnPoly(Polygons[PolygonCount - 1], EndPoint, Clamped, nullptr))) {
                return Path;
            }

            dtVcopy(EndPoint, Clamped);
        }

        int PointCount{};
        // 모든 폴리곤 경계에서 점을 받아야 경사로와 계단에서 선이 지면 높이를 따라갑니다.
        const dtStatus Status{Query->findStraightPath(StartPoint, EndPoint, Polygons.data(), PolygonCount, Points.data(), nullptr, nullptr, &PointCount, MaxPoints, DT_STRAIGHTPATH_ALL_CROSSINGS)};

        if (dtStatusFailed(Status) || PointCount <= 0) {
            return Path;
        }

        for (int Index{}; Index < PointCount; ++Index) {
            Path.mPoints.push_back(ToEngine(&Points[Index * 3]));
        }

        Path.mStatus = Reached && !dtStatusDetail(Status, DT_BUFFER_TOO_SMALL) ? Engine::ENavPathStatus::Complete : Engine::ENavPathStatus::Partial;
        // 길이 없는 것과 한도 때문에 덜 찾은 것은 둘 다 Partial이므로 구별해 알립니다.
        Path.mSearchLimitReached = Path.mStatus == Engine::ENavPathStatus::Partial && (dtStatusDetail(SearchStatus, DT_OUT_OF_NODES) || dtStatusDetail(SearchStatus, DT_BUFFER_TOO_SMALL) || dtStatusDetail(Status, DT_BUFFER_TOO_SMALL));

        return Path;
    }

}
