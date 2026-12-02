/**
 * @file ALandscape.cpp
 * @brief 지형 액터의 구현입니다.
 * @ingroup Engine
 */

#include "Engine/ALandscape.h"
#include "Asset/FAssetManager.h"
#include "Asset/FLandscapeMeshBuilder.h"
#include "Asset/LandscapeDataAccess.h"
#include "Asset/UHeightFieldAsset.h"
#include "Asset/UMaterial.h"
#include "Asset/UTexture2D.h"
#include "Core/Base/ErrorHandler.h"
#include "Core/FilePath.h"
#include "Core/Literals/UnitLiterals.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/ULandscapeComponent.h"
#include "Engine/Component/USceneComponent.h"
#include "Engine/EWorldType.h"
#include "Engine/UWorld.h"
#include "PhysicsRuntime/FPhysicsRuntime.h"
#include "PhysicsRuntime/UBodySetup.h"
#include "RenderCore/Shader/UShader.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <string>
#include <utility>

namespace Engine {

    using namespace Core::Literals;

    namespace {

        /**
         * @brief 슬롯 종류에 맞는 색 공간으로 텍스처를 읽습니다. 스플랫 맵과 노멀은 선형, Albedo는 sRGB입니다.
         */
        Asset::UTexture2D* LoadSlotTexture(Asset::FAssetManager* Assets, Index_t Slot, const Core::FString& Path) {
            if (Assets == nullptr || Path.empty()) {
                return nullptr;
            }

            Core::FString Error{};
            const std::filesystem::path AssetPath{Core::FilePath::FromUtf8(Path)};
            const bool Albedo{Slot >= 1 && Slot <= 4};
            Asset::UTexture2D* Texture{Albedo ? Assets->LoadTexture(AssetPath, Error) : Assets->LoadLinearTexture(AssetPath, Error)};

            if (Texture == nullptr) {
                Core::ErrorHandler::Report("Landscape", "Cannot load splat texture '" + Path + "': " + Error, Core::ErrorHandler::EErrorLevel::Warning);
            }

            return Texture;
        }

    }

    /**
     * @brief 간격 1m, 최대 높이 512m(언리얼 기본 스케일 Z 100과 같은 범위), 64쿼드 섹션, 컴포넌트당 1×1 섹션, 컴포넌트 1개이고 하이트맵이 없는 지형 액터를 구성합니다.
     * @details 스플랫 레이어 텍스처의 반복 길이는 4m로 시작합니다.
     */
    Engine::ALandscape::ALandscape()
        : mSubsectionSizeQuads{Asset::LandscapeDataAccess::DefaultSubsectionSizeQuads},
          mCellSize{1_m},
          mMaxHeight{512_m},
          mTileLength0{4_m},
          mTileLength1{4_m},
          mTileLength2{4_m},
          mTileLength3{4_m},
          mVariationCellSize{8_m} {
    }

    /**
     * @brief 지형 액터를 정리합니다.
     */
    Engine::ALandscape::~ALandscape() = default;

    /**
     * @brief 지형 컴포넌트가 따라갈 루트 컴포넌트를 추가합니다.
     */
    bool Engine::ALandscape::InitializeDefaultComponents() {
        if (!GetComponents().empty()) {
            return false;
        }

        auto Root{CoreUObject::NewObject<Engine::USceneComponent>()};
        Root->SetName("Root");

        return AddComponent(std::move(Root));
    }

    /**
     * @brief 현재 설정에 맞게 지형 컴포넌트를 만듭니다.
     */
    bool Engine::ALandscape::CreateComponents() {
        if (HasLandscapeComponents()) {
            return false;
        }

        const Engine::USceneComponent* Root{GetRootComponent()};
        const Uint32 ComponentSizeQuads{GetComponentSizeQuads()};

        for (Uint32 Y{}; Y < mComponentCountY; ++Y) {
            for (Uint32 X{}; X < mComponentCountX; ++X) {
                auto Component{CoreUObject::NewObject<Engine::ULandscapeComponent>()};

                Component->SetName("LandscapeComponent_" + std::to_string(X) + "_" + std::to_string(Y));
                Component->SetSectionBaseX(X * ComponentSizeQuads);
                Component->SetSectionBaseY(Y * ComponentSizeQuads);
                Component->SetMaterialPath(mLandscapeMaterialPath);

                // 컴포넌트는 월드 변환을 보관하므로 루트와 같은 변환에서 시작합니다. SectionBase 오프셋은 정점에 들어 있습니다.
                if (Root != nullptr && !Component->SetTransform(Root->GetTransform())) {
                    return false;
                }

                // 등록하면서 OnRegister → ResolveMesh가 이 액터의 하이트맵으로 메시를 만듭니다.
                if (!AddComponent(std::move(Component))) {
                    return false;
                }
            }
        }

        return true;
    }

    /**
     * @brief 이 액터가 소유한 지형 컴포넌트를 반환합니다.
     */
    Core::TArray<Engine::ULandscapeComponent*> Engine::ALandscape::GetLandscapeComponents() const {
        Core::TArray<Engine::ULandscapeComponent*> Result{};

        for (const auto& Component : GetComponents()) {
            if (auto* Landscape{CoreUObject::Cast<Engine::ULandscapeComponent>(Component.get())}; Landscape != nullptr) {
                Result.push_back(Landscape);
            }
        }

        return Result;
    }

    /**
     * @brief 하이트맵의 콘텐츠 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetHeightmapPath() const {
        return mHeightmapPath;
    }

    /**
     * @brief 하이트맵 경로를 지정합니다. 지형 컴포넌트를 만든 뒤에는 바꿀 수 없습니다.
     */
    bool Engine::ALandscape::SetHeightmapPath(const Core::FString& Path) {
        if (mHeightmapPath == Path) {
            return true;
        }

        if (Path.find('\0') != Core::FString::npos || HasLandscapeComponents()) {
            return false;
        }

        mHeightmapPath = Path;

        return true;
    }

    /**
     * @brief 서브섹션 한 변의 쿼드 수를 반환합니다.
     */
    Uint32 Engine::ALandscape::GetSubsectionSizeQuads() const {
        return mSubsectionSizeQuads;
    }

    /**
     * @brief 서브섹션 한 변의 쿼드 수를 지정합니다. 지형 컴포넌트를 만든 뒤에는 바꿀 수 없습니다.
     */
    bool Engine::ALandscape::SetSubsectionSizeQuads(Uint32 SubsectionSizeQuads) {
        if (mSubsectionSizeQuads == SubsectionSizeQuads) {
            return true;
        }

        if (!Asset::LandscapeDataAccess::IsValidSubsectionSizeQuads(SubsectionSizeQuads) || HasLandscapeComponents()) {
            return false;
        }

        mSubsectionSizeQuads = SubsectionSizeQuads;

        return true;
    }

    /**
     * @brief 컴포넌트 한 축의 서브섹션 수를 반환합니다.
     */
    Uint32 Engine::ALandscape::GetNumSubsections() const {
        return mNumSubsections;
    }

    /**
     * @brief 컴포넌트 한 축의 서브섹션 수를 지정합니다. 지형 컴포넌트를 만든 뒤에는 바꿀 수 없습니다.
     */
    bool Engine::ALandscape::SetNumSubsections(Uint32 NumSubsections) {
        if (mNumSubsections == NumSubsections) {
            return true;
        }

        if (NumSubsections == 0 || NumSubsections > Asset::LandscapeDataAccess::MaxNumSubsections || HasLandscapeComponents()) {
            return false;
        }

        mNumSubsections = NumSubsections;

        return true;
    }

    /**
     * @brief X축 컴포넌트 수를 반환합니다.
     */
    Uint32 Engine::ALandscape::GetComponentCountX() const {
        return mComponentCountX;
    }

    /**
     * @brief X축 컴포넌트 수를 지정합니다. 지형 컴포넌트를 만든 뒤에는 바꿀 수 없습니다.
     */
    bool Engine::ALandscape::SetComponentCountX(Uint32 ComponentCountX) {
        if (mComponentCountX == ComponentCountX) {
            return true;
        }

        if (ComponentCountX == 0 || ComponentCountX > MaxComponentCount || HasLandscapeComponents()) {
            return false;
        }

        mComponentCountX = ComponentCountX;

        return true;
    }

    /**
     * @brief Y축 컴포넌트 수를 반환합니다.
     */
    Uint32 Engine::ALandscape::GetComponentCountY() const {
        return mComponentCountY;
    }

    /**
     * @brief Y축 컴포넌트 수를 지정합니다. 지형 컴포넌트를 만든 뒤에는 바꿀 수 없습니다.
     */
    bool Engine::ALandscape::SetComponentCountY(Uint32 ComponentCountY) {
        if (mComponentCountY == ComponentCountY) {
            return true;
        }

        if (ComponentCountY == 0 || ComponentCountY > MaxComponentCount || HasLandscapeComponents()) {
            return false;
        }

        mComponentCountY = ComponentCountY;

        return true;
    }

    /**
     * @brief 컴포넌트 한 변의 쿼드 수를 반환합니다.
     */
    Uint32 Engine::ALandscape::GetComponentSizeQuads() const {
        return mSubsectionSizeQuads * mNumSubsections;
    }

    /**
     * @brief 이웃한 정점 사이의 수평 간격을 반환합니다.
     */
    Core::FLength Engine::ALandscape::GetCellSize() const {
        return mCellSize;
    }

    /**
     * @brief 정점 간격을 바꾸고 지형 컴포넌트의 메시를 다시 만듭니다.
     */
    bool Engine::ALandscape::SetCellSize(Core::FLength CellSize) {
        if (!CellSize.IsFinite() || CellSize <= 0_m) {
            return false;
        }

        if (mCellSize != CellSize) {
            mCellSize = CellSize;
            RebuildComponents();
        }

        return true;
    }

    /**
     * @brief 하이트맵 값 65535에 대응하는 높이를 반환합니다.
     */
    Core::FLength Engine::ALandscape::GetMaxHeight() const {
        return mMaxHeight;
    }

    /**
     * @brief 최대 높이를 바꾸고 지형 컴포넌트의 메시를 다시 만듭니다.
     */
    bool Engine::ALandscape::SetMaxHeight(Core::FLength MaxHeight) {
        if (!MaxHeight.IsFinite() || MaxHeight < 0_m) {
            return false;
        }

        if (mMaxHeight != MaxHeight) {
            mMaxHeight = MaxHeight;
            RebuildComponents();
        }

        return true;
    }

    /**
     * @brief 모든 지형 컴포넌트에 적용하는 머티리얼의 콘텐츠 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetLandscapeMaterialPath() const {
        return mLandscapeMaterialPath;
    }

    /**
     * @brief 모든 지형 컴포넌트에 적용하는 머티리얼을 바꿉니다.
     */
    bool Engine::ALandscape::SetLandscapeMaterialPath(const Core::FString& Path) {
        if (Path.find('\0') != Core::FString::npos) {
            return false;
        }

        const Core::TArray<Engine::ULandscapeComponent*> Components{GetLandscapeComponents()};

        for (Index_t Index{}; Index < Components.size(); ++Index) {
            if (!Components[Index]->SetMaterialPath(Path)) {
                // 일부 컴포넌트만 바뀌지 않도록 앞서 바꾼 컴포넌트를 되돌립니다.
                for (Index_t Applied{}; Applied < Index; ++Applied) {
                    Components[Applied]->SetMaterialPath(mLandscapeMaterialPath);
                }

                return false;
            }
        }

        mLandscapeMaterialPath = Path;

        return true;
    }

    /**
     * @brief 사전 쿠킹된 PhysX 하이트필드 에셋의 콘텐츠 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetCookedHeightFieldPath() const {
        return mCookedHeightFieldPath;
    }

    /**
     * @brief 사전 쿠킹된 PhysX 하이트필드 에셋 경로를 바꾸고 컴포넌트 물리 셋업을 갱신합니다.
     */
    bool Engine::ALandscape::SetCookedHeightFieldPath(const Core::FString& Path) {
        if (Path.find('\0') != Core::FString::npos) {
            return false;
        }

        if (mCookedHeightFieldPath != Path) {
            mCookedHeightFieldPath = Path;

            if (GetWorld() != nullptr && HasLandscapeComponents()) {
                RebuildComponents();
            }
        }

        return true;
    }

    /**
     * @brief 현재 지형 구성과 일치하는 사전 쿠킹 하이트필드 에셋을 로드해 반환합니다.
     */
    const Asset::UHeightFieldAsset* Engine::ALandscape::GetCookedHeightField() const {
        if (mCookedHeightFieldPath.empty()) {
            return nullptr;
        }

        const Engine::UWorld* World{GetWorld()};
        Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};

        if (Assets == nullptr) {
            return nullptr;
        }

        Core::FString Error{};
        const Asset::UHeightFieldAsset* Asset{Assets->LoadHeightField(Core::FilePath::FromUtf8(mCookedHeightFieldPath), Error)};

        if (Asset == nullptr) {
            return nullptr;
        }

        const bool Flat{mMaxHeight.GetBase() == 0.0f};

        return Asset->MatchesLayout(mSubsectionSizeQuads, mNumSubsections, mComponentCountX, mComponentCountY, Flat) ? Asset : nullptr;
    }

    /**
     * @brief 현재 지형의 모든 컴포넌트를 PhysX 하이트필드 바이너리로 오프라인 쿠킹해 에셋으로 저장하고 연결합니다.
     */
    bool Engine::ALandscape::CookHeightFieldAsset(const Core::FString& AssetPath, Core::FString& Error, std::size_t* OutCookedBytes) {
        Error.clear();
        if (OutCookedBytes != nullptr) {
            *OutCookedBytes = 0;
        }

        Engine::UWorld* World{GetWorld()};
        Asset::FAssetManager* Assets{World != nullptr ? World->GetAssets() : nullptr};
        const PhysicsRuntime::FPhysicsRuntime* PhysicsRuntime{World != nullptr ? World->GetPhysicsRuntime() : nullptr};

        if (Assets == nullptr || PhysicsRuntime == nullptr || !PhysicsRuntime->IsInitialized()) {
            Error = "Cooking a landscape height field requires project assets and an initialized PhysX runtime";
            return false;
        }

        const Asset::FHeightmap* Heightmap{GetHeightmap()};
        const Core::TArray<Engine::ULandscapeComponent*> Components{GetLandscapeComponents()};

        if (Heightmap == nullptr || Components.empty()) {
            Error = "Landscape has no heightmap or components to cook";
            return false;
        }

        auto CookedAsset{CoreUObject::NewObject<Asset::UHeightFieldAsset>()};
        const bool Flat{mMaxHeight.GetBase() == 0.0f};
        CookedAsset->SetLayout(mSubsectionSizeQuads, mNumSubsections, mComponentCountX, mComponentCountY, Flat);

        Int32 OffsetX{};
        Int32 OffsetY{};
        GetHeightmapOffsets(*Heightmap, OffsetX, OffsetY);

        const Uint32 SizeVerts{GetComponentSizeQuads() + 1};
        Core::TArray<std::uint16_t> Heights{};
        Heights.reserve(static_cast<std::size_t>(SizeVerts) * SizeVerts);

        for (const Engine::ULandscapeComponent* Component : Components) {
            Heights.clear();

            const Uint32 BaseX{Component->GetSectionBaseX()};
            const Uint32 BaseY{Component->GetSectionBaseY()};

            for (Uint32 Y{}; Y < SizeVerts; ++Y) {
                for (Uint32 X{}; X < SizeVerts; ++X) {
                    Heights.push_back(Asset::LandscapeDataAccess::GetHeightValue(*Heightmap, OffsetX, OffsetY, BaseX + X, BaseY + Y));
                }
            }

            Core::TArray<Uint8> CookedBytes{};
            if (!PhysicsRuntime::UBodySetup::CookHeightField(SizeVerts, SizeVerts, Heights, mMaxHeight, *PhysicsRuntime, CookedBytes) ||
                !CookedAsset->AddComponent(BaseX, BaseY, std::move(CookedBytes))) {
                Error = "Failed to cook PhysX height field for component " + Component->GetName();
                return false;
            }
        }

        const std::filesystem::path TargetPath{Core::FilePath::FromUtf8(AssetPath)};
        if (!Assets->SaveHeightField(TargetPath, *CookedAsset, Error)) {
            return false;
        }

        if (OutCookedBytes != nullptr) {
            *OutCookedBytes = CookedAsset->GetTotalCookedBytes();
        }

        Core::FString RelativeError{};
        const Core::FString RelativePath{Assets->GetRelativePath(TargetPath, RelativeError)};
        mCookedHeightFieldPath = RelativePath.empty() ? AssetPath : RelativePath;

        RebuildComponents();

        return true;
    }

    /**
     * @brief LOD 0으로 그리는 최소 화면 크기를 반환합니다.
     */
    float Engine::ALandscape::GetLOD0ScreenSize() const {
        return mLOD0ScreenSize;
    }

    /**
     * @brief LOD 0으로 그리는 최소 화면 크기를 바꿉니다.
     */
    bool Engine::ALandscape::SetLOD0ScreenSize(float LOD0ScreenSize) {
        if (!std::isfinite(LOD0ScreenSize) || LOD0ScreenSize <= 0.0f) {
            return false;
        }

        if (mLOD0ScreenSize != LOD0ScreenSize) {
            mLOD0ScreenSize = LOD0ScreenSize;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief LOD 1 경계를 정하는 나눗값을 반환합니다.
     */
    float Engine::ALandscape::GetLOD0DistributionSetting() const {
        return mLOD0DistributionSetting;
    }

    /**
     * @brief LOD 1 경계를 정하는 나눗값을 바꿉니다.
     */
    bool Engine::ALandscape::SetLOD0DistributionSetting(float LOD0DistributionSetting) {
        // 1이면 LOD 0과 LOD 1 경계가 겹쳐 선형 구간의 분모가 0이 됩니다.
        if (!std::isfinite(LOD0DistributionSetting) || LOD0DistributionSetting <= 1.0f) {
            return false;
        }

        if (mLOD0DistributionSetting != LOD0DistributionSetting) {
            mLOD0DistributionSetting = LOD0DistributionSetting;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief LOD 1 이후 경계마다 화면 크기를 나누는 값을 반환합니다.
     */
    float Engine::ALandscape::GetLODDistributionSetting() const {
        return mLODDistributionSetting;
    }

    /**
     * @brief LOD 1 이후 경계마다 화면 크기를 나누는 값을 바꿉니다.
     */
    bool Engine::ALandscape::SetLODDistributionSetting(float LODDistributionSetting) {
        // 1이면 로그의 밑이 1이 되어 LOD를 구할 수 없습니다.
        if (!std::isfinite(LODDistributionSetting) || LODDistributionSetting <= 1.0f) {
            return false;
        }

        if (mLODDistributionSetting != LODDistributionSetting) {
            mLODDistributionSetting = LODDistributionSetting;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 강제로 사용할 LOD를 반환합니다.
     */
    Int32 Engine::ALandscape::GetForcedLOD() const {
        return mForcedLOD;
    }

    /**
     * @brief 강제로 사용할 LOD를 바꿉니다. 컴포넌트의 마지막 LOD보다 크면 마지막 LOD로 그립니다.
     */
    bool Engine::ALandscape::SetForcedLOD(Int32 ForcedLOD) {
        if (ForcedLOD < -1 || ForcedLOD >= static_cast<Int32>(Asset::FLandscapeMeshBuilder::MaxLODCount)) {
            return false;
        }

        if (mForcedLOD != ForcedLOD) {
            mForcedLOD = ForcedLOD;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 강제 LOD를 체커보드로 번갈아 적용하는지 반환합니다.
     */
    bool Engine::ALandscape::GetForcedLODCheckerboard() const {
        return mForcedLODCheckerboard;
    }

    /**
     * @brief 강제 LOD를 체커보드로 번갈아 적용할지 바꿉니다.
     */
    bool Engine::ALandscape::SetForcedLODCheckerboard(bool ForcedLODCheckerboard) {
        if (mForcedLODCheckerboard != ForcedLODCheckerboard) {
            mForcedLODCheckerboard = ForcedLODCheckerboard;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief LOD를 고정했는지 반환합니다.
     */
    bool Engine::ALandscape::GetFreezeLOD() const {
        return mFreezeLOD;
    }

    /**
     * @brief LOD 고정 여부를 바꿉니다.
     */
    bool Engine::ALandscape::SetFreezeLOD(bool FreezeLOD) {
        if (mFreezeLOD != FreezeLOD) {
            mFreezeLOD = FreezeLOD;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 컴포넌트 경계를 이웃 LOD에 맞춰 잇는지 반환합니다.
     */
    bool Engine::ALandscape::GetStitchEdges() const {
        return mStitchEdges;
    }

    /**
     * @brief 컴포넌트 경계를 이웃 LOD에 맞춰 이을지 바꿉니다.
     */
    bool Engine::ALandscape::SetStitchEdges(bool StitchEdges) {
        if (mStitchEdges != StitchEdges) {
            mStitchEdges = StitchEdges;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief LOD가 바뀔 때 정점을 다음 LOD 위치로 옮겨 이어 주는지 반환합니다.
     */
    bool Engine::ALandscape::GetMorphLOD() const {
        return mMorphLOD;
    }

    /**
     * @brief LOD가 바뀔 때 정점을 다음 LOD 위치로 옮겨 이어 줄지 바꿉니다.
     */
    bool Engine::ALandscape::SetMorphLOD(bool MorphLOD) {
        if (mMorphLOD != MorphLOD) {
            mMorphLOD = MorphLOD;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 지형 컴포넌트가 메시를 만들 때 사용하는 하이트맵을 반환하며, 아직 읽지 않았으면 읽습니다.
     */
    const Asset::FHeightmap* Engine::ALandscape::GetHeightmap() {
        if (mHeightmapPath.empty()) {
            return nullptr;
        }

        if (mLoadedHeightmapPath != mHeightmapPath) {
            Asset::FAssetManager* Assets{GetWorld() != nullptr ? GetWorld()->GetAssets() : nullptr};

            // 장면을 불러오는 중처럼 에셋 관리자가 아직 없으면 읽지 않고, 다음 요청에서 다시 시도합니다.
            if (Assets == nullptr) {
                return nullptr;
            }

            Core::FString Error{};
            const auto ResolvedPath{Assets->ResolvePath(Core::FilePath::FromUtf8(mHeightmapPath), Error)};
            Asset::FHeightmap Heightmap{};

            // 실패도 기록해 두어 컴포넌트마다 같은 경고를 반복하지 않습니다.
            mLoadedHeightmapPath = mHeightmapPath;
            mHeightmapLoaded = !ResolvedPath.empty() && Heightmap.LoadFromFile(ResolvedPath, Error);

            if (!mHeightmapLoaded) {
                Core::ErrorHandler::Report("Landscape", "Cannot load the heightmap '" + mHeightmapPath + "': " + Error, Core::ErrorHandler::EErrorLevel::Warning);
            } else {
                // 거부하지 않고 읽되, 품질이 낮을 수 있는 입력은 경고합니다. LandscapeComponent마다 반복하지 않도록 하이트맵을 읽을 때 한 번만 남깁니다.
                if (Heightmap.GetSourceBitDepth() < 16) {
                    Core::ErrorHandler::Report("Landscape", "The heightmap '" + mHeightmapPath + "' is 8-bit; 16-bit is preferred. The terrain will show steps of MaxHeight / 255", Core::ErrorHandler::EErrorLevel::Warning);
                }

                if (Heightmap.GetSourceChannels() != 1) {
                    Core::ErrorHandler::Report("Landscape", "The heightmap '" + mHeightmapPath + "' is not single-channel grayscale; it was converted to luminance", Core::ErrorHandler::EErrorLevel::Warning);
                }
            }

            mHeightmap = std::move(Heightmap);
        }

        return mHeightmapLoaded ? &mHeightmap : nullptr;
    }

    /**
     * @brief 지형 컴포넌트가 하나라도 있는지 반환합니다.
     */
    bool Engine::ALandscape::HasLandscapeComponents() const {
        for (const auto& Component : GetComponents()) {
            if (CoreUObject::Cast<Engine::ULandscapeComponent>(Component.get()) != nullptr) {
                return true;
            }
        }

        return false;
    }

    /**
     * @brief 지형 컴포넌트의 렌더 프록시를 다시 만들어 바뀐 LOD 설정을 렌더러에 전달합니다.
     */
    void Engine::ALandscape::MarkComponentsRenderStateDirty() {
        for (Engine::ULandscapeComponent* Component : GetLandscapeComponents()) {
            Component->MarkRenderStateDirty();
        }
    }

    /**
     * @brief 월드에 등록된 지형 컴포넌트의 메시를 모두 다시 만듭니다.
     */
    void Engine::ALandscape::RebuildComponents() {
        for (Engine::ULandscapeComponent* Component : GetLandscapeComponents()) {
            if (Component->IsRegistered()) {
                Component->ResolveMesh();
            }
        }
    }

    /**
     * @brief 월드 위치 바로 아래(또는 위) 지형 표면의 월드 Z 높이를 구합니다.
     */
    bool Engine::ALandscape::GetHeightAtLocation(const FVector& WorldLocation, float& OutHeight) {
        const Asset::FHeightmap* Heightmap{};
        Uint32 VertexX{};
        Uint32 VertexY{};
        float AlphaX{};
        float AlphaY{};

        if (!FindQueryQuad(WorldLocation, Heightmap, VertexX, VertexY, AlphaX, AlphaY)) {
            return false;
        }

        Int32 OffsetX{};
        Int32 OffsetY{};
        GetHeightmapOffsets(*Heightmap, OffsetX, OffsetY);

        const auto GetHeight{[&](Uint32 X, Uint32 Y) {
            return Asset::LandscapeDataAccess::GetLocalHeight(Asset::LandscapeDataAccess::GetHeightValue(*Heightmap, OffsetX, OffsetY, X, Y), mMaxHeight);
        }};

        // 위쪽 변과 아래쪽 변을 X로 보간한 뒤 두 값을 Y로 보간합니다.
        const float Top{std::lerp(GetHeight(VertexX, VertexY), GetHeight(VertexX + 1, VertexY), AlphaX)};
        const float Bottom{std::lerp(GetHeight(VertexX, VertexY + 1), GetHeight(VertexX + 1, VertexY + 1), AlphaX)};
        const float Spacing{mCellSize.GetBase()};
        const FVector LocalSurface{(static_cast<float>(VertexX) + AlphaX) * Spacing, (static_cast<float>(VertexY) + AlphaY) * Spacing, std::lerp(Top, Bottom, AlphaY)};

        OutHeight = GetLandscapeTransform().TransformPosition(LocalSurface).z;

        return true;
    }

    /**
     * @brief 월드 위치 아래 지형 표면의 월드 법선을 구합니다.
     */
    bool Engine::ALandscape::GetNormalAtLocation(const FVector& WorldLocation, FVector& OutNormal) {
        const Asset::FHeightmap* Heightmap{};
        Uint32 VertexX{};
        Uint32 VertexY{};
        float AlphaX{};
        float AlphaY{};

        if (!FindQueryQuad(WorldLocation, Heightmap, VertexX, VertexY, AlphaX, AlphaY)) {
            return false;
        }

        Int32 OffsetX{};
        Int32 OffsetY{};
        GetHeightmapOffsets(*Heightmap, OffsetX, OffsetY);

        const auto GetNormal{[&](Uint32 X, Uint32 Y) {
            return Asset::LandscapeDataAccess::GetLocalNormal(*Heightmap, mCellSize, mMaxHeight, OffsetX, OffsetY, X, Y);
        }};

        const FVector Normal{GetNormal(VertexX, VertexY) * ((1.0f - AlphaX) * (1.0f - AlphaY)) + GetNormal(VertexX + 1, VertexY) * (AlphaX * (1.0f - AlphaY)) + GetNormal(VertexX, VertexY + 1) * ((1.0f - AlphaX) * AlphaY) + GetNormal(VertexX + 1, VertexY + 1) * (AlphaX * AlphaY)};

        // 정점 법선은 모두 (-dh/dx, -dh/dy, 1) 방향이라 Z가 양수이므로, 보간한 법선에서 로컬 기울기를 되돌립니다.
        const float SlopeX{-Normal.x / Normal.z};
        const float SlopeY{-Normal.y / Normal.z};

        // 법선을 그대로 변환하면 비균등 스케일에서 표면과 수직이 깨지므로, 두 접선을 월드로 변환해 외적합니다.
        const FTransform Transform{GetLandscapeTransform()};
        const FVector TangentX{Transform.TransformVector(FVector{1.0f, 0.0f, SlopeX})};
        const FVector TangentY{Transform.TransformVector(FVector{0.0f, 1.0f, SlopeY})};

        OutNormal = TangentX.Cross(TangentY).Normalized();

        return true;
    }

    /**
     * @brief 모든 LandscapeComponent의 LOD 0 메시를 정점이 겹치지 않는 하나의 월드 공간 삼각형 목록으로 내보냅니다.
     */
    bool Engine::ALandscape::GetLOD0Mesh(Core::TArray<FVector>& OutVertices, Core::TArray<Uint32>& OutIndices) {
        const Asset::FHeightmap* Heightmap{HasLandscapeComponents() ? GetHeightmap() : nullptr};

        if (Heightmap == nullptr) {
            return false;
        }

        Int32 OffsetX{};
        Int32 OffsetY{};
        GetHeightmapOffsets(*Heightmap, OffsetX, OffsetY);

        const Uint32 SizeQuadsX{GetComponentSizeQuads() * mComponentCountX};
        const Uint32 SizeQuadsY{GetComponentSizeQuads() * mComponentCountY};
        const Uint32 SizeVertsX{SizeQuadsX + 1};
        const Uint32 SizeVertsY{SizeQuadsY + 1};
        const FTransform Transform{GetLandscapeTransform()};

        Core::TArray<FVector> Vertices{};
        Core::TArray<Uint32> Indices{};

        Vertices.reserve(static_cast<std::size_t>(SizeVertsX) * SizeVertsY);
        Indices.reserve(static_cast<std::size_t>(SizeQuadsX) * SizeQuadsY * 6);

        // 컴포넌트 메시도 지형 전체 정점 좌표로 높이를 읽으므로, 전체 격자를 한 번에 돌면 경계 정점이 한 번만 들어갑니다.
        for (Uint32 Y{}; Y < SizeVertsY; ++Y) {
            for (Uint32 X{}; X < SizeVertsX; ++X) {
                Vertices.push_back(Transform.TransformPosition(Asset::LandscapeDataAccess::GetLocalVertex(*Heightmap, mCellSize, mMaxHeight, OffsetX, OffsetY, X, Y)));
            }
        }

        for (Uint32 QuadY{}; QuadY < SizeQuadsY; ++QuadY) {
            for (Uint32 QuadX{}; QuadX < SizeQuadsX; ++QuadX) {
                const Uint32 TopLeft{QuadY * SizeVertsX + QuadX};
                const Uint32 TopRight{TopLeft + 1};
                const Uint32 BottomLeft{TopLeft + SizeVertsX};
                const Uint32 BottomRight{BottomLeft + 1};

                // 렌더 메시(FLandscapeMeshBuilder::AppendLODIndices)와 같은 대각선 분할·감김 순서입니다.
                Indices.insert(Indices.end(), {TopLeft, TopRight, BottomRight, TopLeft, BottomRight, BottomLeft});
            }
        }

        OutVertices = std::move(Vertices);
        OutIndices = std::move(Indices);

        return true;
    }

    /**
     * @brief 높이·법선 질의에 쓸 쿼드와 쿼드 안의 보간 비율을 구합니다.
     */
    bool Engine::ALandscape::FindQueryQuad(const FVector& WorldLocation, const Asset::FHeightmap*& OutHeightmap, Uint32& OutVertexX, Uint32& OutVertexY, float& OutAlphaX, float& OutAlphaY) {
        const Asset::FHeightmap* Heightmap{HasLandscapeComponents() ? GetHeightmap() : nullptr};

        if (Heightmap == nullptr) {
            return false;
        }

        const FVector Local{GetLandscapeTransform().InverseTransformPosition(WorldLocation)};
        const float Spacing{mCellSize.GetBase()};
        const float GridX{Local.x / Spacing};
        const float GridY{Local.y / Spacing};
        const Uint32 SizeQuadsX{GetComponentSizeQuads() * mComponentCountX};
        const Uint32 SizeQuadsY{GetComponentSizeQuads() * mComponentCountY};

        // 비교를 부정형으로 써서 NaN 위치도 범위 밖으로 걸러냅니다.
        if (!(GridX >= 0.0f && GridX <= static_cast<float>(SizeQuadsX) && GridY >= 0.0f && GridY <= static_cast<float>(SizeQuadsY))) {
            return false;
        }

        // 마지막 정점 위의 위치는 마지막 쿼드의 끝(비율 1)으로 봅니다.
        OutVertexX = std::min(static_cast<Uint32>(GridX), SizeQuadsX - 1);
        OutVertexY = std::min(static_cast<Uint32>(GridY), SizeQuadsY - 1);
        OutAlphaX = GridX - static_cast<float>(OutVertexX);
        OutAlphaY = GridY - static_cast<float>(OutVertexY);
        OutHeightmap = Heightmap;

        return true;
    }

    /**
     * @brief 하이트맵을 지형 가운데에 두는 정점→하이트맵 픽셀 오프셋을 구합니다.
     */
    void Engine::ALandscape::GetHeightmapOffsets(const Asset::FHeightmap& Heightmap, Int32& OutOffsetX, Int32& OutOffsetY) const {
        OutOffsetX = Asset::LandscapeDataAccess::GetCenteredOffset(Heightmap.GetWidth(), GetComponentSizeQuads() * mComponentCountX);
        OutOffsetY = Asset::LandscapeDataAccess::GetCenteredOffset(Heightmap.GetHeight(), GetComponentSizeQuads() * mComponentCountY);
    }

    /**
     * @brief 지형 로컬 공간을 월드 공간으로 바꾸는 루트 컴포넌트의 변환을 반환합니다.
     */
    FTransform Engine::ALandscape::GetLandscapeTransform() const {
        const Engine::USceneComponent* Root{GetRootComponent()};

        // LandscapeComponent는 루트와 같은 월드 변환을 따라가며, 정점에는 SectionBase 오프셋까지 들어 있습니다.
        return Root != nullptr ? Root->GetTransform() : FTransform{};
    }

    /**
     * @brief 스플랫 맵(네 레이어 가중치 RGBA) 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetSplatMapPath() const {
        return mSplatMapPath;
    }

    /**
     * @brief 스플랫 맵(네 레이어 가중치 RGBA) 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ALandscape::SetSplatMapPath(const Core::FString& Path) {
        return SetTexturePathAt(0, Path);
    }

    /**
     * @brief 레이어 0 Albedo 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetLayer0AlbedoPath() const {
        return mLayer0AlbedoPath;
    }

    /**
     * @brief 레이어 0 Albedo 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ALandscape::SetLayer0AlbedoPath(const Core::FString& Path) {
        return SetTexturePathAt(1, Path);
    }

    /**
     * @brief 레이어 1 Albedo 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetLayer1AlbedoPath() const {
        return mLayer1AlbedoPath;
    }

    /**
     * @brief 레이어 1 Albedo 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ALandscape::SetLayer1AlbedoPath(const Core::FString& Path) {
        return SetTexturePathAt(2, Path);
    }

    /**
     * @brief 레이어 2 Albedo 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetLayer2AlbedoPath() const {
        return mLayer2AlbedoPath;
    }

    /**
     * @brief 레이어 2 Albedo 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ALandscape::SetLayer2AlbedoPath(const Core::FString& Path) {
        return SetTexturePathAt(3, Path);
    }

    /**
     * @brief 레이어 3 Albedo 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetLayer3AlbedoPath() const {
        return mLayer3AlbedoPath;
    }

    /**
     * @brief 레이어 3 Albedo 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ALandscape::SetLayer3AlbedoPath(const Core::FString& Path) {
        return SetTexturePathAt(4, Path);
    }

    /**
     * @brief 레이어 0 노멀 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetLayer0NormalPath() const {
        return mLayer0NormalPath;
    }

    /**
     * @brief 레이어 0 노멀 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ALandscape::SetLayer0NormalPath(const Core::FString& Path) {
        return SetTexturePathAt(5, Path);
    }

    /**
     * @brief 레이어 1 노멀 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetLayer1NormalPath() const {
        return mLayer1NormalPath;
    }

    /**
     * @brief 레이어 1 노멀 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ALandscape::SetLayer1NormalPath(const Core::FString& Path) {
        return SetTexturePathAt(6, Path);
    }

    /**
     * @brief 레이어 2 노멀 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetLayer2NormalPath() const {
        return mLayer2NormalPath;
    }

    /**
     * @brief 레이어 2 노멀 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ALandscape::SetLayer2NormalPath(const Core::FString& Path) {
        return SetTexturePathAt(7, Path);
    }

    /**
     * @brief 레이어 3 노멀 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ALandscape::GetLayer3NormalPath() const {
        return mLayer3NormalPath;
    }

    /**
     * @brief 레이어 3 노멀 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ALandscape::SetLayer3NormalPath(const Core::FString& Path) {
        return SetTexturePathAt(8, Path);
    }

    /**
     * @brief 슬롯 번호에 해당하는 경로 멤버를 반환합니다.
     */
    Core::FString& Engine::ALandscape::PathSlot(Index_t Slot) {
        const Core::TStaticArray<Core::FString*, 9> Slots{&mSplatMapPath, &mLayer0AlbedoPath, &mLayer1AlbedoPath, &mLayer2AlbedoPath, &mLayer3AlbedoPath, &mLayer0NormalPath, &mLayer1NormalPath, &mLayer2NormalPath, &mLayer3NormalPath};

        return *Slots[Slot];
    }

    /**
     * @brief 텍스처 슬롯 하나의 경로를 검증해 바꾸고 텍스처를 다시 해석합니다.
     */
    bool Engine::ALandscape::SetTexturePathAt(Index_t Slot, const Core::FString& Path) {
        if (Slot >= mTextures.size() || Path.find('\0') != Core::FString::npos) {
            return false;
        }

        const std::filesystem::path AssetPath{Core::FilePath::FromUtf8(Path).lexically_normal()};

        if (!Path.empty() && (Core::FilePath::GetContentMount(AssetPath) == Core::FilePath::EContentMount::Invalid || AssetPath.begin() == AssetPath.end() || *AssetPath.begin() == L".." || !AssetPath.has_filename() || AssetPath == L".")) {
            return false;
        }

        const Core::FString Normalized{Path.empty() ? Path : Core::FilePath::ToGenericUtf8(AssetPath)};
        Asset::FAssetManager* Assets{GetWorld() != nullptr ? GetWorld()->GetAssets() : nullptr};
        Asset::UTexture2D* Texture{LoadSlotTexture(Assets, Slot, Normalized)};

        // 역직렬화처럼 에셋 관리자가 아직 없으면 경로만 저장하고, 등록할 때 ResolveSplatTextures가 읽습니다.
        if (!Normalized.empty() && Assets != nullptr && Texture == nullptr) {
            return false;
        }

        PathSlot(Slot) = Normalized;
        mTextures[Slot] = Texture;
        MarkComponentsRenderStateDirty();

        return true;
    }

    /**
     * @brief 저장된 경로로 스플랫 텍스처 아홉 장을 에셋 관리자에서 다시 읽습니다.
     */
    void Engine::ALandscape::ResolveSplatTextures() {
        Asset::FAssetManager* Assets{GetWorld() != nullptr ? GetWorld()->GetAssets() : nullptr};

        // 장면을 불러오는 중처럼 에셋 관리자가 아직 없으면 읽지 않고, 다음 요청에서 다시 시도합니다.
        if (Assets == nullptr) {
            return;
        }

        for (Index_t Slot{}; Slot < mTextures.size(); ++Slot) {
            mTextures[Slot] = LoadSlotTexture(Assets, Slot, PathSlot(Slot));
        }

        mSplatTexturesResolved = true;
    }

    /**
     * @brief 레이어 반복 길이(m)를 반환합니다.
     */
    Core::FLength Engine::ALandscape::GetTileLength(Index_t Layer) const {
        const Core::TStaticArray<Core::FLength, 4> Lengths{mTileLength0, mTileLength1, mTileLength2, mTileLength3};

        return Layer < Lengths.size() ? Lengths[Layer] : 0_m;
    }

    /**
     * @brief 레이어 반복 길이(m)를 바꿉니다.
     */
    bool Engine::ALandscape::SetTileLength(Index_t Layer, Core::FLength Length) {
        if (Layer >= 4 || !Length.IsFinite() || Length <= 0_m) {
            return false;
        }

        Core::FLength& Target{Layer == 0 ? mTileLength0 : Layer == 1 ? mTileLength1 : Layer == 2 ? mTileLength2 : mTileLength3};

        if (Target != Length) {
            Target = Length;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 레이어 0 반복 길이를 반환합니다.
     */
    Core::FLength Engine::ALandscape::GetTileLength0() const {
        return mTileLength0;
    }

    /**
     * @brief 레이어 0 반복 길이를 바꿉니다.
     */
    bool Engine::ALandscape::SetTileLength0(Core::FLength Length) {
        return SetTileLength(0, Length);
    }

    /**
     * @brief 레이어 1 반복 길이를 반환합니다.
     */
    Core::FLength Engine::ALandscape::GetTileLength1() const {
        return mTileLength1;
    }

    /**
     * @brief 레이어 1 반복 길이를 바꿉니다.
     */
    bool Engine::ALandscape::SetTileLength1(Core::FLength Length) {
        return SetTileLength(1, Length);
    }

    /**
     * @brief 레이어 2 반복 길이를 반환합니다.
     */
    Core::FLength Engine::ALandscape::GetTileLength2() const {
        return mTileLength2;
    }

    /**
     * @brief 레이어 2 반복 길이를 바꿉니다.
     */
    bool Engine::ALandscape::SetTileLength2(Core::FLength Length) {
        return SetTileLength(2, Length);
    }

    /**
     * @brief 레이어 3 반복 길이를 반환합니다.
     */
    Core::FLength Engine::ALandscape::GetTileLength3() const {
        return mTileLength3;
    }

    /**
     * @brief 레이어 3 반복 길이를 바꿉니다.
     */
    bool Engine::ALandscape::SetTileLength3(Core::FLength Length) {
        return SetTileLength(3, Length);
    }

    /**
     * @brief 레이어의 타일링 변형 세기를 반환합니다.
     */
    float Engine::ALandscape::GetTilingVariation(Index_t Layer) const {
        const Core::TStaticArray<float, 4> Strengths{mTilingVariation0, mTilingVariation1, mTilingVariation2, mTilingVariation3};

        return Layer < Strengths.size() ? Strengths[Layer] : 0.0f;
    }

    /**
     * @brief 레이어의 타일링 변형 세기를 바꿉니다.
     */
    bool Engine::ALandscape::SetTilingVariation(Index_t Layer, float Strength) {
        if (Layer >= 4 || !std::isfinite(Strength) || Strength < 0.0f || Strength > 1.0f) {
            return false;
        }

        float& Target{Layer == 0 ? mTilingVariation0 : Layer == 1 ? mTilingVariation1 : Layer == 2 ? mTilingVariation2 : mTilingVariation3};

        if (Target != Strength) {
            Target = Strength;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 타일링 변형 노이즈 한 칸의 길이를 반환합니다.
     */
    Core::FLength Engine::ALandscape::GetVariationCellSize() const {
        return mVariationCellSize;
    }

    /**
     * @brief 타일링 변형 노이즈 한 칸의 길이를 바꿉니다.
     */
    bool Engine::ALandscape::SetVariationCellSize(Core::FLength Length) {
        if (!Length.IsFinite() || Length <= 0_m) {
            return false;
        }

        if (mVariationCellSize != Length) {
            mVariationCellSize = Length;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 타일링 변형의 두 번째 샘플 UV 회전 각도(도)를 반환합니다.
     */
    float Engine::ALandscape::GetVariationRotation() const {
        return mVariationRotation;
    }

    /**
     * @brief 타일링 변형의 두 번째 샘플 UV 회전 각도(도)를 바꿉니다.
     */
    bool Engine::ALandscape::SetVariationRotation(float Degrees) {
        if (!std::isfinite(Degrees) || Degrees < 0.0f || Degrees > 360.0f) {
            return false;
        }

        if (mVariationRotation != Degrees) {
            mVariationRotation = Degrees;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 레이어 0 타일링 변형 세기를 반환합니다.
     */
    float Engine::ALandscape::GetTilingVariation0() const {
        return mTilingVariation0;
    }

    /**
     * @brief 레이어 0 타일링 변형 세기를 바꿉니다.
     */
    bool Engine::ALandscape::SetTilingVariation0(float Strength) {
        return SetTilingVariation(0, Strength);
    }

    /**
     * @brief 레이어 1 타일링 변형 세기를 반환합니다.
     */
    float Engine::ALandscape::GetTilingVariation1() const {
        return mTilingVariation1;
    }

    /**
     * @brief 레이어 1 타일링 변형 세기를 바꿉니다.
     */
    bool Engine::ALandscape::SetTilingVariation1(float Strength) {
        return SetTilingVariation(1, Strength);
    }

    /**
     * @brief 레이어 2 타일링 변형 세기를 반환합니다.
     */
    float Engine::ALandscape::GetTilingVariation2() const {
        return mTilingVariation2;
    }

    /**
     * @brief 레이어 2 타일링 변형 세기를 바꿉니다.
     */
    bool Engine::ALandscape::SetTilingVariation2(float Strength) {
        return SetTilingVariation(2, Strength);
    }

    /**
     * @brief 레이어 3 타일링 변형 세기를 반환합니다.
     */
    float Engine::ALandscape::GetTilingVariation3() const {
        return mTilingVariation3;
    }

    /**
     * @brief 레이어 3 타일링 변형 세기를 바꿉니다.
     */
    bool Engine::ALandscape::SetTilingVariation3(float Strength) {
        return SetTilingVariation(3, Strength);
    }

    /**
     * @brief 레이어 타일링 UV를 구하는 좌표 공간을 반환합니다.
     */
    Engine::ESplatTilingSpace Engine::ALandscape::GetTilingSpace() const {
        return mTilingSpace;
    }

    /**
     * @brief 레이어 타일링 UV를 구하는 좌표 공간을 바꿉니다.
     */
    bool Engine::ALandscape::SetTilingSpace(Engine::ESplatTilingSpace Space) {
        if (Space >= Engine::ESplatTilingSpace::Count) {
            return false;
        }

        if (mTilingSpace != Space) {
            mTilingSpace = Space;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 스플랫 디버그 표시 방식을 반환합니다.
     */
    Engine::ESplatDebugMode Engine::ALandscape::GetSplatDebugMode() const {
        return mSplatDebugMode;
    }

    /**
     * @brief 스플랫 디버그 표시 방식을 바꿉니다.
     */
    bool Engine::ALandscape::SetSplatDebugMode(Engine::ESplatDebugMode Mode) {
        if (Mode >= Engine::ESplatDebugMode::Count) {
            return false;
        }

        if (mSplatDebugMode != Mode) {
            mSplatDebugMode = Mode;
            MarkComponentsRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 머티리얼이 없을 때 쓰는 SplatBasic 머티리얼을 처음 필요할 때 만들어 반환합니다.
     */
    Asset::UMaterial* Engine::ALandscape::GetFallbackMaterial() const {
        if (mFallbackMaterial == nullptr) {
            auto Material{CoreUObject::NewObject<Asset::UMaterial>()};
            Material->SetName("SplatBasicFallback");
            Material->SetShader(RenderCore::UShader::GetSplatBasic());
            mFallbackMaterial = std::move(Material);
        }

        return mFallbackMaterial.get();
    }

    /**
     * @brief LandscapeComponent 프록시에 넣을 스플랫 텍스처와 상수를 만듭니다.
     */
    Engine::FSplatSceneData Engine::ALandscape::GetSplatSceneData() {
        // 프록시를 만드는 중에 불리므로 렌더 상태를 다시 표시하지 않고 텍스처만 읽습니다.
        if (!mSplatTexturesResolved) {
            ResolveSplatTextures();
        }

        Engine::FSplatSceneData Data{};
        Data.mSplatMap = mRuntimeSplatMap != nullptr ? mRuntimeSplatMap.get() : mTextures[0].Get();

        for (Index_t Layer{}; Layer < 4; ++Layer) {
            Data.mLayerAlbedo[Layer] = mTextures[1 + Layer];
            Data.mLayerNormal[Layer] = mTextures[5 + Layer];
        }

        Data.mTileLengths = {mTileLength0.GetBase(), mTileLength1.GetBase(), mTileLength2.GetBase(), mTileLength3.GetBase()};

        // 메시 UV가 하이트맵 전체를 0~1로 덮으므로, 지형 크기도 컴포넌트 경계 상자가 아니라 하이트맵 전체 범위입니다.
        if (const Asset::FHeightmap* Heightmap{GetHeightmap()}; Heightmap != nullptr) {
            const float Spacing{mCellSize.GetBase()};

            Data.mTerrainSize = {Spacing * static_cast<float>(std::max<Uint32>(Heightmap->GetWidth(), 2) - 1), Spacing * static_cast<float>(std::max<Uint32>(Heightmap->GetHeight(), 2) - 1)};
        }

        Data.mVariationStrength = {mTilingVariation0, mTilingVariation1, mTilingVariation2, mTilingVariation3};
        Data.mVariationCellSize = mVariationCellSize.GetBase();
        Data.mVariationRotation = mVariationRotation;
        Data.mTilingSpace = mTilingSpace;
        Data.mDebugMode = mSplatDebugMode;

        return Data;
    }

    namespace {

        /**
         * @brief 스플랫 레이어 번호가 저장된 픽셀 바이트의 몇 번째인지 반환합니다.
         * @details BGRA8은 바이트가 B,G,R,A 순이라 레이어 0(R)이 2번째 바이트입니다.
         */
        std::size_t GetLayerByte(Asset::ETextureFormat Format, Index_t Layer) {
            static constexpr std::size_t BGRAOrder[4]{2, 1, 0, 3};

            return Format == Asset::ETextureFormat::BGRA8 ? BGRAOrder[Layer] : static_cast<std::size_t>(Layer);
        }

    }

    /**
     * @brief 스플랫 맵의 런타임 복사본을 만듭니다.
     */
    bool Engine::ALandscape::EnsureRuntimeSplatMap() {
        if (mRuntimeSplatMap != nullptr) {
            return true;
        }

        const Engine::UWorld* World{GetWorld()};

        // 에디터 월드는 원본 에셋을 보여 주는 곳이므로 복사본을 만들지 않습니다.
        if (World == nullptr || (World->GetWorldType() != Engine::EWorldType::PIE && World->GetWorldType() != Engine::EWorldType::Game)) {
            return false;
        }

        if (!mSplatTexturesResolved) {
            ResolveSplatTextures();
        }

        const Asset::UTexture2D* Source{mTextures[0].Get()};

        if (Source == nullptr) {
            return false;
        }

        auto Copy{CoreUObject::NewObject<Asset::UTexture2D>()};
        const bool Copied{!Source->GetDDSData().empty() ? Copy->SetDDSData(Source->GetDDSData(), false) : Copy->SetPixels(Source->GetSizeX(), Source->GetSizeY(), Source->GetFormat(), Source->GetPixels())};

        if (!Copied || !Copy->SetSRGB(false) || !Copy->EnableCpuEditing()) {
            return false;
        }

        mRuntimeSplatMap = std::move(Copy);

        // 이미 만든 프록시가 원본을 가리키므로 한 번 다시 만들어 복사본으로 바꿉니다.
        MarkComponentsRenderStateDirty();

        return true;
    }

    /**
     * @brief 런타임 스플랫 복사본이 있는지 반환합니다.
     */
    bool Engine::ALandscape::HasRuntimeSplatMap() const {
        return mRuntimeSplatMap != nullptr;
    }

    /**
     * @brief 월드 위치를 스플랫 맵 UV로 바꿉니다.
     */
    bool Engine::ALandscape::WorldToSplatUV(const FVector& WorldLocation, float& OutU, float& OutV) {
        const Asset::FHeightmap* Heightmap{HasLandscapeComponents() ? GetHeightmap() : nullptr};

        if (Heightmap == nullptr) {
            return false;
        }

        Int32 OffsetX{};
        Int32 OffsetY{};
        GetHeightmapOffsets(*Heightmap, OffsetX, OffsetY);

        // 메시 정점 (x, y)의 UV는 (x - Offset) / (크기 - 1)이므로 같은 식을 연속 좌표에 적용합니다.
        const FVector Local{GetLandscapeTransform().InverseTransformPosition(WorldLocation)};
        const float Spacing{mCellSize.GetBase()};
        const float PixelX{Local.x / Spacing - static_cast<float>(OffsetX)};
        const float PixelY{Local.y / Spacing - static_cast<float>(OffsetY)};
        const float U{PixelX / static_cast<float>(std::max<Uint32>(Heightmap->GetWidth() - 1, 1))};
        const float V{PixelY / static_cast<float>(std::max<Uint32>(Heightmap->GetHeight() - 1, 1))};

        // 부정형 비교로 NaN도 범위 밖으로 걸러냅니다.
        if (!(U >= 0.0f && U <= 1.0f && V >= 0.0f && V <= 1.0f)) {
            return false;
        }

        OutU = U;
        OutV = V;

        return true;
    }

    /**
     * @brief 월드 위치의 스플랫 가중치를 이중선형으로 읽습니다.
     */
    bool Engine::ALandscape::SampleSplatWeights(const FVector& WorldLocation, FVector4& OutWeights) {
        float U{};
        float V{};

        if (!WorldToSplatUV(WorldLocation, U, V)) {
            return false;
        }

        if (!mSplatTexturesResolved) {
            ResolveSplatTextures();
        }

        const Asset::UTexture2D* Texture{mRuntimeSplatMap != nullptr ? mRuntimeSplatMap.get() : mTextures[0].Get()};

        if (Texture == nullptr) {
            return false;
        }

        const Uint8* Pixels{mRuntimeSplatMap != nullptr ? mRuntimeSplatMap->GetEditablePixels() : Texture->GetPixels().data()};
        const Uint32 Width{Texture->GetSizeX()};
        const Uint32 Height{Texture->GetSizeY()};
        const Asset::ETextureFormat Format{Texture->GetFormat()};

        if (Pixels == nullptr || Width == 0 || Height == 0 || (Format != Asset::ETextureFormat::RGBA8 && Format != Asset::ETextureFormat::BGRA8)) {
            return false;
        }

        // 셰이더의 이중선형 샘플링과 같이 텍셀 중심이 +0.5인 좌표입니다.
        const float TexelX{std::clamp(U * static_cast<float>(Width) - 0.5f, 0.0f, static_cast<float>(Width - 1))};
        const float TexelY{std::clamp(V * static_cast<float>(Height) - 0.5f, 0.0f, static_cast<float>(Height - 1))};
        const Uint32 X0{static_cast<Uint32>(TexelX)};
        const Uint32 Y0{static_cast<Uint32>(TexelY)};
        const Uint32 X1{std::min(X0 + 1, Width - 1)};
        const Uint32 Y1{std::min(Y0 + 1, Height - 1)};
        const float AlphaX{TexelX - static_cast<float>(X0)};
        const float AlphaY{TexelY - static_cast<float>(Y0)};
        float Result[4]{};

        for (Index_t Layer{}; Layer < 4; ++Layer) {
            const std::size_t Byte{GetLayerByte(Format, Layer)};
            const auto At{[&](Uint32 X, Uint32 Y) {
                return static_cast<float>(Pixels[(static_cast<std::size_t>(Y) * Width + X) * 4 + Byte]) / 255.0f;
            }};

            Result[Layer] = std::lerp(std::lerp(At(X0, Y0), At(X1, Y0), AlphaX), std::lerp(At(X0, Y1), At(X1, Y1), AlphaX), AlphaY);
        }

        OutWeights = FVector4{Result[0], Result[1], Result[2], Result[3]};

        return true;
    }

    /**
     * @brief 월드 위치 주변의 가중치를 한 레이어에서 다른 레이어로 옮깁니다.
     */
    bool Engine::ALandscape::PaintSplatTransfer(const FVector& WorldLocation, Core::FLength Radius, Index_t FromLayer, Index_t ToLayer, float Amount) {
        if (mRuntimeSplatMap == nullptr || FromLayer >= 4 || ToLayer >= 4 || FromLayer == ToLayer || !(Amount > 0.0f)) {
            return false;
        }

        float U{};
        float V{};

        if (!WorldToSplatUV(WorldLocation, U, V)) {
            return false;
        }

        const Asset::FHeightmap* Heightmap{GetHeightmap()};
        Uint8* Pixels{mRuntimeSplatMap->GetEditablePixels()};
        const Uint32 Width{mRuntimeSplatMap->GetSizeX()};
        const Uint32 Height{mRuntimeSplatMap->GetSizeY()};
        const Asset::ETextureFormat Format{mRuntimeSplatMap->GetFormat()};

        if (Heightmap == nullptr || Pixels == nullptr || Width == 0 || Height == 0) {
            return false;
        }

        // 스플랫 한 텍셀의 지형 로컬 길이: 하이트맵 전체 범위를 텍스처 폭으로 나눕니다.
        const float TerrainWidth{mCellSize.GetBase() * static_cast<float>(std::max<Uint32>(Heightmap->GetWidth(), 2) - 1)};
        const float TerrainHeight{mCellSize.GetBase() * static_cast<float>(std::max<Uint32>(Heightmap->GetHeight(), 2) - 1)};
        // 반지름이 한 텍셀보다 작으면 어떤 텍셀도 원 안에 들지 못하므로 최소 1.5텍셀을 보장합니다.
        const float RadiusX{std::max(Radius.GetBase() / (TerrainWidth / static_cast<float>(Width)), 1.5f)};
        const float RadiusY{std::max(Radius.GetBase() / (TerrainHeight / static_cast<float>(Height)), 1.5f)};
        const float CenterX{U * static_cast<float>(Width) - 0.5f};
        const float CenterY{V * static_cast<float>(Height) - 0.5f};
        const Int32 MinX{std::max<Int32>(static_cast<Int32>(std::floor(CenterX - RadiusX)), 0)};
        const Int32 MaxX{std::min<Int32>(static_cast<Int32>(std::ceil(CenterX + RadiusX)), static_cast<Int32>(Width) - 1)};
        const Int32 MinY{std::max<Int32>(static_cast<Int32>(std::floor(CenterY - RadiusY)), 0)};
        const Int32 MaxY{std::min<Int32>(static_cast<Int32>(std::ceil(CenterY + RadiusY)), static_cast<Int32>(Height) - 1)};

        if (MinX > MaxX || MinY > MaxY) {
            return false;
        }

        const std::size_t FromByte{GetLayerByte(Format, FromLayer)};
        const std::size_t ToByte{GetLayerByte(Format, ToLayer)};
        const float Strength{std::clamp(Amount, 0.0f, 1.0f)};
        bool Changed{};

        for (Int32 Y{MinY}; Y <= MaxY; ++Y) {
            for (Int32 X{MinX}; X <= MaxX; ++X) {
                const float DeltaX{(static_cast<float>(X) - CenterX) / RadiusX};
                const float DeltaY{(static_cast<float>(Y) - CenterY) / RadiusY};
                const float Distance{std::sqrt(DeltaX * DeltaX + DeltaY * DeltaY)};

                if (Distance >= 1.0f) {
                    continue;
                }

                // 가장자리로 갈수록 0에 가까워지는 smoothstep 감쇠입니다.
                const float Falloff{1.0f - Distance};
                const float Weight{Strength * Falloff * Falloff * (3.0f - 2.0f * Falloff)};
                Uint8* Texel{Pixels + (static_cast<std::size_t>(Y) * Width + static_cast<std::size_t>(X)) * 4};

                // 합을 유지하도록 줄인 만큼 대상 레이어에 더하며, 8비트 반올림 손실을 없앱니다.
                const Uint32 Moved{std::min<Uint32>(static_cast<Uint32>(std::lround(static_cast<float>(Texel[FromByte]) * Weight)), 255u - Texel[ToByte])};

                if (Moved == 0) {
                    continue;
                }

                Texel[FromByte] = static_cast<Uint8>(Texel[FromByte] - Moved);
                Texel[ToByte] = static_cast<Uint8>(Texel[ToByte] + Moved);
                Changed = true;
            }
        }

        if (!Changed) {
            return true;
        }

        return mRuntimeSplatMap->CommitRegion(static_cast<Uint32>(MinX), static_cast<Uint32>(MinY), static_cast<Uint32>(MaxX - MinX + 1), static_cast<Uint32>(MaxY - MinY + 1));
    }

}
