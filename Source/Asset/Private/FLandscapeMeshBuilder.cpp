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

#include <cmath>
#include <utility>

namespace Asset {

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
        const std::size_t IndexCount{static_cast<std::size_t>(NumSubsections) * NumSubsections * SubsectionSizeQuads * SubsectionSizeQuads * 6};

        Asset::FMeshData Result{};
        Core::TArray<FVector>& Positions{Result.GetPositions()};
        Core::TArray<FVector>& Normals{Result.GetNormals()};
        Core::TArray<FVector4>& Tangents{Result.GetTangents()};
        Core::TArray<Uint32>& Indices{Result.GetIndices()};

        Result.GetUVChannels().resize(1);

        Core::TArray<FVector2>& UVs{Result.GetUVChannels().front()};

        Positions.reserve(VertexCount);
        Normals.reserve(VertexCount);
        Tangents.reserve(VertexCount);
        UVs.reserve(VertexCount);
        Indices.reserve(IndexCount);

        for (Uint32 SubY{}; SubY < NumSubsections; ++SubY) {
            for (Uint32 SubX{}; SubX < NumSubsections; ++SubX) {
                const Uint32 SubsectionBaseVertex{static_cast<Uint32>(Positions.size())};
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

                // 삼각형의 정점 순서는 기본 Plane 프리미티브와 같아야 윗면이 앞면이 됩니다.
                for (Uint32 LocalY{}; LocalY < SubsectionSizeQuads; ++LocalY) {
                    for (Uint32 LocalX{}; LocalX < SubsectionSizeQuads; ++LocalX) {
                        const Uint32 TopLeft{SubsectionBaseVertex + LocalY * SubsectionSizeVerts + LocalX};
                        const Uint32 TopRight{TopLeft + 1};
                        const Uint32 BottomLeft{TopLeft + SubsectionSizeVerts};
                        const Uint32 BottomRight{BottomLeft + 1};

                        Indices.insert(Indices.end(), {TopLeft, TopRight, BottomRight, TopLeft, BottomRight, BottomLeft});
                    }
                }
            }
        }

        Result.ComputeBounds();
        MeshData = std::move(Result);

        return true;
    }

}
