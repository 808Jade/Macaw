/**
 * @file ALandscape.cpp
 * @brief 지형 액터의 구현입니다.
 * @ingroup Engine
 */

#include "Engine/ALandscape.h"
#include "Asset/FAssetManager.h"
#include "Asset/LandscapeDataAccess.h"
#include "Core/Base/ErrorHandler.h"
#include "Core/FilePath.h"
#include "Core/Literals/UnitLiterals.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/ULandscapeComponent.h"
#include "Engine/Component/USceneComponent.h"
#include "Engine/UWorld.h"

#include <string>
#include <utility>

namespace Engine {

    using namespace Core::Literals;

    /**
     * @brief 간격 1m, 최대 높이 512m(언리얼 기본 스케일 Z 100과 같은 범위), 64쿼드 섹션, 컴포넌트당 1×1 섹션, 컴포넌트 1개이고 하이트맵이 없는 지형 액터를 구성합니다.
     */
    Engine::ALandscape::ALandscape()
        : mSubsectionSizeQuads{Asset::LandscapeDataAccess::DefaultSubsectionSizeQuads},
          mCellSize{1_m},
          mMaxHeight{512_m} {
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
     * @brief 월드에 등록된 지형 컴포넌트의 메시를 모두 다시 만듭니다.
     */
    void Engine::ALandscape::RebuildComponents() {
        for (Engine::ULandscapeComponent* Component : GetLandscapeComponents()) {
            if (Component->IsRegistered()) {
                Component->ResolveMesh();
            }
        }
    }

}
