/**
 * @file FLandscapeMeshBuilder.cpp
 * @brief 지형 컴포넌트 메시 생성의 구현입니다.
 * @ingroup Asset
 */

#include "Asset/FLandscapeMeshBuilder.h"
#include "Asset/FHeightmap.h"
#include "Asset/FMeshData.h"
#include "Asset/LandscapeDataAccess.h"
#include "Core/Math/FVector.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace Asset {

    /**
     * @brief 서브섹션 크기에 따른 LOD 단계 수를 반환합니다.
     */
    Uint32 Asset::FLandscapeMeshBuilder::GetLODCount(Uint32 SubsectionSizeQuads) {
        if (!Asset::LandscapeDataAccess::IsValidSubsectionSizeQuads(SubsectionSizeQuads)) {
            return 0;
        }

        Uint32 Count{1};

        for (Uint32 Size{SubsectionSizeQuads}; Size > Asset::LandscapeDataAccess::MinSubsectionSizeQuads; Size /= 2) {
            ++Count;
        }

        return Count;
    }

    /**
     * @brief 컴포넌트 하나를 한 LOD로 그리는 삼각형 인덱스를 뒤에 덧붙입니다.
     */
    void Asset::FLandscapeMeshBuilder::AppendLODIndices(Uint32 SubsectionSizeQuads, Uint32 NumSubsections, const Asset::FLandscapeComponentLOD& LOD, Core::TArray<Uint32>& Indices) {
        using FEdge = Asset::FLandscapeComponentLOD;

        const Uint32 SubsectionSizeVerts{SubsectionSizeQuads + 1};
        const Uint32 ComponentSizeQuads{SubsectionSizeQuads * NumSubsections};
        const Uint32 Step{1u << LOD.mLOD};
        const Uint32 LODQuads{SubsectionSizeQuads / Step};

        // Value를 2^EdgeLOD의 배수로 내립니다. 서브섹션 경계는 모든 LOD 간격의 배수이므로 같은 서브섹션 안에 머뭅니다.
        const auto Snap{[](Uint32 Value, Uint32 EdgeLOD) {
            return (Value >> EdgeLOD) << EdgeLOD;
        }};

        Indices.reserve(Indices.size() + static_cast<std::size_t>(NumSubsections) * NumSubsections * LODQuads * LODQuads * 6);

        for (Uint32 SubY{}; SubY < NumSubsections; ++SubY) {
            for (Uint32 SubX{}; SubX < NumSubsections; ++SubX) {
                const Uint32 SubsectionBaseVertex{(SubY * NumSubsections + SubX) * SubsectionSizeVerts * SubsectionSizeVerts};
                const Uint32 SubsectionX{SubX * SubsectionSizeQuads};
                const Uint32 SubsectionY{SubY * SubsectionSizeQuads};

                // 컴포넌트 좌표 (X, Y)의 정점을, 경계 변 위에 있으면 그 변의 LOD 격자로 붙인 뒤 이 서브섹션의 정점 번호로 바꿉니다.
                const auto GetVertex{[&](Uint32 X, Uint32 Y) {
                    if (X == 0) {
                        Y = Snap(Y, LOD.mEdgeLODs[FEdge::EdgeMinX]);
                    } else if (X == ComponentSizeQuads) {
                        Y = Snap(Y, LOD.mEdgeLODs[FEdge::EdgeMaxX]);
                    }

                    if (Y == 0) {
                        X = Snap(X, LOD.mEdgeLODs[FEdge::EdgeMinY]);
                    } else if (Y == ComponentSizeQuads) {
                        X = Snap(X, LOD.mEdgeLODs[FEdge::EdgeMaxY]);
                    }

                    return SubsectionBaseVertex + (Y - SubsectionY) * SubsectionSizeVerts + (X - SubsectionX);
                }};

                const auto AddTriangle{[&Indices](Uint32 First, Uint32 Second, Uint32 Third) {
                    // 붙이기로 두 정점이 같아진 삼각형은 면적이 0이므로 그리지 않습니다.
                    if (First != Second && Second != Third && Third != First) {
                        Indices.insert(Indices.end(), {First, Second, Third});
                    }
                }};

                // 쿼드 한 칸이 Step개의 원래 쿼드를 덮도록 정점을 Step 간격으로 건너뜁니다.
                for (Uint32 QuadY{}; QuadY < LODQuads; ++QuadY) {
                    for (Uint32 QuadX{}; QuadX < LODQuads; ++QuadX) {
                        const Uint32 X0{SubsectionX + QuadX * Step};
                        const Uint32 Y0{SubsectionY + QuadY * Step};
                        const Uint32 TopLeft{GetVertex(X0, Y0)};
                        const Uint32 TopRight{GetVertex(X0 + Step, Y0)};
                        const Uint32 BottomLeft{GetVertex(X0, Y0 + Step)};
                        const Uint32 BottomRight{GetVertex(X0 + Step, Y0 + Step)};

                        AddTriangle(TopLeft, TopRight, BottomRight);
                        AddTriangle(TopLeft, BottomRight, BottomLeft);
                    }
                }
            }
        }
    }

    /**
     * @brief BuildComponent가 만든 정점마다 다음 LOD에서 놓일 높이와 법선을 구합니다.
     */
    bool Asset::FLandscapeMeshBuilder::BuildMorphVertices(Uint32 SubsectionSizeQuads, Uint32 NumSubsections, std::span<const FVector> Positions, std::span<const FVector> Normals, Core::TArray<Asset::FLandscapeMorphVertex>& Vertices) {
        using FEdge = Asset::FLandscapeComponentLOD;

        const Uint32 LODCount{GetLODCount(SubsectionSizeQuads)};

        if (LODCount == 0 || NumSubsections == 0 || NumSubsections > Asset::LandscapeDataAccess::MaxNumSubsections) {
            return false;
        }

        const Uint32 LastLOD{LODCount - 1};
        const Uint32 SubsectionSizeVerts{SubsectionSizeQuads + 1};
        const Uint32 ComponentSizeQuads{SubsectionSizeQuads * NumSubsections};
        const std::size_t VertexCount{static_cast<std::size_t>(NumSubsections) * NumSubsections * SubsectionSizeVerts * SubsectionSizeVerts};

        if (Positions.size() != VertexCount || Normals.size() != VertexCount) {
            return false;
        }

        // 좌표가 2로 몇 번 나누어지는지 셉니다. 0과 마지막 LOD 간격의 배수는 모든 LOD에 있으므로 LastLOD로 묶습니다.
        const auto GetLastLOD{[LastLOD](Uint32 Value) {
            return Value == 0 ? LastLOD : std::min(static_cast<Uint32>(std::countr_zero(Value)), LastLOD);
        }};

        Core::TArray<Asset::FLandscapeMorphVertex> Result(VertexCount);

        for (Uint32 SubY{}; SubY < NumSubsections; ++SubY) {
            for (Uint32 SubX{}; SubX < NumSubsections; ++SubX) {
                const Uint32 SubsectionBaseVertex{(SubY * NumSubsections + SubX) * SubsectionSizeVerts * SubsectionSizeVerts};
                const auto GetVertex{[&](Uint32 LocalX, Uint32 LocalY) {
                    return SubsectionBaseVertex + LocalY * SubsectionSizeVerts + LocalX;
                }};

                for (Uint32 LocalY{}; LocalY < SubsectionSizeVerts; ++LocalY) {
                    for (Uint32 LocalX{}; LocalX < SubsectionSizeVerts; ++LocalX) {
                        const Uint32 VertexLastLOD{std::min(GetLastLOD(LocalX), GetLastLOD(LocalY))};
                        Uint32 First{GetVertex(LocalX, LocalY)};
                        Uint32 Second{First};

                        // 마지막 LOD까지 남는 정점은 옮길 곳이 없으므로 자기 위치를 모핑 대상으로 둡니다.
                        if (VertexLastLOD < LastLOD) {
                            const Uint32 Half{1u << VertexLastLOD};
                            const Uint32 Step{Half << 1};
                            const bool OffX{LocalX % Step != 0};
                            const bool OffY{LocalY % Step != 0};

                            // 다음 LOD 격자에 없는 축만 반 간격씩 양쪽으로 벌리면 가로 변, 세로 변, TL → BR 대각선의 두 끝점이 됩니다.
                            First = GetVertex(OffX ? LocalX - Half : LocalX, OffY ? LocalY - Half : LocalY);
                            Second = GetVertex(OffX ? LocalX + Half : LocalX, OffY ? LocalY + Half : LocalY);
                        }

                        const FVector MorphNormal{(Normals[First] + Normals[Second]).Normalized()};
                        const Uint32 X{SubX * SubsectionSizeQuads + LocalX};
                        const Uint32 Y{SubY * SubsectionSizeQuads + LocalY};
                        Asset::FLandscapeMorphVertex& Vertex{Result[GetVertex(LocalX, LocalY)]};

                        Vertex.mMorphHeight = (Positions[First].z + Positions[Second].z) * 0.5f;
                        Vertex.mMorphNormal = {MorphNormal.x, MorphNormal.y, MorphNormal.z};
                        Vertex.mLastLOD = VertexLastLOD;
                        // 네 모서리는 두 변에 걸치지만 마지막 LOD까지 남아 모핑하지 않으므로 어느 변으로 두어도 같습니다.
                        Vertex.mEdge = X == 0 ? FEdge::EdgeMinX : X == ComponentSizeQuads ? FEdge::EdgeMaxX : Y == 0 ? FEdge::EdgeMinY : Y == ComponentSizeQuads ? FEdge::EdgeMaxY : Asset::FLandscapeMorphVertex::InteriorEdge;
                    }
                }
            }
        }

        Vertices = std::move(Result);

        return true;
    }

    /**
     * @brief 하이트맵의 지정한 컴포넌트 영역으로 위치·법선·탄젠트·UV·인덱스를 채웁니다.
     */
    bool Asset::FLandscapeMeshBuilder::BuildComponent(const Asset::FHeightmap& Heightmap, Core::FLength CellSize, Core::FLength MaxHeight, Uint32 SubsectionSizeQuads, Uint32 NumSubsections, Int32 HeightmapOffsetX, Int32 HeightmapOffsetY, Uint32 SectionBaseX, Uint32 SectionBaseY, Asset::FMeshData& MeshData, Core::FString& Error) {
        Error.clear();

        if (Heightmap.GetWidth() < 2 || Heightmap.GetHeight() < 2) {
            Error = "The heightmap must be at least 2x2 pixels";

            return false;
        }

        const float Spacing{CellSize.GetBase()};
        const float Amplitude{MaxHeight.GetBase()};

        if (!std::isfinite(Spacing) || Spacing <= 0.0f || !std::isfinite(Amplitude) || Amplitude < 0.0f) {
            Error = "The landscape cell size must be positive and the maximum height must not be negative";

            return false;
        }

        if (NumSubsections == 0 || NumSubsections > Asset::LandscapeDataAccess::MaxNumSubsections) {
            Error = "The landscape must have 1x1 or 2x2 sections per component";

            return false;
        }

        if (!Asset::LandscapeDataAccess::IsValidSubsectionSizeQuads(SubsectionSizeQuads)) {
            Error = "The landscape section size must be a power of two from 8 to 256 quads";

            return false;
        }

        const Uint32 SubsectionSizeVerts{SubsectionSizeQuads + 1};
        const std::size_t VertexCount{static_cast<std::size_t>(NumSubsections) * NumSubsections * SubsectionSizeVerts * SubsectionSizeVerts};

        Asset::FMeshData Result{};
        Core::TArray<FVector>& Positions{Result.GetPositions()};
        Core::TArray<FVector>& Normals{Result.GetNormals()};
        Core::TArray<FVector4>& Tangents{Result.GetTangents()};

        Result.GetUVChannels().resize(1);

        Core::TArray<FVector2>& UVs{Result.GetUVChannels().front()};

        Positions.reserve(VertexCount);
        Normals.reserve(VertexCount);
        Tangents.reserve(VertexCount);
        UVs.reserve(VertexCount);

        for (Uint32 SubY{}; SubY < NumSubsections; ++SubY) {
            for (Uint32 SubX{}; SubX < NumSubsections; ++SubX) {
                const Uint32 BaseX{SectionBaseX + SubX * SubsectionSizeQuads};
                const Uint32 BaseY{SectionBaseY + SubY * SubsectionSizeQuads};

                for (Uint32 LocalY{}; LocalY < SubsectionSizeVerts; ++LocalY) {
                    for (Uint32 LocalX{}; LocalX < SubsectionSizeVerts; ++LocalX) {
                        const Uint32 VertexX{BaseX + LocalX};
                        const Uint32 VertexY{BaseY + LocalY};
                        const FVector Normal{Asset::LandscapeDataAccess::GetLocalNormal(Heightmap, CellSize, MaxHeight, HeightmapOffsetX, HeightmapOffsetY, VertexX, VertexY)};

                        Positions.push_back(Asset::LandscapeDataAccess::GetLocalVertex(Heightmap, CellSize, MaxHeight, HeightmapOffsetX, HeightmapOffsetY, VertexX, VertexY));
                        Normals.push_back(Normal);
                        // 법선과 +Y의 외적은 +X 방향 접선 (1, 0, dh/dx)과 같은 방향입니다.
                        Tangents.emplace_back(FVector{Normal.z, 0.0f, -Normal.x}.Normalized(), 1.0f);
                        UVs.push_back(Asset::LandscapeDataAccess::GetHeightmapUV(Heightmap, HeightmapOffsetX, HeightmapOffsetY, VertexX, VertexY));
                    }
                }
            }
        }

        // CPU 메시는 피킹·물리가 쓰는 LOD 0만 가집니다. 삼각형의 정점 순서는 기본 Plane 프리미티브와 같아야 윗면이 앞면이 됩니다.
        AppendLODIndices(SubsectionSizeQuads, NumSubsections, Asset::FLandscapeComponentLOD::MakeUniform(0), Result.GetIndices());

        Result.ComputeBounds();
        MeshData = std::move(Result);

        return true;
    }

}
