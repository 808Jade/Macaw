/**
 * @file LandscapeDataAccess.h
 * @brief 하이트맵 정점의 지형 로컬 위치·높이·법선을 계산하는 공통 규칙입니다.
 * @ingroup Asset
 */

#pragma once

#include "Core/Literals/QuantityTypes.h"
#include "Core/Math/FVector.h"
#include "Core/Math/FVector2.h"
#include "Core/Types.h"

#include <cstdint>

namespace Asset {

    class FHeightmap;

    /**
     * @brief 하이트맵 정점의 지형 로컬 위치·높이·법선을 계산하는 공통 규칙입니다.
     * @details 언리얼 LandscapeDataAccess에 대응합니다. 메시 생성, 높이 질의, 물리 하이트필드, 내비게이션 입력이
     *          모두 이 규칙을 사용해야 서로 같은 지형을 봅니다.
     *
     *          정점 좌표 (X, Y)에서 하이트맵 오프셋을 빼면 하이트맵 픽셀 좌표이며, 이미지의 오른쪽이 +X, 아래쪽이 +Y입니다.
     *          언리얼과 같이 지형 로컬 원점은 정점 (0, 0)이고 높이는 +Z 방향입니다.
     *          하이트맵은 언리얼 임포트와 같이 지형 가운데에 두며(GetCenteredOffset), 하이트맵 밖의 정점은 가장 가까운 가장자리 픽셀의 높이를 사용합니다.
     * @ingroup Asset
     */
    namespace LandscapeDataAccess {

        /**
         * @brief 서브섹션 한 변의 최소 쿼드 수입니다. 언리얼의 7×7 섹션에 대응합니다.
         */
        inline constexpr Uint32 MinSubsectionSizeQuads{8};

        /**
         * @brief 서브섹션 한 변의 최대 쿼드 수입니다. 언리얼의 255×255 섹션에 대응합니다.
         */
        inline constexpr Uint32 MaxSubsectionSizeQuads{256};

        /**
         * @brief 새 지형의 기본 서브섹션 쿼드 수입니다. 언리얼의 63×63 섹션에 대응합니다.
         */
        inline constexpr Uint32 DefaultSubsectionSizeQuads{64};

        /**
         * @brief 컴포넌트 한 축의 최대 서브섹션 수입니다. 언리얼과 같이 1×1 또는 2×2만 허용합니다.
         */
        inline constexpr Uint32 MaxNumSubsections{2};

        /**
         * @brief 서브섹션 한 변의 쿼드 수로 쓸 수 있는 값인지 검사합니다.
         * @details 언리얼은 하이트맵 텍스처의 밉과 정점 수를 맞추기 위해 2^n - 1 쿼드를 사용하지만,
         *          LOD마다 정점을 하나씩 건너뛰는 Geo-mipmapping은 쿼드 수가 계속 반으로 나누어떨어져야 하므로 2^n 쿼드를 사용합니다.
         * @param SubsectionSizeQuads 검사할 쿼드 수입니다.
         * @return MinSubsectionSizeQuads 이상 MaxSubsectionSizeQuads 이하의 2의 거듭제곱이면 true입니다.
         */
        bool IsValidSubsectionSizeQuads(Uint32 SubsectionSizeQuads);

        /**
         * @brief 하이트맵 크기에 맞춰 한 축을 덮는 데 필요한 컴포넌트 수를 반환합니다.
         * @details 언리얼 새 랜드스케이프 창의 데이터에 맞추기와 같은 계산입니다.
         * @param HeightmapSize 한 축의 하이트맵 픽셀 수입니다.
         * @param SubsectionSizeQuads 서브섹션 한 변의 쿼드 수입니다.
         * @param NumSubsections 컴포넌트 한 축의 서브섹션 수입니다.
         * @return 컴포넌트 수이며, 픽셀이 2개 미만이거나 컴포넌트 크기가 0이면 0입니다.
         */
        Uint32 GetFitComponentCount(Uint32 HeightmapSize, Uint32 SubsectionSizeQuads, Uint32 NumSubsections);

        /**
         * @brief 하이트맵 원본 값을 지형 로컬 높이로 바꿉니다.
         * @details 언리얼 LandscapeDataAccess::GetLocalHeight에 대응합니다. 언리얼과 달리 값 0이 높이 0입니다.
         * @param Value 0부터 65535 사이의 하이트맵 값입니다.
         * @param MaxHeight 하이트맵 값 65535에 대응하는 높이입니다.
         * @return 지형 로컬 Z 높이입니다.
         */
        float GetLocalHeight(std::uint16_t Value, Core::FLength MaxHeight);

        /**
         * @brief 하이트맵을 지형 가운데에 두도록 정점 좌표에서 뺄 하이트맵 픽셀 오프셋을 반환합니다.
         * @details 언리얼 새 랜드스케이프 임포트의 ExpandCentered와 같이 (지형 해상도 - 하이트맵 크기) / 2입니다.
         *          지형이 하이트맵보다 넓으면 양쪽 바깥을 가장자리 높이로 채우고, 좁으면 양쪽을 같은 만큼 잘라 냅니다.
         * @param HeightmapSize 한 축의 하이트맵 픽셀 수입니다.
         * @param LandscapeSizeQuads 같은 축의 지형 전체 쿼드 수입니다.
         * @return 정점 좌표에서 빼면 하이트맵 픽셀 좌표가 되는 값이며 음수일 수 있습니다.
         */
        Int32 GetCenteredOffset(Uint32 HeightmapSize, Uint32 LandscapeSizeQuads);

        /**
         * @brief 정점의 하이트맵 값을 반환하며, 하이트맵 밖의 정점은 가장 가까운 가장자리 픽셀 값을 사용합니다.
         * @param Heightmap 비어 있지 않은 하이트맵입니다.
         * @param OffsetX GetCenteredOffset으로 구한 X 하이트맵 오프셋입니다.
         * @param OffsetY GetCenteredOffset으로 구한 Y 하이트맵 오프셋입니다.
         * @param VertexX 지형의 첫 정점부터 센 X 정점 좌표입니다.
         * @param VertexY 지형의 첫 정점부터 센 Y 정점 좌표입니다.
         * @return 0부터 65535 사이의 하이트맵 값입니다.
         */
        std::uint16_t GetHeightValue(const Asset::FHeightmap& Heightmap, Int32 OffsetX, Int32 OffsetY, Uint32 VertexX, Uint32 VertexY);

        /**
         * @brief 정점의 지형 로컬 위치를 반환합니다.
         * @param Heightmap 비어 있지 않은 하이트맵입니다.
         * @param CellSize 이웃한 정점 사이의 수평 간격입니다.
         * @param MaxHeight 하이트맵 값 65535에 대응하는 높이입니다.
         * @param OffsetX GetCenteredOffset으로 구한 X 하이트맵 오프셋입니다.
         * @param OffsetY GetCenteredOffset으로 구한 Y 하이트맵 오프셋입니다.
         * @param VertexX X 정점 좌표입니다.
         * @param VertexY Y 정점 좌표입니다.
         * @return 높이를 포함한 지형 로컬 위치입니다.
         */
        FVector GetLocalVertex(const Asset::FHeightmap& Heightmap, Core::FLength CellSize, Core::FLength MaxHeight, Int32 OffsetX, Int32 OffsetY, Uint32 VertexX, Uint32 VertexY);

        /**
         * @brief 정점의 법선을 하이트맵 전체 좌표의 중앙 차분으로 계산합니다.
         * @details 컴포넌트 경계 정점도 하이트맵 전체에서 이웃을 찾으므로 양쪽 컴포넌트의 법선이 같습니다.
         *          하이트맵의 바깥 가장자리에서만 자기 자신과의 한쪽 차분을 사용합니다.
         * @param Heightmap 비어 있지 않은 하이트맵입니다.
         * @param CellSize 이웃한 정점 사이의 수평 간격입니다.
         * @param MaxHeight 하이트맵 값 65535에 대응하는 높이입니다.
         * @param OffsetX GetCenteredOffset으로 구한 X 하이트맵 오프셋입니다.
         * @param OffsetY GetCenteredOffset으로 구한 Y 하이트맵 오프셋입니다.
         * @param VertexX X 정점 좌표입니다.
         * @param VertexY Y 정점 좌표입니다.
         * @return 단위 길이의 지형 로컬 법선입니다.
         */
        FVector GetLocalNormal(const Asset::FHeightmap& Heightmap, Core::FLength CellSize, Core::FLength MaxHeight, Int32 OffsetX, Int32 OffsetY, Uint32 VertexX, Uint32 VertexY);

        /**
         * @brief 정점의 하이트맵 전체 기준 UV를 반환합니다.
         * @details 하이트맵 범위를 0부터 1까지로 덮으므로 하이트맵과 같은 크기의 가중치 맵을 그대로 겹칠 수 있습니다.
         *          하이트맵 밖의 정점은 0과 1 사이로 제한합니다.
         * @param Heightmap 비어 있지 않은 하이트맵입니다.
         * @param OffsetX GetCenteredOffset으로 구한 X 하이트맵 오프셋입니다.
         * @param OffsetY GetCenteredOffset으로 구한 Y 하이트맵 오프셋입니다.
         * @param VertexX X 정점 좌표입니다.
         * @param VertexY Y 정점 좌표입니다.
         * @return 0부터 1 사이의 UV입니다.
         */
        FVector2 GetHeightmapUV(const Asset::FHeightmap& Heightmap, Int32 OffsetX, Int32 OffsetY, Uint32 VertexX, Uint32 VertexY);

    }

}
