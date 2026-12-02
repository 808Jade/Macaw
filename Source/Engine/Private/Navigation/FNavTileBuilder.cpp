/**
 * @file FNavTileBuilder.cpp
 * @brief 내비메시 타일 단위 Recast 빌드의 구현입니다.
 * @ingroup Engine
 */

#include "Core/Types.h"
#include "Engine/Navigation/FNavTileBuilder.h"
#include "Core/Literals/AngleFunctions.h"

#include <recastnavigation/DetourNavMesh.h>
#include <recastnavigation/DetourNavMeshBuilder.h>
#include <recastnavigation/Recast.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <utility>

namespace Engine {

    /**
     * @brief 이 파일에서만 쓰는 Recast 중간 결과의 소유 형식과 한도입니다.
     */
    namespace {
        /**
         * @brief 한 번에 빌드할 수 있는 최대 타일 수입니다. 이보다 많으면 시간이 과도하고 폴리곤 번호가 모자랍니다.
         */
        constexpr Uint64 MaximumTiles{1ULL << 14};

        /**
         * @brief 타일 한 변의 최소와 최대 복셀 수입니다.
         */
        constexpr Uint32 MinimumTileSize{16};
        constexpr Uint32 MaximumTileSize{1024};

        /**
         * @brief 높이 방향으로 표현할 수 있는 최대 복셀 수입니다.
         */
        constexpr float MaximumHeightCells{static_cast<float>(RC_SPAN_MAX_HEIGHT)};

        /**
         * @brief 길이를 복셀 수로 바꿀 때 부동소수점 오차로 한 칸이 늘거나 줄지 않게 하는 여유입니다.
         */
        constexpr float VoxelTolerance{0.001f};

        /**
         * @brief 원점이 같다고 볼 수 있는 부동소수점 오차(m)입니다.
         */
        constexpr float GridTolerance{0.001f};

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

        /**
         * @brief 수평면의 점입니다.
         */
        struct FPoint {
            float mX;
            float mY;
        };

        /**
         * @brief 볼록 다각형의 한 변이며, 변 위의 한 점과 바깥을 향한 단위 법선입니다.
         */
        struct FFootprintEdge {
            FPoint mPoint;
            FPoint mNormal;
        };

        /**
         * @brief 점들의 볼록 껍질을 반시계 방향으로 구합니다.
         * @param Points 수평면의 점입니다.
         * @return 껍질의 꼭짓점이며, 점이 한 직선 위에 있으면 세 개 미만입니다.
         */
        Core::TArray<FPoint> ConvexHull(Core::TArray<FPoint> Points) {
            std::ranges::sort(Points, [](const FPoint& First, const FPoint& Second) { return First.mX < Second.mX || (First.mX == Second.mX && First.mY < Second.mY); });

            const auto Cross{[](const FPoint& Origin, const FPoint& First, const FPoint& Second) {
                return (First.mX - Origin.mX) * (Second.mY - Origin.mY) - (First.mY - Origin.mY) * (Second.mX - Origin.mX);
            }};
            Core::TArray<FPoint> Hull(Points.size() * 2);
            std::size_t Count{};

            for (std::size_t Index{}; Index < Points.size(); ++Index) {
                while (Count >= 2 && Cross(Hull[Count - 2], Hull[Count - 1], Points[Index]) <= 0.0f) {
                    --Count;
                }

                Hull[Count++] = Points[Index];
            }

            for (std::size_t Index{Points.size() - 1}, Lower{Count + 1}; Index > 0; --Index) {
                while (Count >= Lower && Cross(Hull[Count - 2], Hull[Count - 1], Points[Index - 1]) <= 0.0f) {
                    --Count;
                }

                Hull[Count++] = Points[Index - 1];
            }

            // 마지막 점은 첫 점과 같습니다.
            Hull.resize(Count > 0 ? Count - 1 : 0);

            return Hull.size() >= 3 ? Hull : Core::TArray<FPoint>{};
        }

        /**
         * @brief 상자가 바닥에서 차지하는 자리, 곧 여덟 모서리를 수평면에 내린 볼록 다각형의 변을 구합니다.
         * @param Blocker 막을 상자입니다.
         * @return 변 목록이며, 다각형이 납작하게 찌그러지면 비어 있습니다.
         * @details 돌아간 상자의 자리는 월드 축에 정렬한 바깥 상자보다 좁으므로, 칸이 이 다각형과 겹치는지로 막을 칸을 고릅니다.
         */
        Core::TArray<FFootprintEdge> FootprintEdges(const Engine::FNavBlockerBox& Blocker) {
            const FVector Forward{Blocker.mRotation.ForwardVector() * Blocker.mHalfExtent.x};
            const FVector Right{Blocker.mRotation.RightVector() * Blocker.mHalfExtent.y};
            const FVector Up{Blocker.mRotation.UpVector() * Blocker.mHalfExtent.z};
            Core::TArray<FPoint> Corners{};

            for (const float SignX : {-1.0f, 1.0f}) {
                for (const float SignY : {-1.0f, 1.0f}) {
                    for (const float SignZ : {-1.0f, 1.0f}) {
                        const FVector Corner{Blocker.mCenter + Forward * SignX + Right * SignY + Up * SignZ};

                        Corners.push_back({Corner.x, Corner.y});
                    }
                }
            }

            const Core::TArray<FPoint> Hull{ConvexHull(std::move(Corners))};
            Core::TArray<FFootprintEdge> Edges{};

            for (std::size_t Index{}; Index < Hull.size(); ++Index) {
                const FPoint& From{Hull[Index]};
                const FPoint& To{Hull[(Index + 1) % Hull.size()]};
                const float DeltaX{To.mX - From.mX};
                const float DeltaY{To.mY - From.mY};
                const float Length{std::hypot(DeltaX, DeltaY)};

                if (Length > 0.0f) {
                    // 반시계 방향 껍질에서 변의 오른쪽이 바깥입니다.
                    Edges.push_back({From, {DeltaY / Length, -DeltaX / Length}});
                }
            }

            return Edges.size() >= 3 ? Edges : Core::TArray<FFootprintEdge>{};
        }

        /**
         * @brief 한 변이 CenterX, CenterY를 중심으로 한 정사각형 칸과 겹칠 수 있는지 검사합니다.
         * @param Edges 볼록 다각형의 변입니다. 비어 있으면 모든 칸이 겹친다고 봅니다.
         * @param HalfCell 칸의 반 변 길이입니다.
         * @return 모든 변에서 칸이 바깥으로 완전히 벗어나지 않으면 true입니다.
         * @details 칸의 축은 호출하는 쪽의 월드 축 범위가 이미 걸러 주므로, 다각형의 변 법선 축만 검사하면 분리축 검사가 끝납니다.
         */
        bool OverlapsFootprint(const Core::TArray<FFootprintEdge>& Edges, float CenterX, float CenterY, float HalfCell) {
            return std::ranges::all_of(Edges, [&](const FFootprintEdge& Edge) {
                const float Distance{(CenterX - Edge.mPoint.mX) * Edge.mNormal.mX + (CenterY - Edge.mPoint.mY) * Edge.mNormal.mY};

                return Distance <= HalfCell * (std::abs(Edge.mNormal.mX) + std::abs(Edge.mNormal.mY));
            });
        }

        /**
         * @brief 상자와 겹치는 바닥을 걸을 수 없게 표시합니다.
         * @param Blockers 엔진 좌표의 회전한 상자입니다.
         * @param Compact 걸을 수 있는 영역을 지울 격자입니다.
         * @details 침식 전에 표시해야 막힌 곳 둘레도 캐릭터 반지름만큼 비워집니다.
         * 수평으로는 상자가 바닥에서 차지하는 자리와 겹치는 칸만, 높이로는 상자의 높이 범위에 드는 바닥만 막습니다.
         */
        void MarkBlockers(const Core::TArray<Engine::FNavBlockerBox>& Blockers, rcCompactHeightfield& Compact) {
            for (const Engine::FNavBlockerBox& Blocker : Blockers) {
                const FBox Bounds{Blocker.GetBounds()};
                const Core::TArray<FFootprintEdge> Edges{FootprintEdges(Blocker)};

                // 엔진의 x와 y가 Recast의 x(0번)와 z(2번)이며, 상자를 감싸는 범위 안의 칸만 골라 자리와 겹치는지 봅니다.
                const int FirstX{std::max(static_cast<int>(std::floor((Bounds.mMinimum.x - Compact.bmin[0]) / Compact.cs)), 0)};
                const int LastX{std::min(static_cast<int>(std::floor((Bounds.mMaximum.x - Compact.bmin[0]) / Compact.cs)), Compact.width - 1)};
                const int FirstZ{std::max(static_cast<int>(std::floor((Bounds.mMinimum.y - Compact.bmin[2]) / Compact.cs)), 0)};
                const int LastZ{std::min(static_cast<int>(std::floor((Bounds.mMaximum.y - Compact.bmin[2]) / Compact.cs)), Compact.height - 1)};

                for (int Z{FirstZ}; Z <= LastZ; ++Z) {
                    for (int X{FirstX}; X <= LastX; ++X) {
                        const float CenterX{Compact.bmin[0] + (static_cast<float>(X) + 0.5f) * Compact.cs};
                        const float CenterY{Compact.bmin[2] + (static_cast<float>(Z) + 0.5f) * Compact.cs};

                        if (!OverlapsFootprint(Edges, CenterX, CenterY, Compact.cs * 0.5f)) {
                            continue;
                        }

                        const rcCompactCell& Cell{Compact.cells[X + Z * Compact.width]};

                        for (Uint32 Index{Cell.index}; Index < Cell.index + Cell.count; ++Index) {
                            const float Floor{Compact.bmin[1] + static_cast<float>(Compact.spans[Index].y) * Compact.ch};

                            // 상자보다 높이 떠 있거나 한참 아래인 바닥은 막지 않습니다. 위아래로 한 칸의 여유를 둡니다.
                            if (Floor >= Bounds.mMinimum.z - Compact.ch && Floor <= Bounds.mMaximum.z + Compact.ch) {
                                Compact.areas[Index] = RC_NULL_AREA;
                            }
                        }
                    }
                }
            }
        }
    }

    /**
     * @brief 변환한 형상, 타일 격자, 설정에서 정한 복셀 수치를 보관합니다.
     */
    struct Engine::FNavTileBuilder::FState {
        float mCellSize{};
        float mCellHeight{};
        float mAgentRadius{};
        float mAgentHeight{};
        float mAgentClimb{};
        float mMaxSlope{};
        int mTileSize{};
        float mTileWidth{};
        int mWalkableRadius{};
        int mWalkableHeight{};
        int mWalkableClimb{};
        int mBorderSize{};
        float mBorderWidth{};
        float mMinimum[3]{};
        float mMaximum[3]{};
        int mTileCountX{};
        int mTileCountZ{};
        int mVertexTotal{};
        bool mBounded{};
        bool mFoundSurface{};

        /**
         * @brief Recast 좌표(Y-up)로 바꾼 정점이며 세 칸씩입니다.
         */
        Core::TArray<float> mVertices{};

        /**
         * @brief 삼각형 순서를 바꾼 인덱스이며 세 칸씩입니다.
         */
        Core::TArray<int> mTriangles{};

        /**
         * @brief 삼각형마다 걸을 수 있는 면인지 나타내는 영역 번호입니다.
         */
        Core::TArray<unsigned char> mAreas{};

        /**
         * @brief 타일마다 여유까지 겹치는 삼각형 번호입니다.
         */
        Core::TArray<Core::TArray<int>> mBuckets{};

        /**
         * @brief 내비메시를 만들 엔진 좌표의 영역입니다.
         */
        Core::TArray<FBox> mBounds{};

        rcContext mContext{false};
        Core::TArray<int> mTileTriangles{};
        Core::TArray<unsigned char> mTileAreas{};
    };

    /**
     * @brief 빈 빌더를 구성합니다.
     */
    Engine::FNavTileBuilder::FNavTileBuilder() = default;

    /**
     * @brief 변환한 형상을 해제합니다.
     */
    Engine::FNavTileBuilder::~FNavTileBuilder() = default;

    /**
     * @brief 형상을 검증하고 변환해 타일 격자를 정합니다.
     */
    std::unique_ptr<Engine::FNavTileBuilder> Engine::FNavTileBuilder::Create(const Engine::FNavGeometry& Geometry, const Engine::FNavMeshBuildSettings& Settings, Core::FString& Error) {
        Error.clear();

        const float CellSize{Settings.mCellSize.GetBase()};
        const float CellHeight{Settings.mCellHeight.GetBase()};
        const float AgentRadius{Settings.mAgentRadius.GetBase()};
        const float AgentHeight{Settings.mAgentHeight.GetBase()};
        const float AgentClimb{Settings.mAgentMaxClimb.GetBase()};
        const float MaxSlope{Core::Math::ToDegrees(Settings.mAgentMaxSlope)};

        if (!std::isfinite(CellSize) || CellSize <= 0.0f || !std::isfinite(CellHeight) || CellHeight <= 0.0f || !std::isfinite(AgentRadius) || AgentRadius < 0.0f || !std::isfinite(AgentHeight) || AgentHeight <= 0.0f || !std::isfinite(AgentClimb) || AgentClimb < 0.0f || !std::isfinite(MaxSlope) || MaxSlope < 0.0f || MaxSlope >= 90.0f || Settings.mTileSize < MinimumTileSize || Settings.mTileSize > MaximumTileSize) {
            Error = "Invalid navigation mesh build settings";

            return nullptr;
        }

        const std::size_t VertexCount{Geometry.mPositions.size()};
        const std::size_t TriangleCount{Geometry.mIndices.size() / 3};
        constexpr std::size_t MaximumCount{static_cast<std::size_t>(std::numeric_limits<int>::max()) / 3};

        if (VertexCount == 0 || TriangleCount == 0 || Geometry.mIndices.size() % 3 != 0) {
            Error = "There is no geometry to build from";

            return nullptr;
        }

        if (VertexCount > MaximumCount || TriangleCount > MaximumCount) {
            Error = "The geometry has too many vertices or triangles";

            return nullptr;
        }

        std::unique_ptr<FNavTileBuilder> Builder{new FNavTileBuilder{}};
        Builder->mState = std::make_unique<FState>();
        FState& State{*Builder->mState};

        // 엔진은 Z-up, Recast는 Y-up이므로 y와 z를 맞바꿉니다. 이 교환은 좌우를 뒤집으므로 삼각형 순서도 바꿔야 바닥 법선이 +Y가 됩니다.
        State.mVertices.reserve(VertexCount * 3);

        for (const FVector& Position : Geometry.mPositions) {
            if (!Position.IsFinite()) {
                Error = "The geometry has a non-finite vertex";

                return nullptr;
            }

            State.mVertices.insert(State.mVertices.end(), {Position.x, Position.z, Position.y});
        }

        State.mTriangles.reserve(TriangleCount * 3);

        for (std::size_t Triangle{}; Triangle < TriangleCount * 3; Triangle += 3) {
            const Uint32 First{Geometry.mIndices[Triangle]};
            const Uint32 Second{Geometry.mIndices[Triangle + 1]};
            const Uint32 Third{Geometry.mIndices[Triangle + 2]};

            if (First >= VertexCount || Second >= VertexCount || Third >= VertexCount) {
                Error = "The geometry has an index out of range";

                return nullptr;
            }

            State.mTriangles.insert(State.mTriangles.end(), {static_cast<int>(First), static_cast<int>(Third), static_cast<int>(Second)});
        }

        State.mVertexTotal = static_cast<int>(VertexCount);
        const int TriangleTotal{static_cast<int>(TriangleCount)};

        rcCalcBounds(State.mVertices.data(), State.mVertexTotal, State.mMinimum, State.mMaximum);

        State.mBounded = !Geometry.mBounds.empty();
        State.mBounds = Geometry.mBounds;
        State.mWalkableRadius = static_cast<int>(std::ceil(AgentRadius / CellSize - VoxelTolerance));

        // 격자 끝은 낭떠러지로 처리되고 반지름만큼 깎이므로, 그 영향이 영역 안에 닿지 않는 여유를 둡니다.
        // 높이는 줄이지 않습니다. 영역보다 위에 있는 천장도 아래의 통과 가능 여부를 정하기 때문입니다.
        if (State.mBounded && !ClipToAreas(State.mBounds, static_cast<float>(State.mWalkableRadius + 2) * CellSize, CellSize, State.mMinimum, State.mMaximum)) {
            Error = "There is no geometry inside the navigation bounds volumes";

            return nullptr;
        }

        const float WidthCells{(State.mMaximum[0] - State.mMinimum[0]) / CellSize};
        const float DepthCells{(State.mMaximum[2] - State.mMinimum[2]) / CellSize};
        const float HeightCells{(State.mMaximum[1] - State.mMinimum[1]) / CellHeight};

        if (HeightCells >= MaximumHeightCells) {
            Error = "The geometry is too tall for the cell height";

            return nullptr;
        }

        if (!(WidthCells > 0.0f) || !(DepthCells > 0.0f)) {
            Error = "The geometry is too small for the cell size";

            return nullptr;
        }

        State.mTileSize = static_cast<int>(Settings.mTileSize);
        State.mTileWidth = static_cast<float>(State.mTileSize) * CellSize;
        const double TilesAcross{std::ceil(static_cast<double>(WidthCells) / State.mTileSize)};
        const double TilesDeep{std::ceil(static_cast<double>(DepthCells) / State.mTileSize)};

        if (TilesAcross * TilesDeep > static_cast<double>(MaximumTiles)) {
            Error = "The geometry needs too many tiles for the cell size and tile size";

            return nullptr;
        }

        State.mTileCountX = static_cast<int>(TilesAcross);
        State.mTileCountZ = static_cast<int>(TilesDeep);
        State.mCellSize = CellSize;
        State.mCellHeight = CellHeight;
        State.mAgentRadius = AgentRadius;
        State.mAgentHeight = AgentHeight;
        State.mAgentClimb = AgentClimb;
        State.mMaxSlope = MaxSlope;
        State.mWalkableHeight = static_cast<int>(std::ceil(AgentHeight / CellHeight - VoxelTolerance));
        State.mWalkableClimb = static_cast<int>(std::floor(AgentClimb / CellHeight + VoxelTolerance));
        // 이웃 타일 쪽 형상까지 봐야 경계의 깎기와 낭떠러지 판정이 이어집니다.
        State.mBorderSize = State.mWalkableRadius + 3;
        State.mBorderWidth = static_cast<float>(State.mBorderSize) * CellSize;
        State.mAreas.assign(TriangleCount, static_cast<unsigned char>(RC_NULL_AREA));

        rcMarkWalkableTriangles(&State.mContext, MaxSlope, State.mVertices.data(), State.mVertexTotal, State.mTriangles.data(), TriangleTotal, State.mAreas.data());

        // 타일마다 전체 삼각형을 훑지 않도록, 여유까지 겹치는 타일에 미리 나눠 담습니다.
        State.mBuckets.resize(static_cast<std::size_t>(State.mTileCountX) * static_cast<std::size_t>(State.mTileCountZ));
        const float TileWidth{State.mTileWidth};
        const auto TileIndexOf{[TileWidth](float Position, float Origin, int Count) {
            return static_cast<int>(std::clamp(std::floor((Position - Origin) / TileWidth), -1.0f, static_cast<float>(Count)));
        }};

        for (int Triangle{}; Triangle < TriangleTotal; ++Triangle) {
            const float* First{&State.mVertices[static_cast<std::size_t>(State.mTriangles[Triangle * 3]) * 3]};
            const float* Second{&State.mVertices[static_cast<std::size_t>(State.mTriangles[Triangle * 3 + 1]) * 3]};
            const float* Third{&State.mVertices[static_cast<std::size_t>(State.mTriangles[Triangle * 3 + 2]) * 3]};
            const int LowX{std::max(TileIndexOf(std::min({First[0], Second[0], Third[0]}) - State.mBorderWidth, State.mMinimum[0], State.mTileCountX), 0)};
            const int HighX{std::min(TileIndexOf(std::max({First[0], Second[0], Third[0]}) + State.mBorderWidth, State.mMinimum[0], State.mTileCountX), State.mTileCountX - 1)};
            const int LowZ{std::max(TileIndexOf(std::min({First[2], Second[2], Third[2]}) - State.mBorderWidth, State.mMinimum[2], State.mTileCountZ), 0)};
            const int HighZ{std::min(TileIndexOf(std::max({First[2], Second[2], Third[2]}) + State.mBorderWidth, State.mMinimum[2], State.mTileCountZ), State.mTileCountZ - 1)};

            for (int Z{LowZ}; Z <= HighZ; ++Z) {
                for (int X{LowX}; X <= HighX; ++X) {
                    State.mBuckets[static_cast<std::size_t>(Z) * State.mTileCountX + X].push_back(Triangle);
                }
            }
        }

        return Builder;
    }

    /**
     * @brief 복셀화, 필터링, 영역 분할, 폴리곤 생성을 거쳐 타일 하나의 Detour 데이터를 만듭니다.
     */
    bool Engine::FNavTileBuilder::BuildTile(int TileX, int TileZ, const Core::TArray<Engine::FNavBlockerBox>& Blockers, Engine::FNavTileData& Tile, Core::FString& Error) {
        FState& State{*mState};

        Tile = {};
        Error.clear();

        if (TileX < 0 || TileZ < 0 || TileX >= State.mTileCountX || TileZ >= State.mTileCountZ) {
            Error = "The tile is outside the navigation grid";

            return false;
        }

        const Core::TArray<int>& Bucket{State.mBuckets[static_cast<std::size_t>(TileZ) * State.mTileCountX + TileX]};

        if (Bucket.empty()) {
            return true;
        }

        const auto Fail{[&Error](const char* Stage) {
            Error = Core::FString{"Recast failed to "} + Stage;

            return false;
        }};
        rcContext& Context{State.mContext};

        State.mTileTriangles.clear();
        State.mTileAreas.clear();

        for (const int Triangle : Bucket) {
            State.mTileTriangles.insert(State.mTileTriangles.end(), {State.mTriangles[Triangle * 3], State.mTriangles[Triangle * 3 + 1], State.mTriangles[Triangle * 3 + 2]});
            State.mTileAreas.push_back(State.mAreas[Triangle]);
        }

        const float TileMinimum[3]{State.mMinimum[0] + static_cast<float>(TileX) * State.mTileWidth - State.mBorderWidth, State.mMinimum[1], State.mMinimum[2] + static_cast<float>(TileZ) * State.mTileWidth - State.mBorderWidth};
        const float TileMaximum[3]{State.mMinimum[0] + static_cast<float>(TileX + 1) * State.mTileWidth + State.mBorderWidth, State.mMaximum[1], State.mMinimum[2] + static_cast<float>(TileZ + 1) * State.mTileWidth + State.mBorderWidth};
        const int GridSize{State.mTileSize + State.mBorderSize * 2};

        // 1. 삼각형을 복셀로 바꾸고 경사가 완만한 삼각형만 걸을 수 있는 면으로 표시합니다.
        FHeightfieldPointer Heightfield{rcAllocHeightfield()};

        if (Heightfield == nullptr || !rcCreateHeightfield(&Context, *Heightfield, GridSize, GridSize, TileMinimum, TileMaximum, State.mCellSize, State.mCellHeight)) {
            return Fail("create the heightfield");
        }

        if (!rcRasterizeTriangles(&Context, State.mVertices.data(), State.mVertexTotal, State.mTileTriangles.data(), State.mTileAreas.data(), static_cast<int>(Bucket.size()), *Heightfield, State.mWalkableClimb)) {
            return Fail("rasterize the triangles");
        }

        // 2. 낮은 턱은 살리고, 낭떠러지와 천장이 낮은 곳은 걸을 수 없게 만듭니다.
        rcFilterLowHangingWalkableObstacles(&Context, State.mWalkableClimb, *Heightfield);
        rcFilterLedgeSpans(&Context, State.mWalkableHeight, State.mWalkableClimb, *Heightfield);
        rcFilterWalkableLowHeightSpans(&Context, State.mWalkableHeight, *Heightfield);

        // 3. 빈 공간 표현으로 바꾼 뒤 막을 곳을 표시하고, 캐릭터 반지름만큼 깎고 영역을 나눕니다.
        FCompactPointer Compact{rcAllocCompactHeightfield()};

        if (Compact == nullptr || !rcBuildCompactHeightfield(&Context, State.mWalkableHeight, State.mWalkableClimb, *Heightfield, *Compact)) {
            return Fail("build the compact heightfield");
        }

        Heightfield.reset();

        // 막을 곳은 깎기 전에 표시해야 그 둘레도 반지름만큼 걸을 수 없게 됩니다.
        MarkBlockers(Blockers, *Compact);

        if (!rcErodeWalkableArea(&Context, State.mWalkableRadius, *Compact)) {
            return Fail("erode the walkable area");
        }

        // 깎은 뒤에 지워야 영역의 경계가 벽처럼 취급되지 않고 내비메시가 경계까지 이어집니다.
        if (State.mBounded) {
            ClearOutsideAreas(State.mBounds, *Compact);
        }

        if (std::ranges::all_of(Compact->areas, Compact->areas + Compact->spanCount, [](unsigned char Area) { return Area == RC_NULL_AREA; })) {
            return true;
        }

        State.mFoundSurface = true;

        constexpr int MinimumRegionArea{8 * 8};
        constexpr int MergeRegionArea{20 * 20};

        if (!rcBuildDistanceField(&Context, *Compact) || !rcBuildRegions(&Context, *Compact, State.mBorderSize, MinimumRegionArea, MergeRegionArea)) {
            return Fail("partition the regions");
        }

        // 4. 영역의 외곽선을 단순화해 볼록 폴리곤과 높이 보정용 삼각형을 만듭니다.
        constexpr float MaximumEdgeError{1.3f};
        constexpr float MaximumEdgeLength{12.0f};

        FContourPointer Contours{rcAllocContourSet()};

        if (Contours == nullptr || !rcBuildContours(&Context, *Compact, MaximumEdgeError, static_cast<int>(MaximumEdgeLength / State.mCellSize), *Contours)) {
            return Fail("build the contours");
        }

        if (Contours->nconts == 0) {
            return true;
        }

        FPolyMeshPointer PolyMesh{rcAllocPolyMesh()};

        if (PolyMesh == nullptr || !rcBuildPolyMesh(&Context, *Contours, DT_VERTS_PER_POLYGON, *PolyMesh)) {
            return Fail("build the polygon mesh");
        }

        if (PolyMesh->npolys == 0) {
            return true;
        }

        FDetailPointer Detail{rcAllocPolyMeshDetail()};

        if (Detail == nullptr || !rcBuildPolyMeshDetail(&Context, *PolyMesh, *Compact, State.mCellSize * 6.0f, State.mCellHeight, *Detail)) {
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
        Parameters.walkableHeight = State.mAgentHeight;
        Parameters.walkableRadius = State.mAgentRadius;
        Parameters.walkableClimb = State.mAgentClimb;
        Parameters.cs = State.mCellSize;
        Parameters.ch = State.mCellHeight;
        Parameters.buildBvTree = true;
        Parameters.tileX = TileX;
        Parameters.tileY = TileZ;
        rcVcopy(Parameters.bmin, PolyMesh->bmin);
        rcVcopy(Parameters.bmax, PolyMesh->bmax);

        unsigned char* Data{};
        int DataSize{};

        if (!dtCreateNavMeshData(&Parameters, &Data, &DataSize)) {
            Error = "Detour could not create the navigation mesh data";

            return false;
        }

        Tile = Engine::FNavTileData{std::unique_ptr<unsigned char, Engine::FNavTileData::FDeleter>{Data}, DataSize};

        return true;
    }

    /**
     * @brief 영역의 영향이 닿는 타일을 목록에 덧붙입니다.
     */
    void Engine::FNavTileBuilder::CollectTiles(const FBox& Region, Core::TArray<FTileCoordinate>& Tiles) const {
        const FState& State{*mState};
        const float TileWidth{State.mTileWidth};

        // 타일은 자기 둘레의 경계 여유까지 형상을 보므로, 영역을 그만큼 넓혀서 겹치는 타일을 찾습니다.
        const auto Range{[TileWidth, &State](float Low, float High, float Origin, int Count, int& First, int& Last) {
            First = std::max(static_cast<int>(std::clamp(std::floor((Low - State.mBorderWidth - Origin) / TileWidth), -1.0f, static_cast<float>(Count))), 0);
            Last = std::min(static_cast<int>(std::clamp(std::floor((High + State.mBorderWidth - Origin) / TileWidth), -1.0f, static_cast<float>(Count))), Count - 1);

            return First <= Last;
        }};
        int FirstX{};
        int LastX{};
        int FirstZ{};
        int LastZ{};

        // 엔진의 x와 y가 Recast의 x(0번)와 z(2번)입니다.
        if (!Range(Region.mMinimum.x, Region.mMaximum.x, State.mMinimum[0], State.mTileCountX, FirstX, LastX) || !Range(Region.mMinimum.y, Region.mMaximum.y, State.mMinimum[2], State.mTileCountZ, FirstZ, LastZ)) {
            return;
        }

        for (int Z{FirstZ}; Z <= LastZ; ++Z) {
            for (int X{FirstX}; X <= LastX; ++X) {
                const FTileCoordinate Coordinate{X, Z};

                if (std::ranges::find(Tiles, Coordinate) == Tiles.end()) {
                    Tiles.push_back(Coordinate);
                }
            }
        }
    }

    /**
     * @brief 내비메시 격자가 이 빌더의 격자와 같은지 확인합니다.
     */
    bool Engine::FNavTileBuilder::MatchesGrid(const Engine::FNavMesh& NavMesh) const {
        const float* Origin{NavMesh.GetTileOrigin()};

        return Origin != nullptr && std::abs(Origin[0] - mState->mMinimum[0]) <= GridTolerance && std::abs(Origin[2] - mState->mMinimum[2]) <= GridTolerance && std::abs(NavMesh.GetTileWidth() - mState->mTileWidth) <= GridTolerance;
    }

    /**
     * @brief 타일 (0, 0)의 Recast 좌표 최솟값을 반환합니다.
     */
    const float* Engine::FNavTileBuilder::GetOrigin() const {
        return mState->mMinimum;
    }

    /**
     * @brief 타일 한 변의 길이(m)를 반환합니다.
     */
    float Engine::FNavTileBuilder::GetTileWidth() const {
        return mState->mTileWidth;
    }

    /**
     * @brief 걸을 수 있는 바닥이 있던 적이 있는지 반환합니다.
     */
    bool Engine::FNavTileBuilder::HasFoundSurface() const {
        return mState->mFoundSurface;
    }

    /**
     * @brief X 방향 타일 수를 반환합니다.
     */
    int Engine::FNavTileBuilder::GetTileCountX() const {
        return mState->mTileCountX;
    }

    /**
     * @brief Z 방향 타일 수를 반환합니다.
     */
    int Engine::FNavTileBuilder::GetTileCountZ() const {
        return mState->mTileCountZ;
    }

}
