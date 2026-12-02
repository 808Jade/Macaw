/**
 * @file ALevelTransitionVolume.cpp
 * @brief 레벨 전환 트리거 볼륨 액터의 구현입니다.
 * @ingroup Engine
 */

#include "Engine/ALevelTransitionVolume.h"
#include "Core/Literals/UnitLiterals.h"
#include "Core/Log/Log.h"
#include "CoreUObject/Reflection/Cast.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/UBoxComponent.h"
#include "Engine/Component/UCapsuleComponent.h"
#include "Engine/UWorld.h"

#include <utility>

using namespace Core::Literals;

namespace Engine {

    namespace {
        DEFINE_LOG_CATEGORY_STATIC(LogLevelTransition, Log, All);

        constexpr float DefaultHalfExtent{(1.5_m).GetBase()};
    }

    /**
     * @brief 컴포넌트가 없는 레벨 전환 트리거 볼륨을 구성합니다.
     */
    Engine::ALevelTransitionVolume::ALevelTransitionVolume() = default;

    /**
     * @brief 레벨 전환 트리거 볼륨을 정리합니다.
     */
    Engine::ALevelTransitionVolume::~ALevelTransitionVolume() = default;

    /**
     * @brief 겹침 감지가 켜진 기본 상자 컴포넌트를 추가합니다.
     */
    bool Engine::ALevelTransitionVolume::InitializeDefaultComponents() {
        if (!GetComponents().empty()) {
            return false;
        }

        auto Box{CoreUObject::NewObject<Engine::UBoxComponent>()};
        Box->SetName("TriggerBox");
        Box->SetCollisionPreset(PhysicsRuntime::ECollisionPreset::OverlapAll);
        Box->SetGenerateOverlapEvents(true);
        Box->SetBoxExtent(FVector{DefaultHalfExtent, DefaultHalfExtent, DefaultHalfExtent});
        Box->SetShapeColor(FVector4{0.25f, 0.75f, 1.0f, 1.0f});

        return AddComponent(std::move(Box));
    }

    /**
     * @brief 트리거 상자의 겹침 시작 이벤트를 구독합니다.
     */
    void Engine::ALevelTransitionVolume::BeginPlay() {
        Super::BeginPlay();
        mTriggered = false;

        if (Engine::UBoxComponent* Box{GetTriggerBox()}) {
            mOverlapHandle = Box->GetOnComponentBeginOverlap().Add(
                [this](Engine::UPrimitiveComponent* Overlapped, Engine::AActor* OtherActor, Engine::UPrimitiveComponent* OtherComponent) {
                    HandleBeginOverlap(Overlapped, OtherActor, OtherComponent);
                });
        }
    }

    /**
     * @brief 구독한 겹침 시작 이벤트를 해제합니다.
     */
    void Engine::ALevelTransitionVolume::EndPlay() {
        if (Engine::UBoxComponent* Box{GetTriggerBox()}; Box != nullptr && mOverlapHandle != 0) {
            Box->GetOnComponentBeginOverlap().Remove(mOverlapHandle);
        }

        mOverlapHandle = {};
        mTriggered = false;
        Super::EndPlay();
    }

    /**
     * @brief 겹침 영역을 정의하는 기본 상자 컴포넌트를 반환합니다.
     */
    Engine::UBoxComponent* Engine::ALevelTransitionVolume::GetTriggerBox() const {
        return static_cast<Engine::UBoxComponent*>(FindDefaultComponent(Engine::UBoxComponent::StaticClass(), Core::FName{"TriggerBox"}));
    }

    /**
     * @brief 전환할 목적지 씬의 콘텐츠 경로를 반환합니다.
     */
    const Core::FString& Engine::ALevelTransitionVolume::GetTargetScenePath() const {
        return mTargetScenePath;
    }

    /**
     * @brief 전환할 목적지 씬의 콘텐츠 경로를 설정합니다.
     */
    bool Engine::ALevelTransitionVolume::SetTargetScenePath(const Core::FString& Path) {
        mTargetScenePath = Path;

        return true;
    }

    /**
     * @brief 목적지 레벨에서 선택할 APlayerStart 태그를 반환합니다.
     */
    const Core::FString& Engine::ALevelTransitionVolume::GetTargetPlayerStartTag() const {
        return mTargetPlayerStartTag;
    }

    /**
     * @brief 목적지 레벨에서 선택할 APlayerStart 태그를 설정합니다.
     */
    bool Engine::ALevelTransitionVolume::SetTargetPlayerStartTag(const Core::FString& Tag) {
        mTargetPlayerStartTag = Tag;

        return true;
    }

    /**
     * @brief 트리거를 발동할 특정 액터 이름을 반환합니다.
     */
    const Core::FString& Engine::ALevelTransitionVolume::GetTriggerActorName() const {
        return mTriggerActorName;
    }

    /**
     * @brief 트리거를 발동할 특정 액터 이름을 설정합니다.
     */
    bool Engine::ALevelTransitionVolume::SetTriggerActorName(const Core::FString& Name) {
        mTriggerActorName = Name;

        return true;
    }

    /**
     * @brief 트리거 상자와 다른 컴포넌트가 겹치기 시작할 때 목적지 레벨 전환을 예약합니다.
     */
    void Engine::ALevelTransitionVolume::HandleBeginOverlap(Engine::UPrimitiveComponent*, Engine::AActor* OtherActor, Engine::UPrimitiveComponent* OtherComponent) {
        if (mTriggered || OtherActor == nullptr || OtherActor == this || mTargetScenePath.empty()) {
            return;
        }

        if (!mTriggerActorName.empty()) {
            if (OtherActor->GetName() != mTriggerActorName) {
                return;
            }
        } else if (CoreUObject::Cast<Engine::UCapsuleComponent>(OtherComponent) == nullptr) {
            return;
        }

        Engine::UWorld* World{GetWorld()};

        if (World != nullptr && World->OpenScene(mTargetScenePath, mTargetPlayerStartTag)) {
            mTriggered = true;
            MACAW_LOG(LogLevelTransition, Log, "Triggered level transition from '{}' by '{}' to '{}' (PlayerStartTag='{}').",
                GetName(), OtherActor->GetName(), mTargetScenePath, mTargetPlayerStartTag);
        } else {
            MACAW_LOG(LogLevelTransition, Warning, "Cannot request level transition from '{}' to '{}'.", GetName(), mTargetScenePath);
        }
    }

}
