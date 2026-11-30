/**
 * @file FLandscapeMeshBuilder.h
 * @brief 하이트맵에서 지형 컴포넌트 하나의 CPU 메시 데이터를 만드는 생성기입니다.
 * @ingroup Asset
 */

#pragma once

#include "Core/Literals/QuantityTypes.h"
#include "Core/Types.h"

namespace Asset {

    struct FMeshData;
    class FHeightmap;

    /**
     * @brief 지형 컴포넌트 하나를 서브섹션 단위 격자 메시로 만듭니다.
     * @ingroup Asset
     */
    class FLandscapeMeshBuilder {
    public:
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
