/**
 * @file LandscapeDataAccess.cpp
 * @brief 하이트맵 정점의 지형 로컬 위치·높이·법선 계산의 구현입니다.
 * @ingroup Asset
 */

#include "Asset/LandscapeDataAccess.h"
#include "Asset/FHeightmap.h"

#include <algorithm>
#include <limits>

namespace Asset {

    namespace LandscapeDataAccess {

        /**
         * @brief 서브섹션 한 변의 쿼드 수로 쓸 수 있는 값인지 검사합니다.
         */
        bool IsValidSubsectionSizeQuads(Uint32 SubsectionSizeQuads) {
            return SubsectionSizeQuads >= MinSubsectionSizeQuads && SubsectionSizeQuads <= MaxSubsectionSizeQuads && (SubsectionSizeQuads & (SubsectionSizeQuads - 1)) == 0;
        }

        /**
         * @brief 하이트맵 크기에 맞춰 한 축을 덮는 데 필요한 컴포넌트 수를 반환합니다.
         */
        Uint32 GetFitComponentCount(Uint32 HeightmapSize, Uint32 SubsectionSizeQuads, Uint32 NumSubsections) {
            const Uint32 ComponentSizeQuads{SubsectionSizeQuads * NumSubsections};

            if (HeightmapSize < 2 || ComponentSizeQuads == 0) {
                return 0;
            }

            // 쿼드 수(픽셀 수 - 1)를 컴포넌트 크기로 나눈 값의 올림입니다.
            return (HeightmapSize - 2) / ComponentSizeQuads + 1;
        }

        /**
         * @brief 하이트맵 원본 값을 지형 로컬 높이로 바꿉니다.
         */
        float GetLocalHeight(std::uint16_t Value, Core::FLength MaxHeight) {
            return static_cast<float>(Value) * MaxHeight.GetBase() / static_cast<float>(std::numeric_limits<std::uint16_t>::max());
        }

        /**
         * @brief 하이트맵을 지형 가운데에 두도록 정점 좌표에서 뺄 하이트맵 픽셀 오프셋을 반환합니다.
         */
        Int32 GetCenteredOffset(Uint32 HeightmapSize, Uint32 LandscapeSizeQuads) {
            // 언리얼 TransformImportDataInternal과 같이 정수 나눗셈으로 0쪽으로 버립니다.
            return (static_cast<Int32>(LandscapeSizeQuads + 1) - static_cast<Int32>(HeightmapSize)) / 2;
        }

        /**
         * @brief 정점 좌표를 하이트맵 범위 안의 픽셀 좌표로 바꿉니다.
         * @param Vertex 정점 좌표입니다.
         * @param Offset GetCenteredOffset으로 구한 오프셋입니다.
         * @param Size 같은 축의 하이트맵 픽셀 수입니다.
         * @return 0부터 Size - 1 사이의 픽셀 좌표입니다.
         */
        static Uint32 ToPixel(Uint32 Vertex, Int32 Offset, Uint32 Size) {
            return static_cast<Uint32>(std::clamp<Int32>(static_cast<Int32>(Vertex) - Offset, 0, static_cast<Int32>(Size) - 1));
        }

        /**
         * @brief 정점의 하이트맵 값을 반환하며, 하이트맵 밖의 정점은 가장 가까운 가장자리 픽셀 값을 사용합니다.
         */
        std::uint16_t GetHeightValue(const Asset::FHeightmap& Heightmap, Int32 OffsetX, Int32 OffsetY, Uint32 VertexX, Uint32 VertexY) {
            return Heightmap.GetValue(ToPixel(VertexX, OffsetX, Heightmap.GetWidth()), ToPixel(VertexY, OffsetY, Heightmap.GetHeight()));
        }

        /**
         * @brief 정점의 지형 로컬 위치를 반환합니다.
         */
        FVector GetLocalVertex(const Asset::FHeightmap& Heightmap, Core::FLength CellSize, Core::FLength MaxHeight, Int32 OffsetX, Int32 OffsetY, Uint32 VertexX, Uint32 VertexY) {
            const float Spacing{CellSize.GetBase()};

            return {Spacing * static_cast<float>(VertexX), Spacing * static_cast<float>(VertexY), GetLocalHeight(GetHeightValue(Heightmap, OffsetX, OffsetY, VertexX, VertexY), MaxHeight)};
        }

        /**
         * @brief 정점의 법선을 하이트맵 전체 좌표의 중앙 차분으로 계산합니다.
         */
        FVector GetLocalNormal(const Asset::FHeightmap& Heightmap, Core::FLength CellSize, Core::FLength MaxHeight, Int32 OffsetX, Int32 OffsetY, Uint32 VertexX, Uint32 VertexY) {
            const Uint32 Width{Heightmap.GetWidth()};
            const Uint32 Height{Heightmap.GetHeight()};

            // 하이트맵 밖의 정점은 가장자리 픽셀과 같은 높이이므로 그 픽셀의 법선을 사용합니다.
            const Uint32 X{ToPixel(VertexX, OffsetX, Width)};
            const Uint32 Y{ToPixel(VertexY, OffsetY, Height)};
            const Uint32 Left{X > 0 ? X - 1 : X};
            const Uint32 Right{X + 1 < Width ? X + 1 : X};
            const Uint32 Up{Y > 0 ? Y - 1 : Y};
            const Uint32 Down{Y + 1 < Height ? Y + 1 : Y};
            const float Spacing{CellSize.GetBase()};
            const auto GetHeight{[&Heightmap, MaxHeight](Uint32 SampleX, Uint32 SampleY) {
                return GetLocalHeight(Heightmap.GetValue(SampleX, SampleY), MaxHeight);
            }};

            const float SlopeX{(GetHeight(Right, Y) - GetHeight(Left, Y)) / (Spacing * static_cast<float>(std::max<Uint32>(Right - Left, 1)))};
            const float SlopeY{(GetHeight(X, Down) - GetHeight(X, Up)) / (Spacing * static_cast<float>(std::max<Uint32>(Down - Up, 1)))};

            // 표면 z = h(x, y)의 두 접선 (1, 0, dh/dx)와 (0, 1, dh/dy)의 외적입니다.
            return FVector{-SlopeX, -SlopeY, 1.0f}.Normalized();
        }

        /**
         * @brief 정점의 하이트맵 전체 기준 UV를 반환합니다.
         */
        FVector2 GetHeightmapUV(const Asset::FHeightmap& Heightmap, Int32 OffsetX, Int32 OffsetY, Uint32 VertexX, Uint32 VertexY) {
            const Uint32 Width{Heightmap.GetWidth()};
            const Uint32 Height{Heightmap.GetHeight()};

            return {static_cast<float>(ToPixel(VertexX, OffsetX, Width)) / static_cast<float>(std::max<Uint32>(Width - 1, 1)), static_cast<float>(ToPixel(VertexY, OffsetY, Height)) / static_cast<float>(std::max<Uint32>(Height - 1, 1))};
        }

    }

}
