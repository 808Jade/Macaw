/**
 * @file FHeightmap.h
 * @brief PNG에서 읽은 16bit CPU 높이 배열입니다.
 * @ingroup Asset
 */

#pragma once

#include "Core/Types.h"

#include <cstdint>
#include <filesystem>

namespace Asset {

    /**
     * @brief 지형의 격자 높이로 사용하는 16bit 값의 2차원 배열입니다. 8bit 원본은 16bit 범위로 늘려 보관합니다.
     * @details 값은 행 우선 순서로 저장하며, 첫 행은 이미지의 위쪽 행입니다.
     * @ingroup Asset
     */
    class FHeightmap {
    public:
        /**
         * @brief PNG 파일을 읽어 높이 배열을 교체합니다.
         * @details 16bit 회색조를 권장합니다. 8bit는 값을 ×257로 늘려 0~65535 범위로 읽으며(정보량은 그대로라 계단이 남습니다), 채널이 여러 개이면 휘도 1채널로 변환합니다. 감마 변환은 하지 않으므로 PNG에 저장된 값이 그대로 높이 값이 됩니다.
         * @param Path 읽을 PNG 파일의 경로입니다.
         * @param[out] Error 실패 원인을 받을 오류 문자열입니다.
         * @return 읽기에 성공하면 true입니다. 실패하면 false이며 기존 데이터는 바뀌지 않습니다.
         */
        bool LoadFromFile(const std::filesystem::path& Path, Core::FString& Error);

        /**
         * @brief 원본 파일의 채널당 비트 수를 반환합니다.
         * @return 16이면 16bit 원본이고, 8이면 8bit 원본을 ×257로 늘려 읽은 것입니다. 읽은 데이터가 없으면 0입니다.
         */
        Uint32 GetSourceBitDepth() const;

        /**
         * @brief 원본 파일의 채널 수를 반환합니다.
         * @return 1이면 회색조이고, 2 이상이면 휘도 1채널로 변환해 읽은 것입니다. 읽은 데이터가 없으면 0입니다.
         */
        Uint32 GetSourceChannels() const;

        /**
         * @brief 가로 픽셀 수를 반환합니다.
         * @return 가로 픽셀 수이며, 읽은 데이터가 없으면 0입니다.
         */
        Uint32 GetWidth() const;

        /**
         * @brief 세로 픽셀 수를 반환합니다.
         * @return 세로 픽셀 수이며, 읽은 데이터가 없으면 0입니다.
         */
        Uint32 GetHeight() const;

        /**
         * @brief 지정한 픽셀의 높이 값을 반환합니다.
         * @param X 왼쪽부터 센 열이며 GetWidth()보다 작아야 합니다.
         * @param Y 위쪽부터 센 행이며 GetHeight()보다 작아야 합니다.
         * @return 0부터 65535 사이의 원본 높이 값입니다.
         */
        std::uint16_t GetValue(Uint32 X, Uint32 Y) const;

    private:
        /**
         * @brief 원본 파일의 채널당 비트 수입니다.
         */
        Uint32 mSourceBitDepth{};

        /**
         * @brief 원본 파일의 채널 수입니다.
         */
        Uint32 mSourceChannels{};

        /**
         * @brief 가로 픽셀 수입니다.
         */
        Uint32 mWidth{};

        /**
         * @brief 세로 픽셀 수입니다.
         */
        Uint32 mHeight{};

        /**
         * @brief 행 우선 순서의 높이 값입니다.
         */
        Core::TArray<std::uint16_t> mValues{};
    };

}
