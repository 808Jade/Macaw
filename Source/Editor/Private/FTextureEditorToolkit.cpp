/**
 * @file FTextureEditorToolkit.cpp
 * @brief 텍스처 정보를 표시하고 이미지 미리 보기를 제공하는 에셋 툴킷입니다.
 * @ingroup Editor
 */

#include "FTextureEditorToolkit.h"
#include "Editor/FEditorToolkitHost.h"
#include "Editor/Panel/FEditorPanel.h"
#include "Editor/Widget/FEditorContentWidget.h"
#include "Editor/FEditorContext.h"
#include "EditorStyle.h"
#include "Core/FilePath.h"
#include "Engine/FProject.h"
#include "Asset/UTexture2D.h"
#include "Asset/ETextureFormat.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "RenderCore/IRendererModule.h"
#include "Viewer/FAssetViewer.h"
#include <imgui.h>
#include <d3d11.h>

using namespace Editor;

FTextureEditorToolkit::FTextureEditorToolkit(FEditorContext* Context, const std::filesystem::path& Path, Asset::UTexture2D* Texture)
	: FAssetEditorToolkit{Path, Asset::EAssetType::Texture, "###Texture Preview:" + Core::FilePath::ToGenericUtf8(Path)},
	  mContext{Context},
	  mPreviewTexture{Texture} {
    GetTab().SetIcon(EEditorIcon::Sprite, IM_COL32(220, 80, 80, 255));
    GetToolkitHost().AddWidget("Preview", "Preview", [this](float) {
        DrawPreview();
    });
    auto Details{std::make_unique<FEditorPanel>("TextureDetails")};
    Details->AddChild(std::make_unique<FEditorContentWidget>("AssetPath", [this](float) {
        ImGui::TextUnformatted(Core::FilePath::ToGenericUtf8(GetAssetPath()).c_str());
    }, []() {
        return FVector2{0.0f, ImGui::GetTextLineHeightWithSpacing()};
    }), EEditorWidgetSizeRule::Auto);
    Details->AddChild(std::make_unique<FEditorContentWidget>("Dimensions", [this](float) {
        if (mPreviewTexture != nullptr) {
            ImGui::Text("Size: %u x %u", mPreviewTexture->GetSizeX(), mPreviewTexture->GetSizeY());
        }
    }, []() {
        return FVector2{0.0f, ImGui::GetTextLineHeightWithSpacing()};
    }), EEditorWidgetSizeRule::Auto);
    GetToolkitHost().AddWidget("Details", "Details", std::move(Details), EEditorDockRegion::Details);
}

FTextureEditorToolkit::~FTextureEditorToolkit() = default;

void FTextureEditorToolkit::UpdateEditor(float) {
    GetTab().SetName(EditorStyle::TabIconPadding + Core::FilePath::ToUtf8(GetAssetPath().stem()) + "###Texture Preview:" + Core::FilePath::ToGenericUtf8(GetAssetPath()));

    if (mPreviewTexture == nullptr || !mPreviewTexture->HasResources()) {
        mPreviewTexture = nullptr;
        GetTab().SetVisible(false);
    }
}

bool FTextureEditorToolkit::PrepareChannelTexture() {
    if (mChannelView == EChannelView::RGBA) {
        return false;
    }

    if (mChannelTexture != nullptr && mBuiltChannelView == mChannelView) {
        return true;
    }

    const Asset::ETextureFormat Format{mPreviewTexture->GetFormat()};
    const Core::TArray<Uint8>& Source{mPreviewTexture->GetPixels()};
    const std::size_t PixelCount{static_cast<std::size_t>(mPreviewTexture->GetSizeX()) * mPreviewTexture->GetSizeY()};

    // 8비트 4채널 형식만 CPU 픽셀을 그대로 읽습니다.
    if ((Format != Asset::ETextureFormat::RGBA8 && Format != Asset::ETextureFormat::BGRA8) || Source.size() != PixelCount * 4) {
        return false;
    }

    const bool Bgra{Format == Asset::ETextureFormat::BGRA8};
    const Core::TStaticArray<std::size_t, 4> Offsets{Bgra ? 2u : 0u, 1u, Bgra ? 0u : 2u, 3u};
    Core::TArray<Uint8> Pixels(PixelCount * 4);

    for (std::size_t Pixel{}; Pixel < PixelCount; ++Pixel) {
        const Uint8* In{Source.data() + Pixel * 4};
        Uint8* Out{Pixels.data() + Pixel * 4};

        if (mChannelView == EChannelView::RGB) {
            Out[0] = In[Offsets[0]];
            Out[1] = In[Offsets[1]];
            Out[2] = In[Offsets[2]];
        } else {
            const Uint8 Value{In[Offsets[static_cast<std::size_t>(mChannelView) - static_cast<std::size_t>(EChannelView::R)]]};

            Out[0] = Value;
            Out[1] = Value;
            Out[2] = Value;
        }

        Out[3] = 255;
    }

    auto Texture{CoreUObject::NewObject<Asset::UTexture2D>()};

    // 저장된 값을 그대로 보여 주려고 sRGB 변환 없이 만듭니다.
    if (!Texture->SetPixels(mPreviewTexture->GetSizeX(), mPreviewTexture->GetSizeY(), Asset::ETextureFormat::RGBA8, std::move(Pixels)) || !Texture->SetSRGB(false) || !Texture->CreateResources(static_cast<ID3D11Device*>(mContext->GetRenderer()->GetNativeDevice()))) {
        return false;
    }

    mChannelTexture = std::move(Texture);
    mBuiltChannelView = mChannelView;

    return true;
}

void FTextureEditorToolkit::DrawPreview() {
    if (mPreviewTexture == nullptr) {
        return;
    }

    static constexpr const char* ChannelNames[]{"RGBA", "RGB", "R", "G", "B", "A"};

    for (int Index{}; Index < 6; ++Index) {
        if (Index > 0) {
            ImGui::SameLine();
        }

        if (ImGui::RadioButton(ChannelNames[Index], static_cast<int>(mChannelView) == Index)) {
            mChannelView = static_cast<EChannelView>(Index);
        }
    }

    const bool ShowChannel{PrepareChannelTexture()};
    const ImVec2 Available{ImGui::GetContentRegionAvail()};

    if (Available.x > 0.0f && Available.y > 0.0f) {
        if (mTextureViewer == nullptr) {
            mTextureViewer = std::make_unique<Viewer::FAssetViewer>(mContext->GetRenderer(), mContext->GetProject()->GetAssets());
        }

        if (mTextureViewer->GetContent() == nullptr) {
            mTextureViewer->SetAsset(mPreviewTexture, Asset::EAssetType::Texture);
        }

        mTextureViewer->Resize(static_cast<Uint32>(Available.x), static_cast<Uint32>(Available.y));
        mTextureViewer->Fit(1.0f);
        const FVector4 Rect{mTextureViewer->GetImageRect()};
        const ImVec2 Origin{ImGui::GetCursorPos()};

        ImGui::SetCursorPos({Origin.x + Rect.x, Origin.y + Rect.y});
        void* Native{ShowChannel ? static_cast<void*>(mChannelTexture->GetShaderResourceView()) : mTextureViewer->GetNativeTexture()};

        ImGui::Image(ImTextureRef{static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(Native))}, {Rect.z, Rect.w});
    }
}
