/**
 * @file FTextureEditorToolkit.h
 * @brief 텍스처 정보를 표시하고 이미지 미리 보기를 제공하는 에셋 툴킷입니다.
 * @ingroup Editor
 */

#pragma once

#include "FAssetEditorToolkit.h"
#include "CoreUObject/TObjectRef.h"
#include <memory>

namespace Asset {
    class UTexture2D;
}

namespace Viewer {
    class FAssetViewer;
}

namespace Editor {
    class FEditorContext;
}

namespace Editor {

    /**
     * @brief 텍스처 정보를 표시하고 이미지 미리 보기를 제공하는 에셋 툴킷입니다.
     */
    class FTextureEditorToolkit : public Editor::FAssetEditorToolkit {

    public:
        /**
         * @brief FTextureEditorToolkit의 초기 상태와 전달받은 의존성을 구성합니다.
         * @param[in] Context 편집 대상과 공유 서비스를 제공하는 에디터 컨텍스트의 비소유 주소입니다.
         * @param[in] Path 대상 에셋 또는 콘텐츠 경로입니다.
         * @param[in] Texture 미리 보기에 사용할 텍스처 또는 D3D11 텍스처 뷰입니다.
         */
        FTextureEditorToolkit(Editor::FEditorContext* Context, const std::filesystem::path& Path, Asset::UTexture2D* Texture);

        /**
         * @brief 객체를 소멸하고 소유 멤버와 연결 상태를 정리합니다.
         */
        ~FTextureEditorToolkit() override;

    private:
        /**
         * @brief 텍스처 탭 이름을 갱신하고 텍스처나 GPU 리소스가 없으면 탭을 닫습니다.
         * @param[in] DeltaTime 이전 프레임 이후 경과한 시간이며 단위는 초입니다.
         */
        void UpdateEditor(float DeltaTime) override;

        /**
         * @brief 에셋 또는 프로젝트의 미리 보기 이미지를 표시합니다.
         */
        void DrawPreview();

        /**
         * @brief 현재 채널 보기에 맞는 표시용 이미지를 CPU 픽셀로 만들어 둡니다. 보기가 바뀌었을 때만 다시 만듭니다.
         * @return 표시용 이미지가 준비되면 true이며, 픽셀을 읽을 수 없는 형식이면 false입니다.
         */
        bool PrepareChannelTexture();

    private:
        /**
         * @brief 텍스처를 어느 채널로 볼지 나타냅니다.
         */
        enum class EChannelView : int {
            /**
             * @brief 알파를 포함한 원본 그대로이며 알파가 0인 픽셀은 투명하게 보입니다.
             */
            RGBA,
            /**
             * @brief 알파를 무시하고 RGB만 보여 줍니다.
             */
            RGB,
            /**
             * @brief R 채널만 흑백으로 보여 줍니다.
             */
            R,
            /**
             * @brief G 채널만 흑백으로 보여 줍니다.
             */
            G,
            /**
             * @brief B 채널만 흑백으로 보여 줍니다.
             */
            B,
            /**
             * @brief A 채널만 흑백으로 보여 줍니다.
             */
            A
        };

        /**
         * @brief 편집 대상과 공유 서비스에 접근하는 에디터 컨텍스트의 비소유 주소입니다.
         */
        Editor::FEditorContext* mContext{};

        /**
         * @brief 현재 미리 보는 텍스처의 비소유 주소입니다.
         */
        CoreUObject::TObjectRef<Asset::UTexture2D> mPreviewTexture{};

        /**
         * @brief 텍스처 이미지의 확대·이동·표시를 담당하는 뷰어입니다.
         */
        std::unique_ptr<Viewer::FAssetViewer> mTextureViewer{};

        /**
         * @brief 선택한 채널 보기입니다.
         */
        EChannelView mChannelView{EChannelView::RGBA};

        /**
         * @brief mChannelTexture를 만들 때 쓴 채널 보기이며 아직 만들지 않았으면 RGBA입니다.
         */
        EChannelView mBuiltChannelView{EChannelView::RGBA};

        /**
         * @brief 채널 보기용으로 저장된 픽셀 값을 그대로 담은 RGBA8 표시 이미지입니다.
         */
        std::unique_ptr<Asset::UTexture2D> mChannelTexture{};
    };

}
