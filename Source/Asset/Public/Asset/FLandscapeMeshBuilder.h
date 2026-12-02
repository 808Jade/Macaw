/**
 * @file FLandscapeMeshBuilder.h
 * @brief 하이트맵에서 지형 컴포넌트 하나의 CPU 메시 데이터를 만드는 생성기입니다.
 * @ingroup Asset
 */

#pragma once

#include "Core/Literals/QuantityTypes.h"
#include "Core/Math/FVector.h"
#include "Core/Types.h"

#include <span>

namespace Asset {

    struct FMeshData;
    class FHeightmap;

    /**
     * @brief 컴포넌트 하나를 그릴 LOD와 네 경계 변의 LOD입니다.
     * @details 변의 LOD(EdgeLOD)는 언리얼과 같이 max(내 LOD, 그 변 이웃의 LOD)입니다. 변의 LOD가 내 LOD보다 크면
     *          그 변의 경계 정점을 이웃의 거친 격자에 붙여 crack을 막습니다. 변 순서는 정점 좌표 기준 -X, +X, -Y, +Y입니다.
     * @ingroup Asset
     */
    struct FLandscapeComponentLOD {
    public:
        /**
         * @brief 정점 X 좌표가 0인 변의 번호입니다.
         */
        static constexpr Index_t EdgeMinX{0};

        /**
         * @brief 정점 X 좌표가 컴포넌트 크기인 변의 번호입니다.
         */
        static constexpr Index_t EdgeMaxX{1};

        /**
         * @brief 정점 Y 좌표가 0인 변의 번호입니다.
         */
        static constexpr Index_t EdgeMinY{2};

        /**
         * @brief 정점 Y 좌표가 컴포넌트 크기인 변의 번호입니다.
         */
        static constexpr Index_t EdgeMaxY{3};

        /**
         * @brief 컴포넌트 내부를 그리는 LOD입니다.
         */
        Uint32 mLOD{};

        /**
         * @brief 변마다 경계 정점을 붙일 LOD이며 mLOD 이상입니다.
         */
        Core::TStaticArray<Uint32, 4> mEdgeLODs{};

        /**
         * @brief 컴포넌트 내부 정점을 다음 LOD 위치로 옮기는 비율이며 0 이상 1 미만입니다.
         * @details 실수 LOD의 소수부입니다. 인덱스 구간 선택에는 쓰지 않고 정점 셰이더의 LOD 모핑에만 씁니다.
         */
        float mMorphAlpha{};

        /**
         * @brief 변마다 경계 정점을 다음 LOD 위치로 옮기는 비율이며 0 이상 1 미만입니다.
         * @details max(내 실수 LOD, 그 변 이웃의 실수 LOD)의 소수부입니다. 양쪽 컴포넌트가 같은 값을 쓰므로 모핑 중에도 경계가 벌어지지 않습니다.
         */
        Core::TStaticArray<float, 4> mEdgeMorphAlphas{};

        /**
         * @brief 네 변이 모두 내부와 같은 LOD여서 경계를 바꿀 필요가 없는지 반환합니다.
         * @return 모든 변의 LOD가 mLOD와 같으면 true입니다.
         */
        bool HasUniformEdges() const {
            return mEdgeLODs[0] == mLOD && mEdgeLODs[1] == mLOD && mEdgeLODs[2] == mLOD && mEdgeLODs[3] == mLOD;
        }

        /**
         * @brief 이 LOD 조합을 인덱스 변형 캐시의 키 하나로 묶습니다.
         * @return LOD마다 4bit를 쓰는 키입니다.
         */
        Uint32 MakeKey() const {
            return mLOD | (mEdgeLODs[0] << 4) | (mEdgeLODs[1] << 8) | (mEdgeLODs[2] << 12) | (mEdgeLODs[3] << 16);
        }

        /**
         * @brief 네 변이 모두 같은 LOD인 조합을 만듭니다.
         * @param LOD 내부와 네 변의 LOD입니다.
         * @return 경계를 바꾸지 않는 LOD 조합입니다.
         */
        static FLandscapeComponentLOD MakeUniform(Uint32 LOD) {
            return {LOD, {LOD, LOD, LOD, LOD}, 0.0f, {}};
        }
    };

    /**
     * @brief LandscapeComponent 정점 하나가 다음 LOD에서 놓일 위치와 법선입니다.
     * @details Geo-mipmapping에서 LOD L의 정점 중 일부는 LOD L+1에 없습니다. 그 정점이 LOD L+1에서는 거친 삼각형의 변 위에 놓이므로,
     *          변의 두 끝점 높이를 평균하면 LOD L+1 표면 위의 높이가 됩니다. 정점 셰이더는 LOD L로 그릴 때 이 높이로 소수부만큼 옮겨
     *          LOD가 바뀌는 순간 모양이 튀지 않게 합니다. 정점 셰이더가 SV_VertexID로 읽으므로 메시 정점과 같은 순서이며,
     *          Engine/Shaders/LandscapeMorph.hlsli의 FLandscapeMorphVertex와 배치가 같아야 합니다.
     * @ingroup Asset
     */
    struct FLandscapeMorphVertex {
    public:
        /**
         * @brief 컴포넌트 경계 변 위에 있지 않은 정점의 mEdge 값입니다.
         */
        static constexpr Uint32 InteriorEdge{4};

        /**
         * @brief 이 정점을 LOD mLastLOD + 1 표면 위로 옮긴 높이(로컬 Z)입니다.
         */
        float mMorphHeight{};

        /**
         * @brief LOD mLastLOD + 1 표면 위로 옮긴 위치의 로컬 법선입니다.
         */
        Core::TStaticArray<float, 3> mMorphNormal{};

        /**
         * @brief 이 정점이 있는 마지막 LOD입니다. 이 LOD로 그릴 때만 모핑하며, 마지막 LOD까지 남는 정점은 모핑하지 않습니다.
         */
        Uint32 mLastLOD{};

        /**
         * @brief 정점이 놓인 컴포넌트 경계 변(FLandscapeComponentLOD::EdgeMinX 등)이며, 경계가 아니면 InteriorEdge입니다.
         */
        Uint32 mEdge{InteriorEdge};
    };

    static_assert(sizeof(Asset::FLandscapeMorphVertex) == 24);

    /**
     * @brief 지형 컴포넌트 하나를 서브섹션 단위 격자 메시로 만듭니다.
     * @ingroup Asset
     */
    class FLandscapeMeshBuilder {
    public:
        /**
         * @brief 가장 큰 서브섹션(256쿼드)이 가지는 LOD 단계 수입니다.
         * @details LOD마다 정점 간격이 2배가 되며, 서브섹션이 LandscapeDataAccess::MinSubsectionSizeQuads 쿼드가 될 때까지 내려갑니다. 256 → 128 → 64 → 32 → 16 → 8입니다.
         */
        static constexpr Uint32 MaxLODCount{6};

        /**
         * @brief 서브섹션 크기에 따른 LOD 단계 수를 반환합니다.
         * @details 언리얼은 1쿼드까지 내려가지만, 여기서는 서브섹션 한 변이 LandscapeDataAccess::MinSubsectionSizeQuads 쿼드가 되는 LOD까지만 만듭니다.
         * @param SubsectionSizeQuads LandscapeDataAccess::IsValidSubsectionSizeQuads를 만족하는 쿼드 수입니다.
         * @return 64쿼드면 4(LOD 0~3)이며, 유효하지 않은 크기면 0입니다.
         */
        static Uint32 GetLODCount(Uint32 SubsectionSizeQuads);

        /**
         * @brief 컴포넌트 하나를 한 LOD로 그리는 삼각형 인덱스를 뒤에 덧붙입니다.
         * @details Geo-mipmapping의 LOD L은 정점을 2^L 간격으로 건너뛰어 이은 격자입니다. 정점 배치는 BuildComponent와 같으므로
         *          (서브섹션마다 (SubsectionSizeQuads + 1)² 정점, 행 우선) 모든 컴포넌트가 이 인덱스를 공유할 수 있습니다.
         *          삼각형 순서는 LOD 0과 같은 TL·TR·BR / TL·BR·BL입니다.
         *
         *          변의 LOD가 내부 LOD보다 크면 그 변 위 정점의 변 방향 좌표를 2^EdgeLOD의 배수로 내려(floor) 이웃의 거친 정점에 붙입니다.
         *          경계가 이웃과 같은 정점을 잇는 같은 직선이 되어 T-junction과 crack이 사라집니다. 정점이 변을 따라서만 움직이므로
         *          삼각형이 뒤집히지 않으며, 두 인덱스가 같아져 면적이 0이 된 삼각형은 넣지 않습니다.
         * @param SubsectionSizeQuads LandscapeDataAccess::IsValidSubsectionSizeQuads를 만족하는 쿼드 수입니다.
         * @param NumSubsections 컴포넌트 한 축의 서브섹션 수이며 1 또는 2입니다.
         * @param LOD 내부 LOD와 변의 LOD이며, 모두 GetLODCount보다 작고 변의 LOD는 내부 LOD 이상이어야 합니다.
         * @param[in,out] Indices 인덱스를 덧붙일 배열입니다.
         */
        static void AppendLODIndices(Uint32 SubsectionSizeQuads, Uint32 NumSubsections, const Asset::FLandscapeComponentLOD& LOD, Core::TArray<Uint32>& Indices);

        /**
         * @brief BuildComponent가 만든 정점마다 다음 LOD에서 놓일 높이와 법선을 구합니다.
         * @details 서브섹션 로컬 좌표 (x, y)의 정점은 x와 y가 모두 2^L의 배수인 LOD L까지 있으므로, 마지막 LOD는 min(x의 2 인수 개수, y의 2 인수 개수)입니다.
         *          h = 2^L일 때 그 정점은 LOD L+1 격자에서 다음 두 점을 잇는 선분의 가운데에 놓입니다.
         *          - x만 2h의 배수가 아니면 가로 변: (x − h, y)와 (x + h, y)
         *          - y만 2h의 배수가 아니면 세로 변: (x, y − h)와 (x, y + h)
         *          - 둘 다 아니면 쿼드 가운데: AppendLODIndices의 대각선이 TL → BR이므로 (x − h, y − h)와 (x + h, y + h)
         *          두 점의 높이 평균이 LOD L+1 표면의 높이이고, 법선은 두 법선의 평균을 정규화합니다. 경계 변 위의 정점은 변 방향 이웃만 쓰므로
         *          이웃 컴포넌트의 같은 정점과 모핑 높이가 같습니다.
         * @param SubsectionSizeQuads LandscapeDataAccess::IsValidSubsectionSizeQuads를 만족하는 쿼드 수입니다.
         * @param NumSubsections 컴포넌트 한 축의 서브섹션 수이며 1 또는 2입니다.
         * @param Positions BuildComponent 정점 순서의 로컬 위치입니다.
         * @param Normals BuildComponent 정점 순서의 로컬 법선입니다.
         * @param[out] Vertices 정점마다 하나씩 모핑 정보를 받습니다. 실패하면 바뀌지 않습니다.
         * @return 서브섹션 구성이 유효하고 위치·법선 수가 정점 배치와 맞으면 true입니다.
         */
        static bool BuildMorphVertices(Uint32 SubsectionSizeQuads, Uint32 NumSubsections, std::span<const FVector> Positions, std::span<const FVector> Normals, Core::TArray<Asset::FLandscapeMorphVertex>& Vertices);

        /**
         * @brief 하이트맵의 지정한 컴포넌트 영역으로 위치·법선·탄젠트·UV·인덱스를 채웁니다.
         * @details 서브섹션을 행 우선 순서로 이어 붙이며, 서브섹션마다 (SubsectionSizeQuads + 1)² 정점을 가집니다.
         *          서브섹션 경계 정점은 양쪽에 중복됩니다. 모든 컴포넌트의 정점 배치가 같으므로 LOD 인덱스를 컴포넌트끼리 공유할 수 있습니다.
         *
         *          위치는 SectionBase 오프셋을 포함한 지형 로컬 좌표이므로 메시 경계 상자가 곧 컴포넌트의 경계 상자입니다.
         *          위치·법선·UV 규칙은 LandscapeDataAccess를 따르고, 인덱스는 LOD 0 삼각형입니다.
         *          서브메시와 재질 슬롯은 비워 두며 UStaticMesh::SetMeshData가 기본값을 채웁니다.
         * @param Heightmap 비어 있지 않은 하이트맵입니다.
         * @param CellSize 이웃한 정점 사이의 수평 간격이며 0보다 커야 합니다.
         * @param MaxHeight 하이트맵 값 65535에 대응하는 높이이며 0 이상이어야 합니다.
         * @param SubsectionSizeQuads 서브섹션 한 변의 쿼드 수이며 LandscapeDataAccess::IsValidSubsectionSizeQuads를 만족해야 합니다.
         * @param NumSubsections 컴포넌트 한 축의 서브섹션 수이며 1 또는 2입니다.
         * @param HeightmapOffsetX LandscapeDataAccess::GetCenteredOffset으로 구한 X 하이트맵 오프셋입니다.
         * @param HeightmapOffsetY LandscapeDataAccess::GetCenteredOffset으로 구한 Y 하이트맵 오프셋입니다.
         * @param SectionBaseX 지형의 첫 정점부터 컴포넌트의 첫 정점까지의 X 쿼드 수입니다.
         * @param SectionBaseY 지형의 첫 정점부터 컴포넌트의 첫 정점까지의 Y 쿼드 수입니다.
         * @param[out] MeshData 생성한 메시를 받습니다. 실패하면 바뀌지 않습니다.
         * @param[out] Error 실패 원인을 받을 오류 문자열입니다.
         * @return 생성에 성공하면 true입니다.
         */
        static bool BuildComponent(const Asset::FHeightmap& Heightmap, Core::FLength CellSize, Core::FLength MaxHeight, Uint32 SubsectionSizeQuads, Uint32 NumSubsections, Int32 HeightmapOffsetX, Int32 HeightmapOffsetY, Uint32 SectionBaseX, Uint32 SectionBaseY, Asset::FMeshData& MeshData, Core::FString& Error);
    };

}
