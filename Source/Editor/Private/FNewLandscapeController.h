/**
 * @file FNewLandscapeController.h
 * @brief 하이트맵과 지형 구성을 정해 지형 액터를 만드는 새 랜드스케이프 창입니다.
 * @ingroup Editor
 */

#pragma once

#include "Asset/FHeightmap.h"
#include "Core/Math/FVector.h"
#include "Core/Types.h"
#include "Editor/FAssetPicker.h"
#include "Editor/FNewLandscapeSettings.h"
#include "Editor/Widget/FEditorContextWidget.h"

#include <filesystem>
#include <functional>

namespace Platform {
    class FWindowsApplication;
}

namespace Engine {
    class FPrimitiveDrawInterface;
}

namespace Editor {
    class FEditorContext;
    class FEditorAssetCatalog;
    class FAssetThumbnailCache;
}

namespace Editor {

    /**
     * @brief 언리얼 새 랜드스케이프 창처럼 하이트맵 파일·머티리얼·배치·컴포넌트 구성을 정한 뒤 지형 액터를 만드는 에디터 패널입니다.
     * @details 다른 패널처럼 도킹할 수 있으며, 액터 배치에서 지형을 고르면 바로 만들지 않고 이 패널을 엽니다.
     *          패널이 보이는 동안 언리얼처럼 만들어질 지형의 컴포넌트·섹션 경계를 뷰포트에 미리 그립니다.
     *          섹션 크기(8~256의 2^n 쿼드), 컴포넌트별 섹션(1×1 또는 2×2), 컴포넌트 수로 전체 해상도를 정합니다.
     * @ingroup Editor
     */
    class FNewLandscapeController final : public Editor::FEditorContextWidget {
    public:
        /**
         * @brief 새 랜드스케이프 창이 사용할 편집 서비스를 연결합니다.
         * @param[in] Context 지형 액터를 만들 에디터 컨텍스트의 비소유 주소이며 패널이 보관합니다.
         * @param[in] Platform 파일 선택 대화상자의 부모 창을 제공하는 플랫폼 애플리케이션의 비소유 주소입니다.
         * @param[in] Catalog 머티리얼 선택기에 표시할 에셋 목록입니다.
         * @param[in] Thumbnails 머티리얼 선택기에 표시할 썸네일 캐시입니다.
         */
        FNewLandscapeController(Editor::FEditorContext* Context, Platform::FWindowsApplication* Platform, Editor::FEditorAssetCatalog& Catalog, Editor::FAssetThumbnailCache& Thumbnails);

        /**
         * @brief 패널 상태를 정리합니다.
         */
        ~FNewLandscapeController() override;

    public:
        /**
         * @brief 프로젝트 콘텐츠에 파일을 복사했을 때 호출할 콜백을 지정합니다.
         * @param[in] Handler 콘텐츠 목록을 새로 고칠 콜백이며 비어 있으면 해제합니다.
         */
        void SetContentChangedHandler(std::function<void()> Handler);

        /**
         * @brief 임포트에 성공하거나 취소했을 때 패널을 닫을 콜백을 지정합니다.
         * @param[in] Handler 패널을 숨길 콜백이며 비어 있으면 해제합니다.
         */
        void SetCloseHandler(std::function<void()> Handler);

        /**
         * @brief 패널을 열기 전에 지형 중심 위치와 회전을 배치 변환으로 바꿉니다.
         * @param[in] Placement 지형 중심의 기본 위치와 지형 회전으로 사용할 배치 변환입니다.
         */
        void Open(const FTransform& Placement);

        /**
         * @brief 만들어질 지형의 컴포넌트·섹션 경계를 선분으로 수집합니다. 패널이 보일 때 호출합니다.
         * @details 하이트맵을 골랐으면 선분이 하이트맵 높이를 따르고, 아니면 평면에 그립니다.
         *          컴포넌트 경계는 밝은 초록, 섹션 경계는 어두운 초록입니다.
         * @param[in,out] DrawInterface 뷰포트의 이번 프레임 보조 선분 목록입니다.
         * @param[in] Thickness 픽셀 단위 선 두께입니다.
         */
        void DrawPreview(Engine::FPrimitiveDrawInterface& DrawInterface, float Thickness) const;

    private:
        /**
         * @brief 하이트맵·머티리얼·배치·구성 항목과 임포트·취소 버튼을 패널 안에 그립니다.
         * @param[in] DeltaTime 이전 프레임 이후 경과한 시간이며 단위는 초입니다.
         */
        void DrawContent(float DeltaTime) override;

        /**
         * @brief 파일 선택 대화상자로 하이트맵 PNG를 고릅니다.
         */
        void BrowseHeightmap();

        /**
         * @brief 하이트맵을 읽어 해상도를 확인하고, 프로젝트 콘텐츠 밖의 파일이면 Content/Heightmaps로 복사합니다.
         * @param[in] Source 선택한 PNG 파일의 경로입니다.
         * @return 하이트맵을 사용할 수 있으면 true입니다. 실패하면 오류를 창에 표시합니다.
         */
        bool SelectHeightmap(const std::filesystem::path& Source);

        /**
         * @brief 하이트맵 해상도에 맞는 섹션 크기·섹션 수·컴포넌트 수를 고릅니다.
         * @details 언리얼 FLandscapeImportHelper::ChooseBestComponentSizeForImport와 같은 순서입니다.
         *          큰 섹션부터 하이트맵 쿼드 수를 정확히 나누는 구성을 찾고, 없으면 현재 섹션 수에서 섹션 크기를 키워 하이트맵을 덮습니다.
         *          언리얼과 같이 하이트맵을 고를 때와 Fit To Data를 누를 때만 호출하며, 섹션 설정을 바꿀 때는 컴포넌트 수를 유지합니다.
         */
        void FitToData();

        /**
         * @brief 하이트맵·머티리얼·배치·구성 항목을 이름표와 값의 두 열로 그립니다.
         */
        void DrawProperties();

        /**
         * @brief 창의 지형 중심 위치를 지형 첫 정점 기준의 액터 배치로 바꿉니다.
         * @return 지형 액터에 적용할 월드 변환입니다.
         */
        FTransform GetActorTransform() const;

        /**
         * @brief 현재 설정으로 지형을 만듭니다.
         * @return 지형 액터를 만들었으면 true입니다.
         */
        bool Import();

    private:
        /**
         * @brief 파일 선택 대화상자의 부모 창을 제공하는 플랫폼 애플리케이션의 비소유 주소입니다.
         */
        Platform::FWindowsApplication* mPlatform{};

        /**
         * @brief 머티리얼 선택기에 표시할 에셋 목록의 비소유 주소입니다.
         */
        Editor::FEditorAssetCatalog* mCatalog{};

        /**
         * @brief 머티리얼 선택기에 표시할 썸네일 캐시의 비소유 주소입니다.
         */
        Editor::FAssetThumbnailCache* mThumbnails{};

        /**
         * @brief 프로젝트 콘텐츠에 파일을 복사했을 때 호출할 콜백입니다.
         */
        std::function<void()> mContentChanged{};

        /**
         * @brief 임포트에 성공하거나 취소했을 때 패널을 닫는 콜백입니다.
         */
        std::function<void()> mClose{};

        /**
         * @brief 머티리얼 선택기의 검색 상태입니다.
         */
        Editor::FAssetPicker mMaterialPicker{};

        /**
         * @brief 창에서 편집하는 지형 생성 설정입니다. 배치는 임포트할 때 채웁니다.
         */
        Editor::FNewLandscapeSettings mSettings{};

        /**
         * @brief 미리 보기와 해상도 표시에 사용하는 선택한 하이트맵이며, 고르지 않았으면 비어 있습니다.
         */
        Asset::FHeightmap mHeightmap{};

        /**
         * @brief 창에서 편집하는 지형 중심의 월드 위치이며 단위는 m입니다.
         */
        FVector mCenter{};

        /**
         * @brief 창에서 편집하는 지형의 Pitch·Yaw·Roll 회전이며 단위는 도입니다.
         */
        FVector mRotation{};

        /**
         * @brief 하이트맵을 사용할 수 없는 이유이며, 문제가 없으면 비어 있습니다.
         */
        Core::FString mHeightmapError{};
    };

}
