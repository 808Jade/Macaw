/**
 * @file FNewLandscapeController.cpp
 * @brief 새 랜드스케이프 창의 구현입니다.
 * @ingroup Editor
 */

#include "FNewLandscapeController.h"
#include "Asset/FAssetManager.h"
#include "Asset/LandscapeDataAccess.h"
#include "Core/FilePath.h"
#include "Core/Literals/UnitLiterals.h"
#include "Core/Math/FQuat.h"
#include "Core/Math/FRotator.h"
#include "Editor/FAssetThumbnailCache.h"
#include "Editor/FEditorAssetCatalog.h"
#include "Editor/FEditorContext.h"
#include "Engine/ALandscape.h"
#include "Engine/FPrimitiveDrawInterface.h"
#include "Engine/FProject.h"
#include "Platform/Window.h"
#include <commdlg.h>
#include <imgui.h>
#include <algorithm>
#include <cfloat>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>

using namespace Core::Literals;

namespace Editor {

    /**
     * @brief 새 랜드스케이프 창 구현에 한정되는 상수와 도우미 함수입니다.
     */
    namespace {
        /**
         * @brief 미리 보기에서 선분 하나가 덮는 최대 쿼드 수를 정할 때 한 경계선에 허용하는 선분 수입니다.
         */
        constexpr Uint32 MaxPreviewSegmentsPerLine{256};

        /**
         * @brief 고를 수 있는 섹션 크기이며, 언리얼의 7×7~255×255 섹션에 대응하는 2^n 쿼드입니다.
         */
        constexpr Uint32 SectionSizes[]{8, 16, 32, 64, 128, 256};

        /**
         * @brief 이름표 열과 값 열로 이루어진 속성 표를 시작합니다.
         * @param[in] Id 표의 ImGui 식별자입니다.
         * @return 표를 그릴 수 있으면 true이며, 이때 EndTable을 호출해야 합니다.
         */
        bool BeginPropertyTable(const char* Id) {
            if (!ImGui::BeginTable(Id, 2, ImGuiTableFlags_SizingFixedFit)) {
                return false;
            }

            // 가장 긴 이름표에 맞춘 이름표 열을 두고, 값 열은 패널 너비를 채웁니다.
            ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("Sections Per Component").x + ImGui::GetStyle().ItemSpacing.x * 2.0f);
            ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

            return true;
        }

        /**
         * @brief 속성 표에 새 행을 만들고 이름표를 그린 뒤, 값 열에서 다음 위젯이 열 너비를 채우도록 합니다.
         * @param[in] Label 이름표 열에 표시할 문자열입니다.
         */
        void PropertyRow(const char* Label) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(Label);
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
        }
    }

    /**
     * @brief 새 랜드스케이프 창이 사용할 편집 서비스를 연결합니다.
     */
    Editor::FNewLandscapeController::FNewLandscapeController(Editor::FEditorContext* Context, Platform::FWindowsApplication* Platform, Editor::FEditorAssetCatalog& Catalog, Editor::FAssetThumbnailCache& Thumbnails)
        : Editor::FEditorContextWidget{Context, "NewLandscape"},
          mPlatform{Platform},
          mCatalog{&Catalog},
          mThumbnails{&Thumbnails} {
        mSettings.mCellSize = 1_m;
        // 언리얼 기본 스케일 Z 100과 같은 높이 범위(약 512m)입니다.
        mSettings.mMaxHeight = 512_m;

        // 언리얼 새 랜드스케이프 기본값과 같이 컴포넌트 8×8로 시작합니다.
        mSettings.mComponentCountX = 8;
        mSettings.mComponentCountY = 8;
    }

    /**
     * @brief 창 상태를 정리합니다.
     */
    Editor::FNewLandscapeController::~FNewLandscapeController() = default;

    /**
     * @brief 프로젝트 콘텐츠에 파일을 복사했을 때 호출할 콜백을 지정합니다.
     */
    void Editor::FNewLandscapeController::SetContentChangedHandler(std::function<void()> Handler) {
        mContentChanged = std::move(Handler);
    }

    /**
     * @brief 임포트에 성공하거나 취소했을 때 패널을 닫을 콜백을 지정합니다.
     */
    void Editor::FNewLandscapeController::SetCloseHandler(std::function<void()> Handler) {
        mClose = std::move(Handler);
    }

    /**
     * @brief 패널을 열기 전에 지형 중심 위치와 회전을 배치 변환으로 바꿉니다.
     */
    void Editor::FNewLandscapeController::Open(const FTransform& Placement) {
        const FRotator Rotation{Placement.mRotation};

        // 하이트맵과 구성은 이전에 고른 값을 유지하고, 배치만 이번 요청 위치로 바꿉니다.
        mCenter = Placement.mLocation;
        mRotation = {Rotation.pitch, Rotation.yaw, Rotation.roll};
    }

    /**
     * @brief 하이트맵·머티리얼·배치·구성 항목과 임포트·취소 버튼을 패널 안에 그립니다.
     */
    void Editor::FNewLandscapeController::DrawContent(float) {
        ImGui::BeginDisabled(GetEditorContext() == nullptr || !GetEditorContext()->CanEditWorld());

        DrawProperties();

        ImGui::Separator();

        const bool CanImport{mHeightmap.GetWidth() != 0 && mHeightmapError.empty() && !mSettings.mHeightmapPath.empty()};
        const float ButtonWidth{(ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f};

        ImGui::BeginDisabled(!CanImport);

        if (ImGui::Button("Import", {ButtonWidth, 0.0f}) && Import() && mClose) {
            mClose();
        }

        ImGui::EndDisabled();
        ImGui::SameLine();

        if (ImGui::Button("Cancel", {ButtonWidth, 0.0f}) && mClose) {
            mClose();
        }

        ImGui::EndDisabled();
    }

    /**
     * @brief 창이 열려 있으면 만들어질 지형의 컴포넌트·섹션 경계를 선분으로 수집합니다.
     */
    void Editor::FNewLandscapeController::DrawPreview(Engine::FPrimitiveDrawInterface& DrawInterface, float Thickness) const {
        const Uint32 SubsectionSizeQuads{mSettings.mSubsectionSizeQuads};
        const FTransform Transform{GetActorTransform()};
        const Uint32 ComponentSizeQuads{SubsectionSizeQuads * mSettings.mNumSubsections};
        const Uint32 SizeQuadsX{ComponentSizeQuads * mSettings.mComponentCountX};
        const Uint32 SizeQuadsY{ComponentSizeQuads * mSettings.mComponentCountY};
        const bool HasHeightmap{mHeightmap.GetWidth() >= 2 && mHeightmap.GetHeight() >= 2};
        const Uint32 Step{std::max<Uint32>(std::max(SizeQuadsX, SizeQuadsY) / MaxPreviewSegmentsPerLine, 1)};
        const FVector ComponentColor{0.2f, 1.0f, 0.3f};
        const FVector SectionColor{0.1f, 0.5f, 0.15f};
        const Int32 OffsetX{HasHeightmap ? Asset::LandscapeDataAccess::GetCenteredOffset(mHeightmap.GetWidth(), SizeQuadsX) : 0};
        const Int32 OffsetY{HasHeightmap ? Asset::LandscapeDataAccess::GetCenteredOffset(mHeightmap.GetHeight(), SizeQuadsY) : 0};

        // 지형 컴포넌트와 같은 규칙으로 정점 위치를 구하므로 미리 보기와 실제 지형이 겹칩니다.
        const auto GetPoint{[&](Uint32 VertexX, Uint32 VertexY) {
            const FVector Local{HasHeightmap ? Asset::LandscapeDataAccess::GetLocalVertex(mHeightmap, mSettings.mCellSize, mSettings.mMaxHeight, OffsetX, OffsetY, VertexX, VertexY) : FVector{mSettings.mCellSize.GetBase() * static_cast<float>(VertexX), mSettings.mCellSize.GetBase() * static_cast<float>(VertexY), 0.0f}};

            return Transform.TransformPosition(Local);
        }};

        // 섹션 경계마다 선 하나를 그리고, 그중 컴포넌트 경계는 밝은 색으로 구분합니다.
        for (Uint32 Line{}; Line <= SizeQuadsY; Line += SubsectionSizeQuads) {
            const FVector& Color{Line % ComponentSizeQuads == 0 ? ComponentColor : SectionColor};

            for (Uint32 X{}; X < SizeQuadsX; X += Step) {
                DrawInterface.DrawLine(GetPoint(X, Line), GetPoint(std::min(X + Step, SizeQuadsX), Line), Color, true, Thickness);
            }
        }

        for (Uint32 Line{}; Line <= SizeQuadsX; Line += SubsectionSizeQuads) {
            const FVector& Color{Line % ComponentSizeQuads == 0 ? ComponentColor : SectionColor};

            for (Uint32 Y{}; Y < SizeQuadsY; Y += Step) {
                DrawInterface.DrawLine(GetPoint(Line, Y), GetPoint(Line, std::min(Y + Step, SizeQuadsY)), Color, true, Thickness);
            }
        }
    }

    /**
     * @brief 파일 선택 대화상자로 하이트맵 PNG를 고릅니다.
     */
    void Editor::FNewLandscapeController::BrowseHeightmap() {
        Core::TStaticArray<wchar_t, 32768> Buffer{};
        OPENFILENAMEW Dialog{};
        Dialog.lStructSize = sizeof(Dialog);
        Dialog.hwndOwner = mPlatform != nullptr ? mPlatform->GetWindowHandle() : nullptr;
        Dialog.lpstrTitle = L"Select Heightmap";
        Dialog.lpstrFilter = L"16-bit Grayscale PNG\0*.png\0";
        Dialog.lpstrFile = Buffer.data();
        Dialog.nMaxFile = static_cast<DWORD>(Buffer.size());
        Dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;

        if (GetOpenFileNameW(&Dialog)) {
            SelectHeightmap(std::filesystem::path{Buffer.data()});
        }
    }

    /**
     * @brief 하이트맵을 읽어 해상도를 확인하고, 프로젝트 콘텐츠 밖의 파일이면 Content/Heightmaps로 복사합니다.
     */
    bool Editor::FNewLandscapeController::SelectHeightmap(const std::filesystem::path& Source) {
        Editor::FEditorContext* Context{GetEditorContext()};
        Asset::FAssetManager* Assets{Context != nullptr && Context->GetProject() != nullptr ? Context->GetProject()->GetAssets() : nullptr};

        if (Assets == nullptr) {
            mHeightmapError = "No project content is available";

            return false;
        }

        Asset::FHeightmap Heightmap{};
        Core::FString Error{};

        if (!Heightmap.LoadFromFile(Source, Error)) {
            mHeightmap = {};
            mHeightmapError = Error;

            return false;
        }

        std::error_code Code{};
        const std::filesystem::path ContentRoot{std::filesystem::weakly_canonical(Assets->GetContentRoot(), Code)};
        const std::filesystem::path Absolute{std::filesystem::weakly_canonical(Source, Code)};
        std::filesystem::path Relative{};

        // 드라이브 문자의 대소문자처럼 표기만 다른 경로도 같은 폴더로 보도록, 상위 폴더를 따라가며 콘텐츠 폴더와 같은 파일인지 비교합니다.
        for (std::filesystem::path Parent{Absolute.parent_path()}; !Parent.empty(); Parent = Parent.parent_path()) {
            if (std::filesystem::equivalent(Parent, ContentRoot, Code)) {
                Relative = Absolute.lexically_relative(Parent);

                break;
            }

            if (Parent == Parent.root_path()) {
                break;
            }
        }

        // 지형은 하이트맵을 콘텐츠 경로로 참조하므로, 콘텐츠 밖의 파일은 Content/Heightmaps로 복사해 사용합니다.
        if (Relative.empty()) {
            const std::filesystem::path Directory{ContentRoot / L"Heightmaps"};
            std::filesystem::path Target{Directory / Source.filename()};

            std::filesystem::create_directories(Directory, Code);

            for (Uint32 Suffix{2}; std::filesystem::exists(Target, Code); ++Suffix) {
                Target = Directory / (Source.stem().wstring() + L"_" + std::to_wstring(Suffix) + Source.extension().wstring());
            }

            if (!std::filesystem::copy_file(Absolute, Target, Code) || Code) {
                mHeightmapError = "Cannot copy the heightmap into the project content";

                return false;
            }

            Relative = Target.lexically_relative(ContentRoot);
            Context->AddLog("Copied the heightmap to " + Core::FilePath::ToGenericUtf8(Relative));

            if (mContentChanged) {
                mContentChanged();
            }
        }

        mSettings.mHeightmapPath = Core::FilePath::ToGenericUtf8(Relative);
        mHeightmap = std::move(Heightmap);
        mHeightmapError.clear();

        FitToData();

        return true;
    }

    /**
     * @brief 하이트맵 해상도에 맞게 컴포넌트 수를 다시 계산합니다.
     */
    void Editor::FNewLandscapeController::FitToData() {
        const Uint32 Width{mHeightmap.GetWidth()};
        const Uint32 Height{mHeightmap.GetHeight()};

        if (Width < 2 || Height < 2) {
            return;
        }

        // 언리얼 FLandscapeImportHelper::ChooseBestComponentSizeForImport와 같은 순서로 고릅니다.
        const Uint32 MaxCount{Engine::ALandscape::MaxComponentCount};
        const auto Apply{[this, Width, Height](Uint32 SectionSize, Uint32 NumSections) {
            const Uint32 ComponentSizeQuads{SectionSize * NumSections};

            mSettings.mSubsectionSizeQuads = SectionSize;
            mSettings.mNumSubsections = NumSections;
            mSettings.mComponentCountX = (Width - 2) / ComponentSizeQuads + 1;
            mSettings.mComponentCountY = (Height - 2) / ComponentSizeQuads + 1;
        }};

        // 1. 큰 섹션부터, 같은 크기에서는 1×1부터 하이트맵 쿼드 수를 정확히 나누는 구성을 찾습니다.
        //    언리얼용 하이트맵(505, 1009, 2017 등)은 2^n - 1 섹션으로 나누어떨어지므로, 그에 대응하는 2^n 섹션을 언리얼과 같은 컴포넌트 수로 고릅니다.
        for (auto Size{std::rbegin(SectionSizes)}; Size != std::rend(SectionSizes); ++Size) {
            for (const Uint32 NumSections : {1u, 2u}) {
                for (const Uint32 MatchSize : {*Size, *Size - 1}) {
                    const Uint32 MatchQuads{MatchSize * NumSections};

                    if ((Width - 1) % MatchQuads == 0 && (Width - 1) / MatchQuads <= MaxCount && (Height - 1) % MatchQuads == 0 && (Height - 1) / MatchQuads <= MaxCount) {
                        Apply(*Size, NumSections);
                        mSettings.mComponentCountX = (Width - 1) / MatchQuads;
                        mSettings.mComponentCountY = (Height - 1) / MatchQuads;

                        return;
                    }
                }
            }
        }

        // 2. 정확히 나누는 구성이 없으면 현재 섹션 수를 유지하고, 현재 섹션 크기부터 키우며 한 축 32개 이하로 덮는 크기를 찾습니다.
        for (const Uint32 Size : SectionSizes) {
            if (Size < mSettings.mSubsectionSizeQuads) {
                continue;
            }

            if (Asset::LandscapeDataAccess::GetFitComponentCount(Width, Size, mSettings.mNumSubsections) <= 32 && Asset::LandscapeDataAccess::GetFitComponentCount(Height, Size, mSettings.mNumSubsections) <= 32) {
                Apply(Size, mSettings.mNumSubsections);

                return;
            }
        }

        // 3. 그래도 넓으면 가장 큰 구성을 사용합니다.
        Apply(SectionSizes[std::size(SectionSizes) - 1], Asset::LandscapeDataAccess::MaxNumSubsections);
        mSettings.mComponentCountX = std::min(mSettings.mComponentCountX, MaxCount);
        mSettings.mComponentCountY = std::min(mSettings.mComponentCountY, MaxCount);
    }

    /**
     * @brief 하이트맵·머티리얼·배치·구성 항목을 이름표와 값의 두 열로 그립니다.
     */
    void Editor::FNewLandscapeController::DrawProperties() {
        ImGui::SeparatorText("Heightmap");

        if (BeginPropertyTable("##Heightmap")) {
            PropertyRow("Heightmap File");

            // 경로는 읽기 전용 입력칸에 보여 주고, 같은 줄 오른쪽 버튼으로 파일을 고릅니다.
            const float BrowseWidth{ImGui::GetFrameHeight() * 1.5f};
            Core::FString DisplayPath{mSettings.mHeightmapPath.empty() ? Core::FString{"None"} : mSettings.mHeightmapPath};

            ImGui::SetNextItemWidth(-(BrowseWidth + ImGui::GetStyle().ItemSpacing.x));
            ImGui::InputText("##HeightmapFile", DisplayPath.data(), DisplayPath.size() + 1, ImGuiInputTextFlags_ReadOnly);
            ImGui::SameLine();

            if (ImGui::Button("...", {BrowseWidth, 0.0f})) {
                BrowseHeightmap();
            }

            ImGui::SetItemTooltip("16bit 흑백 PNG 하이트맵을 고릅니다.\n프로젝트 Content 밖의 파일은 Content/Heightmaps로 복사합니다.");

            PropertyRow("Heightmap Resolution");

            if (!mHeightmapError.empty()) {
                ImGui::TextColored({1.0f, 0.4f, 0.4f, 1.0f}, "%s", mHeightmapError.c_str());
            } else if (mHeightmap.GetWidth() != 0) {
                ImGui::Text("%u x %u", mHeightmap.GetWidth(), mHeightmap.GetHeight());
            } else {
                ImGui::TextDisabled("-");
            }

            PropertyRow("Material");
            mMaterialPicker.Draw(*mCatalog, *mThumbnails, "Material", mSettings.mMaterialPath, Asset::EAssetType::Material, {}, "None", "Mesh", false);

            ImGui::EndTable();
        }

        ImGui::SeparatorText("Transform");

        if (BeginPropertyTable("##Transform")) {
            PropertyRow("Location");
            ImGui::DragFloat3("##Location", &mCenter.x, 0.1f, 0.0f, 0.0f, "%.2f m");
            ImGui::SetItemTooltip("지형 중심의 월드 위치입니다.\n언리얼과 같이 지형 액터의 위치는 첫 정점이므로 임포트할 때 크기의 절반만큼 옮깁니다.");

            PropertyRow("Rotation");
            ImGui::DragFloat3("##Rotation", &mRotation.x, 0.5f, -360.0f, 360.0f, "%.1f deg");
            ImGui::SetItemTooltip("Pitch, Yaw, Roll 순서의 각도(도)입니다.");

            float CellSize{mSettings.mCellSize.GetBase()};
            float MaxHeight{mSettings.mMaxHeight.GetBase()};

            PropertyRow("Cell Size");

            if (ImGui::DragFloat("##CellSize", &CellSize, 0.01f, 0.01f, 100.0f, "%.2f m", ImGuiSliderFlags_AlwaysClamp)) {
                mSettings.mCellSize = CellSize * 1_m;
            }

            ImGui::SetItemTooltip("이웃한 정점 사이의 간격입니다. 언리얼 스케일의 X·Y에 해당합니다.");

            PropertyRow("Max Height");

            if (ImGui::DragFloat("##MaxHeight", &MaxHeight, 0.1f, 0.0f, 10000.0f, "%.1f m", ImGuiSliderFlags_AlwaysClamp)) {
                mSettings.mMaxHeight = MaxHeight * 1_m;
            }

            ImGui::SetItemTooltip("하이트맵 값 65535에 대응하는 높이입니다. 언리얼 스케일의 Z에 해당합니다.");

            ImGui::EndTable();
        }

        ImGui::SeparatorText("Layout");

        if (BeginPropertyTable("##Layout")) {
            // 언리얼과 같이 섹션 크기·섹션 수를 바꿔도 컴포넌트 수는 유지하므로, 바꾸면 지형 전체 크기가 바뀝니다.
            const Core::FString SectionSizeLabel{std::to_string(mSettings.mSubsectionSizeQuads) + "x" + std::to_string(mSettings.mSubsectionSizeQuads) + " Quads"};

            PropertyRow("Section Size");

            if (ImGui::BeginCombo("##SectionSize", SectionSizeLabel.c_str())) {
                for (const Uint32 Size : SectionSizes) {
                    const Core::FString Label{std::to_string(Size) + "x" + std::to_string(Size) + " Quads"};
                    const bool Selected{Size == mSettings.mSubsectionSizeQuads};

                    if (ImGui::Selectable(Label.c_str(), Selected)) {
                        mSettings.mSubsectionSizeQuads = Size;
                    }

                    if (Selected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }

                ImGui::EndCombo();
            }

            ImGui::SetItemTooltip("섹션 한 변의 쿼드 수입니다. 언리얼의 7x7~255x255 섹션에 대응합니다.\n언리얼은 하이트맵 텍스처 밉에 맞춰 2^n - 1 쿼드를 쓰지만,\nLOD마다 정점을 하나씩 건너뛰는 Geo-mipmapping은 2^n 쿼드가 필요합니다.");

            const Uint32 SubsectionSizeQuads{mSettings.mSubsectionSizeQuads};
            const char* SectionOptions[]{"1x1 Section", "2x2 Sections"};
            int SectionIndex{static_cast<int>(mSettings.mNumSubsections) - 1};

            PropertyRow("Sections Per Component");

            if (ImGui::Combo("##SectionsPerComponent", &SectionIndex, SectionOptions, 2)) {
                mSettings.mNumSubsections = static_cast<Uint32>(SectionIndex + 1);
            }

            ImGui::SetItemTooltip("컴포넌트 하나에 들어가는 섹션 수입니다.\n컴포넌트 단위로 컬링과 LOD를 정하므로 2x2이면 그리기 호출이 줄고 컬링은 거칠어집니다.");

            const Uint32 Minimum{1};
            const Uint32 Maximum{Engine::ALandscape::MaxComponentCount};
            Uint32 Counts[2]{mSettings.mComponentCountX, mSettings.mComponentCountY};

            PropertyRow("Number of Components");

            if (ImGui::DragScalarN("##NumberOfComponents", ImGuiDataType_U32, Counts, 2, 0.1f, &Minimum, &Maximum, "%u", ImGuiSliderFlags_AlwaysClamp)) {
                mSettings.mComponentCountX = Counts[0];
                mSettings.mComponentCountY = Counts[1];
            }

            ImGui::SetItemTooltip("하이트맵보다 넓으면 바깥을 가장자리 높이로 채우고, 좁으면 하이트맵의 나머지를 사용하지 않습니다.");

            const Uint32 ComponentSizeQuads{SubsectionSizeQuads * mSettings.mNumSubsections};
            const Uint32 MinimumResolution{ComponentSizeQuads + 1};
            const Uint32 MaximumResolution{ComponentSizeQuads * Engine::ALandscape::MaxComponentCount + 1};
            Uint32 Resolution[2]{ComponentSizeQuads * mSettings.mComponentCountX + 1, ComponentSizeQuads * mSettings.mComponentCountY + 1};

            PropertyRow("Overall Resolution");

            // 언리얼 CalcComponentsCount와 같이 입력한 해상도를 넘지 않는 컴포넌트 수로 맞춥니다.
            if (ImGui::DragScalarN("##OverallResolution", ImGuiDataType_U32, Resolution, 2, static_cast<float>(ComponentSizeQuads) * 0.1f, &MinimumResolution, &MaximumResolution, "%u", ImGuiSliderFlags_AlwaysClamp)) {
                mSettings.mComponentCountX = std::clamp<Uint32>(Resolution[0] / ComponentSizeQuads, 1, Engine::ALandscape::MaxComponentCount);
                mSettings.mComponentCountY = std::clamp<Uint32>(Resolution[1] / ComponentSizeQuads, 1, Engine::ALandscape::MaxComponentCount);
            }

            ImGui::SetItemTooltip("정점 수 기준의 전체 해상도이며 섹션 크기 x 섹션 수 x 컴포넌트 수 + 1입니다.\n값을 바꾸면 그 해상도를 넘지 않는 컴포넌트 수로 맞춥니다.");

            PropertyRow("Total Components");
            ImGui::AlignTextToFramePadding();
            ImGui::Text("%u", mSettings.mComponentCountX * mSettings.mComponentCountY);

            PropertyRow("");
            ImGui::BeginDisabled(mHeightmap.GetWidth() == 0);

            if (ImGui::Button("Fit To Data", {-FLT_MIN, 0.0f})) {
                FitToData();
            }

            ImGui::SetItemTooltip("하이트맵 크기를 정확히 나누는 섹션 크기와 섹션 수를 찾고, 그에 맞게 컴포넌트 수를 정합니다.");
            ImGui::EndDisabled();
            ImGui::EndTable();
        }
    }

    /**
     * @brief 창의 지형 중심 위치를 지형 첫 정점 기준의 액터 배치로 바꿉니다.
     */
    FTransform Editor::FNewLandscapeController::GetActorTransform() const {
        const FQuat Rotation{FRotator{mRotation.x, mRotation.y, mRotation.z}.Quaternion()};
        const float ComponentSize{mSettings.mCellSize.GetBase() * static_cast<float>(mSettings.mSubsectionSizeQuads * mSettings.mNumSubsections)};
        const FVector HalfExtent{0.5f * ComponentSize * static_cast<float>(mSettings.mComponentCountX), 0.5f * ComponentSize * static_cast<float>(mSettings.mComponentCountY), 0.0f};

        // 지형 로컬 원점은 첫 정점이므로, 창에서 정한 중심이 지형 가운데에 오도록 회전한 절반 크기만큼 옮깁니다.
        return FTransform{mCenter - Rotation.RotateVector(HalfExtent), Rotation, {1.0f, 1.0f, 1.0f}};
    }

    /**
     * @brief 현재 설정으로 지형을 만듭니다.
     */
    bool Editor::FNewLandscapeController::Import() {
        mSettings.mTransform = GetActorTransform();

        return GetEditorContext() != nullptr && GetEditorContext()->CreateLandscape(mSettings) != nullptr;
    }

}
