/**
 * @file FNewLandscapeSettings.h
 * @brief 새 랜드스케이프 창에서 정한 지형 생성 설정입니다.
 * @ingroup Editor
 */

#pragma once

#include "Core/Literals/QuantityTypes.h"
#include "Core/Math/FTransform.h"
#include "Core/Types.h"

namespace Editor {

    /**
     * @brief 새 랜드스케이프 창에서 정한 지형 액터의 배치와 지형 설정입니다.
     * @details 언리얼 ULandscapeEditorObject의 NewLandscape_* 설정에 대응합니다.
     *          언리얼의 스케일 X·Y는 정점 간격(mCellSize), 스케일 Z는 높이 배율(mMaxHeight)에 해당합니다.
     * @ingroup Editor
     */
    struct FNewLandscapeSettings {
    public:
        /**
         * @brief 지형 액터의 위치와 회전이며, 위치는 지형의 첫 정점입니다.
         */
        FTransform mTransform{};

        /**
         * @brief 콘텐츠 폴더 기준의 16bit 흑백 PNG 하이트맵 경로입니다.
         */
        Core::FString mHeightmapPath{};

        /**
         * @brief 모든 지형 컴포넌트에 적용할 머티리얼의 콘텐츠 경로이며 비어 있으면 기본 머티리얼을 사용합니다.
         */
        Core::FString mMaterialPath{};

        /**
         * @brief 이웃한 정점 사이의 수평 간격입니다.
         */
        Core::FLength mCellSize{};

        /**
         * @brief 하이트맵 값 65535에 대응하는 높이입니다.
         */
        Core::FLength mMaxHeight{};

        /**
         * @brief 서브섹션 한 변의 쿼드 수이며 8부터 256 사이의 2의 거듭제곱입니다.
         */
        Uint32 mSubsectionSizeQuads{64};

        /**
         * @brief 컴포넌트 한 축의 서브섹션 수이며 1 또는 2입니다.
         */
        Uint32 mNumSubsections{1};

        /**
         * @brief X축 컴포넌트 수이며 기본값은 언리얼과 같은 8입니다.
         */
        Uint32 mComponentCountX{8};

        /**
         * @brief Y축 컴포넌트 수이며 기본값은 언리얼과 같은 8입니다.
         */
        Uint32 mComponentCountY{8};
    };

}
