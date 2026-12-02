/**
 * @file FNavMesh.cpp
 * @brief Detour 내비메시 소유의 구현입니다.
 * @ingroup Engine
 */

#include "Core/Types.h"
#include "Core/Archive.h"
#include "Core/Literals/AngleFunctions.h"
#include "Engine/Navigation/FNavMesh.h"
#include "Engine/FPrimitiveDrawInterface.h"

#include <recastnavigation/DetourAlloc.h>
#include <recastnavigation/DetourCommon.h>
#include <recastnavigation/DetourNavMesh.h>
#include <recastnavigation/DetourNavMeshQuery.h>
#include <recastnavigation/DetourStatus.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <string>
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
         * @brief 내비메시가 바뀔 때 받는 번호입니다. 모든 내비메시가 한 계열을 쓰므로 서로 다른 내비메시의 번호가 겹치지 않습니다.
         * @details 월드를 다시 빌드해 내비메시 객체가 통째로 바뀌어도, 그려 둔 형상을 낡은 것으로 알아볼 수 있게 합니다. 0은 쓰지 않습니다.
         */
        Uint32 NextRevision() {
            static std::atomic<Uint32> Counter{};

            return ++Counter;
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
         * @brief 저장 형식의 번호입니다. 필드의 뜻이 바뀌면 올립니다.
         */
        constexpr Uint32 SaveVersion{1};

        /**
         * @brief 문자열 하나에 담는 최대 글자 수입니다. JSON 아카이브는 이보다 긴 문자열을 읽지 않습니다.
         */
        constexpr std::size_t TextChunkSize{4096};

        /**
         * @brief 바이트를 글자로 옮기는 Base64 표입니다. 씬은 JSON이라 바이트를 그대로 담지 못합니다.
         */
        constexpr char Base64Digits[]{"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};

        /**
         * @brief 바이트를 Base64 문자열로 바꿉니다.
         */
        Core::FString EncodeBase64(const unsigned char* Data, std::size_t Size) {
            Core::FString Text{};
            Text.reserve((Size + 2) / 3 * 4);

            for (std::size_t Index{}; Index < Size; Index += 3) {
                const std::size_t Remaining{Size - Index};
                const Uint32 Block{(static_cast<Uint32>(Data[Index]) << 16) | (Remaining > 1 ? static_cast<Uint32>(Data[Index + 1]) << 8 : 0u) | (Remaining > 2 ? static_cast<Uint32>(Data[Index + 2]) : 0u)};

                Text.push_back(Base64Digits[(Block >> 18) & 63]);
                Text.push_back(Base64Digits[(Block >> 12) & 63]);
                Text.push_back(Remaining > 1 ? Base64Digits[(Block >> 6) & 63] : '=');
                Text.push_back(Remaining > 2 ? Base64Digits[Block & 63] : '=');
            }

            return Text;
        }

        /**
         * @brief Base64 문자열을 타일 데이터로 되돌립니다.
         * @return 글자가 잘못되었거나 Detour 타일이 아니면 mData가 비어 있습니다.
         */
        Engine::FNavTileData DecodeTile(const Core::FString& Text) {
            std::array<int, 256> Values{};
            Values.fill(-1);

            for (int Index{}; Index < 64; ++Index) {
                Values[static_cast<unsigned char>(Base64Digits[Index])] = Index;
            }

            if (Text.empty() || Text.size() % 4 != 0) {
                return {};
            }

            const std::size_t Padding{static_cast<std::size_t>(Text.back() == '=') + static_cast<std::size_t>(Text[Text.size() - 2] == '=')};
            const std::size_t Size{Text.size() / 4 * 3 - Padding};

            if (Size < sizeof(dtMeshHeader) || Size > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
                return {};
            }

            std::unique_ptr<unsigned char, Engine::FNavTileData::FDeleter> Data{static_cast<unsigned char*>(dtAlloc(Size, DT_ALLOC_PERM))};

            if (Data == nullptr) {
                return {};
            }

            Uint32 Buffer{};
            int Bits{};
            std::size_t Written{};

            for (std::size_t Index{}; Index < Text.size() - Padding; ++Index) {
                const int Value{Values[static_cast<unsigned char>(Text[Index])]};

                if (Value < 0) {
                    return {};
                }

                Buffer = (Buffer << 6) | static_cast<Uint32>(Value);
                Bits += 6;

                if (Bits >= 8) {
                    Bits -= 8;
                    Data.get()[Written++] = static_cast<unsigned char>(Buffer >> Bits);
                }
            }

            const auto* Header{reinterpret_cast<const dtMeshHeader*>(Data.get())};

            if (Written != Size || Header->magic != DT_NAVMESH_MAGIC || Header->version != DT_NAVMESH_VERSION) {
                return {};
            }

            return Engine::FNavTileData{std::move(Data), static_cast<int>(Size)};
        }

        /**
         * @brief 길찾기가 쓸 수 있는 노드의 최대 수를 셉니다.
         * @details Detour는 폴리곤마다 노드 하나를 쓰되, 타일 경계를 건너 닿으면 건넌 방향마다 하나를 더 씁니다.
         */
        Uint32 CountSearchStates(const dtNavMesh& NavMesh) {
            Uint32 PolygonCount{};
            Core::TArray<Uint64> CrossStates{};

            for (int TileIndex{}; TileIndex < NavMesh.getMaxTiles(); ++TileIndex) {
                const dtMeshTile* Tile{NavMesh.getTile(TileIndex)};

                if (Tile == nullptr || Tile->header == nullptr) {
                    continue;
                }

                PolygonCount += static_cast<Uint32>(Tile->header->polyCount);

                for (int PolyIndex{}; PolyIndex < Tile->header->polyCount; ++PolyIndex) {
                    for (unsigned int Index{Tile->polys[PolyIndex].firstLink}; Index != DT_NULL_LINK; Index = Tile->links[Index].next) {
                        const dtLink& Link{Tile->links[Index]};

                        // findPath와 같은 계산입니다. 0번 상태는 폴리곤 수에 이미 들어 있습니다.
                        if (Link.ref != 0 && Link.side != 0xff && (Link.side >> 1) != 0) {
                            CrossStates.push_back((static_cast<Uint64>(Link.ref) << 8) | static_cast<Uint64>(Link.side >> 1));
                        }
                    }
                }
            }

            std::ranges::sort(CrossStates);
            const auto Duplicates{std::ranges::unique(CrossStates)};
            CrossStates.erase(Duplicates.begin(), Duplicates.end());

            return PolygonCount + static_cast<Uint32>(CrossStates.size());
        }

        /**
         * @brief 폴리곤 변 너머로 이어진 곳이 없는지 확인합니다.
         */
        bool IsOpenEdge(const dtMeshTile& Tile, const dtPoly& Poly, int Edge) {
            if (Poly.neis[Edge] == 0) {
                return true;
            }

            // 타일 경계 변은 이웃 타일에 실제로 이어졌는지 링크를 봐야 압니다.
            if ((Poly.neis[Edge] & DT_EXT_LINK) == 0) {
                return false;
            }

            for (unsigned int Index{Poly.firstLink}; Index != DT_NULL_LINK; Index = Tile.links[Index].next) {
                if (Tile.links[Index].edge == Edge) {
                    return false;
                }
            }

            return true;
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
     * @brief Detour 할당자로 타일 데이터를 해제합니다.
     */
    void Engine::FNavTileData::FDeleter::operator()(unsigned char* Data) const {
        dtFree(Data);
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
     * @brief 타일들로 내비메시를 교체합니다.
     */
    bool Engine::FNavMesh::SetTiles(const float* Origin, float TileWidth, Core::TArray<Engine::FNavTileData> Tiles, Core::FString& Error, Uint32 MaxSearchNodes) {
        int LargestTile{};

        for (const Engine::FNavTileData& Tile : Tiles) {
            if (Tile.mData == nullptr) {
                Error = "A navigation tile has no data";

                return false;
            }

            LargestTile = std::max(LargestTile, reinterpret_cast<const dtMeshHeader*>(Tile.mData.get())->polyCount);
        }

        if (Tiles.empty() || LargestTile <= 0) {
            Error = "There is no navigation tile";

            return false;
        }

        // 폴리곤 번호에서 타일과 폴리곤이 나눠 쓸 비트 수를 정합니다.
        // 런타임에 타일을 다시 만들면 폴리곤이 늘 수 있으므로, 번호에 비트가 남으면 폴리곤은 두 배, 타일 칸은 2의 거듭제곱까지 여유를 둡니다.
        dtNavMeshParams Parameters{};
        dtVcopy(Parameters.orig, Origin);
        Parameters.tileWidth = TileWidth;
        Parameters.tileHeight = TileWidth;

        std::unique_ptr<dtNavMesh, FDeleter> NavMesh{};

        for (const bool Headroom : {true, false}) {
            Parameters.maxTiles = Headroom ? static_cast<int>(dtNextPow2(static_cast<unsigned int>(Tiles.size()))) : static_cast<int>(Tiles.size());
            Parameters.maxPolys = Headroom ? LargestTile * 2 : LargestTile;
            NavMesh.reset(dtAllocNavMesh());

            if (NavMesh != nullptr && !dtStatusFailed(NavMesh->init(&Parameters))) {
                break;
            }

            NavMesh.reset();
        }

        if (NavMesh == nullptr) {
            Error = "Detour could not initialize the navigation mesh; the tiles do not fit in a polygon reference";

            return false;
        }

        for (Engine::FNavTileData& Tile : Tiles) {
            // DT_TILE_FREE_DATA로 추가에 성공한 뒤에는 내비메시가 데이터를 해제합니다.
            if (dtStatusFailed(NavMesh->addTile(Tile.mData.get(), Tile.mSize, DT_TILE_FREE_DATA, 0, nullptr))) {
                Error = "Detour could not add a navigation tile";

                return false;
            }

            static_cast<void>(Tile.mData.release());
        }

        auto Context{CreateQueryContext(*NavMesh, MaxSearchNodes, Error)};

        if (Context == nullptr) {
            return false;
        }

        mNavMesh = std::move(NavMesh);
        mQueryContext = std::move(Context);
        mMaxSearchNodes = MaxSearchNodes;
        mRevision = NextRevision();

        return true;
    }

    /**
     * @brief 내비메시 크기에 맞춰 질의 객체와 작업 공간을 만듭니다.
     */
    std::unique_ptr<Engine::FNavMesh::FQueryContext> Engine::FNavMesh::CreateQueryContext(const dtNavMesh& NavMesh, Uint32 MaxSearchNodes, Core::FString& Error) {
        const Uint32 StateCount{CountSearchStates(NavMesh)};
        // 쓸 수 있는 상태만큼 노드를 두면 노드가 모자라 경로가 끊기지 않습니다. Detour의 상한을 넘으면 예외입니다.
        const Uint32 NodeCount{std::clamp(MaxSearchNodes != 0 ? MaxSearchNodes : StateCount, MinimumSearchNodes, MaximumSearchNodes)};
        auto Context{std::make_unique<FQueryContext>()};
        Context->mQuery.reset(dtAllocNavMeshQuery());

        if (Context->mQuery == nullptr || dtStatusFailed(Context->mQuery->init(&NavMesh, static_cast<int>(NodeCount)))) {
            Error = "Detour could not initialize the path query";

            return nullptr;
        }

        // 통로는 탐색 상태보다 길 수 없고, 꺾이는 점은 통로의 경계마다 많아야 두 개로 잡습니다.
        Context->mPolygons.resize(StateCount);
        Context->mPoints.resize((static_cast<std::size_t>(StateCount) * 2 + 2) * 3);

        return Context;
    }

    /**
     * @brief 타일 하나를 새 데이터로 바꾸거나 없앱니다.
     */
    bool Engine::FNavMesh::ReplaceTile(int TileX, int TileY, Engine::FNavTileData Tile, Core::FString& Error) {
        if (mNavMesh == nullptr) {
            Error = "There is no navigation mesh";

            return false;
        }

        if (Tile.mData != nullptr) {
            const dtMeshHeader* Header{reinterpret_cast<const dtMeshHeader*>(Tile.mData.get())};
            const unsigned int PolygonBits{dtIlog2(dtNextPow2(static_cast<unsigned int>(mNavMesh->getParams()->maxPolys)))};

            // 기존 타일을 지운 뒤에 거절당하지 않도록 먼저 확인합니다.
            if (Header->x != TileX || Header->y != TileY) {
                Error = "The tile data belongs to another grid position";

                return false;
            }

            if (dtIlog2(dtNextPow2(static_cast<unsigned int>(Header->polyCount))) > PolygonBits) {
                Error = "The rebuilt tile has more polygons than the navigation mesh reserved";

                return false;
            }
        }

        // 새 타일을 넣지 못하면 되살릴 수 있도록 기존 데이터를 복사해 둡니다.
        Core::TArray<unsigned char> Backup{};
        const dtMeshTile* Existing{mNavMesh->getTileAt(TileX, TileY, 0)};

        if (Existing != nullptr && Existing->header != nullptr) {
            Backup.assign(Existing->data, Existing->data + Existing->dataSize);
            mNavMesh->removeTile(mNavMesh->getTileRef(Existing), nullptr, nullptr);
        }

        if (Tile.mData != nullptr) {
            if (dtStatusFailed(mNavMesh->addTile(Tile.mData.get(), Tile.mSize, DT_TILE_FREE_DATA, 0, nullptr))) {
                if (!Backup.empty()) {
                    auto* Restored{static_cast<unsigned char*>(dtAlloc(Backup.size(), DT_ALLOC_PERM))};

                    if (Restored != nullptr) {
                        std::copy(Backup.begin(), Backup.end(), Restored);

                        if (dtStatusFailed(mNavMesh->addTile(Restored, static_cast<int>(Backup.size()), DT_TILE_FREE_DATA, 0, nullptr))) {
                            dtFree(Restored);
                        }
                    }
                }

                Error = "Detour could not add the rebuilt tile";

                return false;
            }

            static_cast<void>(Tile.mData.release());
        }

        // 폴리곤 수가 달라졌으므로 탐색 한도와 작업 공간을 새 크기에 맞춥니다.
        auto Context{CreateQueryContext(*mNavMesh, mMaxSearchNodes, Error)};

        if (Context == nullptr) {
            return false;
        }

        mQueryContext = std::move(Context);
        mRevision = NextRevision();

        return true;
    }

    /**
     * @brief 타일 (0, 0)의 Recast 좌표 최솟값을 반환합니다.
     */
    const float* Engine::FNavMesh::GetTileOrigin() const {
        return mNavMesh != nullptr ? mNavMesh->getParams()->orig : nullptr;
    }

    /**
     * @brief 타일 한 변의 길이(m)를 반환합니다.
     */
    float Engine::FNavMesh::GetTileWidth() const {
        return mNavMesh != nullptr ? mNavMesh->getParams()->tileWidth : 0.0f;
    }

    /**
     * @brief 면과 바깥 경계를 그리기 인터페이스에 담습니다.
     */
    void Engine::FNavMeshDebugGeometry::Draw(Engine::FPrimitiveDrawInterface& DrawInterface, float Thickness) const {
        // 지면과 겹쳐 깜빡이거나 파묻히지 않게 띄웁니다.
        const FVector Lift{0.0f, 0.0f, 0.05f};
        const FVector FaceColor{0.15f, 0.75f, 0.2f};
        const FVector BoundaryColor{0.0f, 0.25f, 0.05f};
        constexpr float FaceOpacity{0.35f};

        for (Index_t Index{}; Index + 2 < mTriangles.size(); Index += 3) {
            DrawInterface.DrawTriangle(mTriangles[Index] + Lift, mTriangles[Index + 1] + Lift, mTriangles[Index + 2] + Lift, FaceColor, FaceOpacity, true);
        }

        for (Index_t Index{}; Index + 1 < mBoundaryEdges.size(); Index += 2) {
            DrawInterface.DrawLine(mBoundaryEdges[Index] + Lift, mBoundaryEdges[Index + 1] + Lift, BoundaryColor, true, Thickness * 3.0f);
        }
    }

    /**
     * @brief 타일이 바뀔 때마다 달라지는 번호를 반환합니다.
     */
    Uint32 Engine::FNavMesh::GetRevision() const {
        return mRevision;
    }

    /**
     * @brief 이 내비메시를 구울 때 쓴 설정을 반환합니다.
     */
    const Engine::FNavMeshBuildSettings& Engine::FNavMesh::GetBuildSettings() const {
        return mBuildSettings;
    }

    /**
     * @brief 이 내비메시를 구울 때 쓴 설정을 기록합니다.
     */
    void Engine::FNavMesh::SetBuildSettings(const Engine::FNavMeshBuildSettings& Settings) {
        mBuildSettings = Settings;
    }

    /**
     * @brief 타일 데이터와 탐색 설정을 저장하거나 불러옵니다.
     */
    void Engine::FNavMesh::Serialize(Core::FArchive& Archive) {
        Uint32 Version{SaveVersion};
        Uint32 MaxSearchNodes{mMaxSearchNodes};
        FVector Origin{};
        float TileWidth{};
        Core::TArray<const dtMeshTile*> Saved{};

        if (!Archive.IsLoading() && mNavMesh != nullptr) {
            const dtNavMesh& NavMesh{*mNavMesh};
            const dtNavMeshParams* Parameters{NavMesh.getParams()};
            // 원점은 Recast 좌표 그대로 저장합니다.
            Origin = FVector{Parameters->orig[0], Parameters->orig[1], Parameters->orig[2]};
            TileWidth = Parameters->tileWidth;

            for (int Index{}; Index < NavMesh.getMaxTiles(); ++Index) {
                const dtMeshTile* Tile{NavMesh.getTile(Index)};

                if (Tile != nullptr && Tile->header != nullptr) {
                    Saved.push_back(Tile);
                }
            }
        }

        Archive.Serialize("Version", Version);
        Archive.Serialize("MaxSearchNodes", MaxSearchNodes);
        Archive.Serialize("Origin", Origin);
        Archive.Serialize("TileWidth", TileWidth);

        // 구울 때 쓴 설정입니다. 기록하기 전에 저장한 데이터에는 없으므로, 없으면 기본값을 그대로 둡니다.
        if ((Archive.IsLoading() ? Archive.HasField("Settings") : mNavMesh != nullptr) && Archive.BeginObject("Settings")) {
            float CellSize{mBuildSettings.mCellSize.GetBase()};
            float CellHeight{mBuildSettings.mCellHeight.GetBase()};
            float AgentRadius{mBuildSettings.mAgentRadius.GetBase()};
            float AgentHeight{mBuildSettings.mAgentHeight.GetBase()};
            float AgentMaxClimb{mBuildSettings.mAgentMaxClimb.GetBase()};
            float AgentMaxSlope{Core::Math::ToDegrees(mBuildSettings.mAgentMaxSlope)};
            Uint32 TileSize{mBuildSettings.mTileSize};

            Archive.Serialize("CellSize", CellSize);
            Archive.Serialize("CellHeight", CellHeight);
            Archive.Serialize("AgentRadius", AgentRadius);
            Archive.Serialize("AgentHeight", AgentHeight);
            Archive.Serialize("AgentMaxClimb", AgentMaxClimb);
            Archive.Serialize("AgentMaxSlope", AgentMaxSlope);
            Archive.Serialize("TileSize", TileSize);
            Archive.EndObject();

            if (Archive.IsLoading() && !Archive.HasError()) {
                mBuildSettings.mCellSize = Core::FLength::FromBase(CellSize);
                mBuildSettings.mCellHeight = Core::FLength::FromBase(CellHeight);
                mBuildSettings.mAgentRadius = Core::FLength::FromBase(AgentRadius);
                mBuildSettings.mAgentHeight = Core::FLength::FromBase(AgentHeight);
                mBuildSettings.mAgentMaxClimb = Core::FLength::FromBase(AgentMaxClimb);
                mBuildSettings.mAgentMaxSlope = Core::Literals::operator""_deg(static_cast<long double>(AgentMaxSlope));
                mBuildSettings.mTileSize = TileSize;
            }
        }

        Uint32 Count{static_cast<Uint32>(Saved.size())};
        Core::TArray<Engine::FNavTileData> Tiles{};
        bool Usable{Version == SaveVersion};

        if (!Archive.BeginArray("Tiles", Count)) {
            return;
        }

        for (Uint32 Index{}; Index < Count && !Archive.HasError(); ++Index) {
            if (!Archive.BeginObject(std::to_string(Index))) {
                break;
            }

            Core::FString Text{};

            if (!Archive.IsLoading()) {
                Text = EncodeBase64(Saved[Index]->data, static_cast<std::size_t>(Saved[Index]->dataSize));
            }

            Uint32 ChunkCount{static_cast<Uint32>((Text.size() + TextChunkSize - 1) / TextChunkSize)};

            if (Archive.BeginArray("Data", ChunkCount)) {
                for (Uint32 Chunk{}; Chunk < ChunkCount && !Archive.HasError(); ++Chunk) {
                    Core::FString Part{};

                    if (!Archive.IsLoading()) {
                        Part = Text.substr(static_cast<std::size_t>(Chunk) * TextChunkSize, TextChunkSize);
                    }

                    Archive.Serialize(std::to_string(Chunk), Part);

                    if (Archive.IsLoading()) {
                        Text += Part;
                    }
                }

                Archive.EndArray();
            }

            Archive.EndObject();

            if (Archive.IsLoading() && Usable) {
                Tiles.push_back(DecodeTile(Text));
                Usable = Tiles.back().mData != nullptr;
            }
        }

        Archive.EndArray();

        if (!Archive.IsLoading() || Archive.HasError()) {
            return;
        }

        mNavMesh.reset();
        mQueryContext.reset();

        const float RecastOrigin[3]{Origin.x, Origin.y, Origin.z};
        Core::FString Error{};

        // 쓸 수 없는 데이터는 버립니다. 비어 있으면 첫 길찾기에서 다시 빌드합니다.
        if (Usable && Tiles.size() == Count) {
            SetTiles(RecastOrigin, TileWidth, std::move(Tiles), Error, MaxSearchNodes);
        }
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

                        Core::TArray<FVector>& Edges{IsOpenEdge(*Tile, Poly, PolyEdge) ? Geometry.mBoundaryEdges : Geometry.mInnerEdges};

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
