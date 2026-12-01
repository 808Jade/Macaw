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

#include <algorithm>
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

        /**
         * @brief 수평 격자를 영역들을 감싸는 범위로 줄입니다.
         * @param Areas 엔진 좌표의 영역이며 하나 이상이어야 합니다.
         * @param Border 영역 바깥에 남길 수평 여유입니다.
         * @param CellSize 원래 격자의 칸 경계에 맞추기 위한 복셀 크기입니다.
         * @param[in,out] Minimum Recast 좌표의 격자 최솟값입니다.
         * @param[in,out] Maximum Recast 좌표의 격자 최댓값입니다.
         * @return 형상의 범위와 영역이 수평으로 겹치면 true입니다.
         */
        bool ClipToAreas(const Core::TArray<FBox>& Areas, float Border, float CellSize, float* Minimum, float* Maximum) {
            FVector Lower{Areas.front().mMinimum};
            FVector Upper{Areas.front().mMaximum};

            for (const FBox& Area : Areas) {
                Lower = {std::min(Lower.x, Area.mMinimum.x), std::min(Lower.y, Area.mMinimum.y), 0.0f};
                Upper = {std::max(Upper.x, Area.mMaximum.x), std::max(Upper.y, Area.mMaximum.y), 0.0f};
            }

            // 엔진의 x와 y가 Recast의 x(0번)와 z(2번)입니다.
            const float AreaMinimum[3]{Lower.x, 0.0f, Lower.y};
            const float AreaMaximum[3]{Upper.x, 0.0f, Upper.y};

            for (const int Axis : {0, 2}) {
                // 시작점을 원래 격자의 칸 경계에 두어야 영역을 써도 복셀화 결과가 달라지지 않습니다.
                const float Skipped{std::floor((AreaMinimum[Axis] - Border - Minimum[Axis]) / CellSize)};

                Minimum[Axis] += std::max(Skipped, 0.0f) * CellSize;
                Maximum[Axis] = std::min(Maximum[Axis], AreaMaximum[Axis] + Border);

                if (!(Minimum[Axis] < Maximum[Axis])) {
                    return false;
                }
            }

            return true;
        }

        /**
         * @brief 어느 영역에도 들어 있지 않은 바닥을 걸을 수 없게 만듭니다.
         * @param Areas 엔진 좌표의 영역입니다.
         * @param Compact 걸을 수 있는 영역을 지울 격자입니다.
         */
        void ClearOutsideAreas(const Core::TArray<FBox>& Areas, rcCompactHeightfield& Compact) {
            for (int Z{}; Z < Compact.height; ++Z) {
                for (int X{}; X < Compact.width; ++X) {
                    const rcCompactCell& Cell{Compact.cells[X + Z * Compact.width]};
                    const float CenterX{Compact.bmin[0] + (static_cast<float>(X) + 0.5f) * Compact.cs};
                    const float CenterY{Compact.bmin[2] + (static_cast<float>(Z) + 0.5f) * Compact.cs};

                    for (Uint32 Index{Cell.index}; Index < Cell.index + Cell.count; ++Index) {
                        const float Floor{Compact.bmin[1] + static_cast<float>(Compact.spans[Index].y) * Compact.ch};
                        // 복셀의 윗면은 실제 지면보다 한 칸까지 높을 수 있으므로 위아래로 한 칸의 여유를 둡니다.
                        const bool Inside{std::ranges::any_of(Areas, [&](const FBox& Area) {
                            return CenterX >= Area.mMinimum.x && CenterX <= Area.mMaximum.x && CenterY >= Area.mMinimum.y && CenterY <= Area.mMaximum.y && Floor >= Area.mMinimum.z - Compact.ch && Floor <= Area.mMaximum.z + Compact.ch;
                        })};

                        if (!Inside) {
                            Compact.areas[Index] = RC_NULL_AREA;
                        }
                    }
                }
            }
        }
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

        const bool Bounded{!Geometry.mBounds.empty()};
        const int WalkableRadius{static_cast<int>(std::ceil(AgentRadius / CellSize - VoxelTolerance))};

        // 격자 끝은 낭떠러지로 처리되고 반지름만큼 깎이므로, 그 영향이 영역 안에 닿지 않는 여유를 둡니다.
        // 높이는 줄이지 않습니다. 영역보다 위에 있는 천장도 아래의 통과 가능 여부를 정하기 때문입니다.
        if (Bounded && !ClipToAreas(Geometry.mBounds, static_cast<float>(WalkableRadius + 2) * CellSize, CellSize, Minimum, Maximum)) {
            Error = "There is no geometry inside the navigation bounds volumes";

            return false;
        }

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

        // 깎은 뒤에 지워야 영역의 경계가 벽처럼 취급되지 않고 내비메시가 경계까지 이어집니다.
        if (Bounded) {
            ClearOutsideAreas(Geometry.mBounds, *Compact);

            if (std::ranges::all_of(Compact->areas, Compact->areas + Compact->spanCount, [](unsigned char Area) { return Area == RC_NULL_AREA; })) {
                Error = "No walkable surface was found inside the navigation bounds volumes";

                return false;
            }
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

        if (!Result.SetTileData(Data, DataSize, Error, Settings.mMaxSearchNodes)) {
            return false;
        }

        NavMesh = std::move(Result);

        return true;
    }

}
