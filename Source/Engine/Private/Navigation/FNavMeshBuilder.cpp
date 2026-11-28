/**
 * @file FNavMeshBuilder.cpp
 * @brief Recast 빌드 파이프라인의 구현입니다.
 * @ingroup Engine
 */

#include "Core/Types.h"
#include "Engine/Navigation/FNavMeshBuilder.h"
#include "Core/Literals/AngleFunctions.h"

#include <recastnavigation/DetourNavMesh.h>
#include <recastnavigation/DetourNavMeshBuilder.h>
#include <recastnavigation/Recast.h>

#include <cmath>
#include <limits>
#include <memory>
#include <utility>

namespace Engine {

    /**
     * @brief 이 파일에서만 쓰는 Recast 중간 결과의 소유 형식과 한도입니다.
     */
    namespace {
        /**
         * @brief 한 번에 빌드할 수 있는 수평 격자의 최대 칸 수입니다. 이보다 크면 메모리와 시간이 과도합니다.
         */
        constexpr Uint64 MaximumGridCells{4096ULL * 4096ULL};

        /**
         * @brief 높이 방향으로 표현할 수 있는 최대 복셀 수입니다.
         */
        constexpr float MaximumHeightCells{static_cast<float>(RC_SPAN_MAX_HEIGHT)};

        /**
         * @brief 길이를 복셀 수로 바꿀 때 부동소수점 오차로 한 칸이 늘거나 줄지 않게 하는 여유입니다.
         */
        constexpr float VoxelTolerance{0.001f};

        /**
         * @brief Recast 객체를 대응하는 해제 함수로 지우는 삭제자입니다.
         */
        template <auto Free>
        struct TRecastDeleter {
            /**
             * @brief 객체를 해제합니다.
             */
            template <typename T>
            void operator()(T* Object) const {
                Free(Object);
            }
        };

        using FHeightfieldPointer = std::unique_ptr<rcHeightfield, TRecastDeleter<&rcFreeHeightField>>;
        using FCompactPointer = std::unique_ptr<rcCompactHeightfield, TRecastDeleter<&rcFreeCompactHeightfield>>;
        using FContourPointer = std::unique_ptr<rcContourSet, TRecastDeleter<&rcFreeContourSet>>;
        using FPolyMeshPointer = std::unique_ptr<rcPolyMesh, TRecastDeleter<&rcFreePolyMesh>>;
        using FDetailPointer = std::unique_ptr<rcPolyMeshDetail, TRecastDeleter<&rcFreePolyMeshDetail>>;
    }

    /**
     * @brief 복셀화, 필터링, 영역 분할, 폴리곤 생성을 거쳐 Detour 내비메시를 만듭니다.
     */
    bool Engine::FNavMeshBuilder::Build(const Engine::FNavGeometry& Geometry, const Engine::FNavMeshBuildSettings& Settings, Engine::FNavMesh& NavMesh, Core::FString& Error) {
        Error.clear();

        const float CellSize{Settings.mCellSize.GetBase()};
        const float CellHeight{Settings.mCellHeight.GetBase()};
        const float AgentRadius{Settings.mAgentRadius.GetBase()};
        const float AgentHeight{Settings.mAgentHeight.GetBase()};
        const float AgentClimb{Settings.mAgentMaxClimb.GetBase()};
        const float MaxSlope{Core::Math::ToDegrees(Settings.mAgentMaxSlope)};

        if (!std::isfinite(CellSize) || CellSize <= 0.0f || !std::isfinite(CellHeight) || CellHeight <= 0.0f || !std::isfinite(AgentRadius) || AgentRadius < 0.0f || !std::isfinite(AgentHeight) || AgentHeight <= 0.0f || !std::isfinite(AgentClimb) || AgentClimb < 0.0f || !std::isfinite(MaxSlope) || MaxSlope < 0.0f || MaxSlope >= 90.0f) {
            Error = "Invalid navigation mesh build settings";

            return false;
        }

        const std::size_t VertexCount{Geometry.mPositions.size()};
        const std::size_t TriangleCount{Geometry.mIndices.size() / 3};
        constexpr std::size_t MaximumCount{static_cast<std::size_t>(std::numeric_limits<int>::max()) / 3};

        if (VertexCount == 0 || TriangleCount == 0 || Geometry.mIndices.size() % 3 != 0) {
            Error = "There is no geometry to build from";

            return false;
        }

        if (VertexCount > MaximumCount || TriangleCount > MaximumCount) {
            Error = "The geometry has too many vertices or triangles";

            return false;
        }

        // 엔진은 Z-up, Recast는 Y-up이므로 y와 z를 맞바꿉니다. 이 교환은 좌우를 뒤집으므로 삼각형 순서도 바꿔야 바닥 법선이 +Y가 됩니다.
        Core::TArray<float> Vertices{};
        Vertices.reserve(VertexCount * 3);

        for (const FVector& Position : Geometry.mPositions) {
            if (!Position.IsFinite()) {
                Error = "The geometry has a non-finite vertex";

                return false;
            }

            Vertices.insert(Vertices.end(), {Position.x, Position.z, Position.y});
        }

        Core::TArray<int> Triangles{};
        Triangles.reserve(TriangleCount * 3);

        for (std::size_t Triangle{}; Triangle < TriangleCount * 3; Triangle += 3) {
            const Uint32 First{Geometry.mIndices[Triangle]};
            const Uint32 Second{Geometry.mIndices[Triangle + 1]};
            const Uint32 Third{Geometry.mIndices[Triangle + 2]};

            if (First >= VertexCount || Second >= VertexCount || Third >= VertexCount) {
                Error = "The geometry has an index out of range";

                return false;
            }

            Triangles.insert(Triangles.end(), {static_cast<int>(First), static_cast<int>(Third), static_cast<int>(Second)});
        }

        const int VertexTotal{static_cast<int>(VertexCount)};
        const int TriangleTotal{static_cast<int>(TriangleCount)};
        float Minimum[3]{};
        float Maximum[3]{};

        rcCalcBounds(Vertices.data(), VertexTotal, Minimum, Maximum);

        const float WidthCells{(Maximum[0] - Minimum[0]) / CellSize};
        const float DepthCells{(Maximum[2] - Minimum[2]) / CellSize};
        const float HeightCells{(Maximum[1] - Minimum[1]) / CellHeight};

        if (WidthCells >= 65535.0f || DepthCells >= 65535.0f || HeightCells >= MaximumHeightCells) {
            Error = "The geometry is too large for the cell size";

            return false;
        }

        int GridWidth{};
        int GridDepth{};

        rcCalcGridSize(Minimum, Maximum, CellSize, &GridWidth, &GridDepth);

        if (GridWidth <= 0 || GridDepth <= 0 || static_cast<Uint64>(GridWidth) * static_cast<Uint64>(GridDepth) > MaximumGridCells) {
            Error = "The geometry is too small or too large for the cell size";

            return false;
        }

        const int WalkableHeight{static_cast<int>(std::ceil(AgentHeight / CellHeight - VoxelTolerance))};
        const int WalkableClimb{static_cast<int>(std::floor(AgentClimb / CellHeight + VoxelTolerance))};
        const int WalkableRadius{static_cast<int>(std::ceil(AgentRadius / CellSize - VoxelTolerance))};
        const auto Fail{[&Error](const char* Stage) {
            Error = Core::FString{"Recast failed to "} + Stage;

            return false;
        }};
        rcContext Context{false};

        // 1. 삼각형을 복셀로 바꾸고 경사가 완만한 삼각형만 걸을 수 있는 면으로 표시합니다.
        FHeightfieldPointer Heightfield{rcAllocHeightfield()};

        if (Heightfield == nullptr || !rcCreateHeightfield(&Context, *Heightfield, GridWidth, GridDepth, Minimum, Maximum, CellSize, CellHeight)) {
            return Fail("create the heightfield");
        }

        Core::TArray<unsigned char> Areas(TriangleCount, static_cast<unsigned char>(RC_NULL_AREA));

        rcMarkWalkableTriangles(&Context, MaxSlope, Vertices.data(), VertexTotal, Triangles.data(), TriangleTotal, Areas.data());

        if (!rcRasterizeTriangles(&Context, Vertices.data(), VertexTotal, Triangles.data(), Areas.data(), TriangleTotal, *Heightfield, WalkableClimb)) {
            return Fail("rasterize the triangles");
        }

        // 2. 낮은 턱은 살리고, 낭떠러지와 천장이 낮은 곳은 걸을 수 없게 만듭니다.
        rcFilterLowHangingWalkableObstacles(&Context, WalkableClimb, *Heightfield);
        rcFilterLedgeSpans(&Context, WalkableHeight, WalkableClimb, *Heightfield);
        rcFilterWalkableLowHeightSpans(&Context, WalkableHeight, *Heightfield);

        // 3. 빈 공간 표현으로 바꾼 뒤 캐릭터 반지름만큼 깎고 영역을 나눕니다.
        FCompactPointer Compact{rcAllocCompactHeightfield()};

        if (Compact == nullptr || !rcBuildCompactHeightfield(&Context, WalkableHeight, WalkableClimb, *Heightfield, *Compact)) {
            return Fail("build the compact heightfield");
        }

        Heightfield.reset();

        if (!rcErodeWalkableArea(&Context, WalkableRadius, *Compact)) {
            return Fail("erode the walkable area");
        }

        constexpr int MinimumRegionArea{8 * 8};
        constexpr int MergeRegionArea{20 * 20};

        if (!rcBuildDistanceField(&Context, *Compact) || !rcBuildRegions(&Context, *Compact, 0, MinimumRegionArea, MergeRegionArea)) {
            return Fail("partition the regions");
        }

        // 4. 영역의 외곽선을 단순화해 볼록 폴리곤과 높이 보정용 삼각형을 만듭니다.
        constexpr float MaximumEdgeError{1.3f};
        constexpr float MaximumEdgeLength{12.0f};

        FContourPointer Contours{rcAllocContourSet()};

        if (Contours == nullptr || !rcBuildContours(&Context, *Compact, MaximumEdgeError, static_cast<int>(MaximumEdgeLength / CellSize), *Contours)) {
            return Fail("build the contours");
        }

        FPolyMeshPointer PolyMesh{rcAllocPolyMesh()};

        if (PolyMesh == nullptr || !rcBuildPolyMesh(&Context, *Contours, DT_VERTS_PER_POLYGON, *PolyMesh)) {
            return Fail("build the polygon mesh");
        }

        if (PolyMesh->npolys == 0) {
            Error = "No walkable polygon was found";

            return false;
        }

        FDetailPointer Detail{rcAllocPolyMeshDetail()};

        if (Detail == nullptr || !rcBuildPolyMeshDetail(&Context, *PolyMesh, *Compact, CellSize * 6.0f, CellHeight, *Detail)) {
            return Fail("build the detail mesh");
        }

        // 플래그가 0인 폴리곤은 경로 질의에서 모두 제외되므로 걸을 수 있는 폴리곤에 플래그를 지정합니다.
        for (int Index{}; Index < PolyMesh->npolys; ++Index) {
            PolyMesh->flags[Index] = PolyMesh->areas[Index] != RC_NULL_AREA ? Engine::FNavMesh::WalkableFlag : 0;
        }

        // 5. Recast 결과를 Detour 타일 데이터로 변환합니다.
        dtNavMeshCreateParams Parameters{};
        Parameters.verts = PolyMesh->verts;
        Parameters.vertCount = PolyMesh->nverts;
        Parameters.polys = PolyMesh->polys;
        Parameters.polyFlags = PolyMesh->flags;
        Parameters.polyAreas = PolyMesh->areas;
        Parameters.polyCount = PolyMesh->npolys;
        Parameters.nvp = PolyMesh->nvp;
        Parameters.detailMeshes = Detail->meshes;
        Parameters.detailVerts = Detail->verts;
        Parameters.detailVertsCount = Detail->nverts;
        Parameters.detailTris = Detail->tris;
        Parameters.detailTriCount = Detail->ntris;
        Parameters.walkableHeight = AgentHeight;
        Parameters.walkableRadius = AgentRadius;
        Parameters.walkableClimb = AgentClimb;
        Parameters.cs = CellSize;
        Parameters.ch = CellHeight;
        Parameters.buildBvTree = true;
        rcVcopy(Parameters.bmin, PolyMesh->bmin);
        rcVcopy(Parameters.bmax, PolyMesh->bmax);

        unsigned char* Data{};
        int DataSize{};

        if (!dtCreateNavMeshData(&Parameters, &Data, &DataSize)) {
            Error = "Detour could not create the navigation mesh data";

            return false;
        }

        Engine::FNavMesh Result{};

        if (!Result.SetTileData(Data, DataSize, Error)) {
            return false;
        }

        NavMesh = std::move(Result);

        return true;
    }

}
