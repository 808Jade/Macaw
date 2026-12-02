/**
 * @file AGameModeBase.cpp
 * @brief 월드의 플레이어 시작 지점 탐색과 배치를 담당하는 게임 모드 액터의 구현입니다.
 * @ingroup Engine
 */

#include "Engine/AGameModeBase.h"
#include "Core/Log/Log.h"
#include "Core/Math/FTransform.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/APlayerStart.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"

namespace Engine {

    namespace {
        DEFINE_LOG_CATEGORY_STATIC(LogGameMode, Log, All);
    }

    /**
     * @brief 기본 게임 모드 액터를 구성합니다.
     */
    Engine::AGameModeBase::AGameModeBase() = default;

    /**
     * @brief 게임 모드 액터를 정리합니다.
     */
    Engine::AGameModeBase::~AGameModeBase() = default;

    /**
     * @brief 태그와 일치하는 플레이어 시작 지점을 찾습니다.
     */
    Engine::APlayerStart* Engine::AGameModeBase::FindPlayerStart(const Core::FString& IncomingTag) const {
        const Engine::UWorld* World{GetWorld()};
        const Engine::ULevel* Level{World != nullptr ? World->GetPersistentLevel() : nullptr};

        if (Level == nullptr) {
            return nullptr;
        }

        const Core::FString& EffectiveTag{
            !IncomingTag.empty() ? IncomingTag : (!World->GetSpawnPlayerStartTag().empty() ? World->GetSpawnPlayerStartTag() : mDefaultPlayerStartTag)
        };

        Engine::APlayerStart* Fallback{};

        for (const auto& Actor : Level->GetActors()) {
            auto* Start{CoreUObject::Cast<Engine::APlayerStart>(Actor.get())};

            if (Start == nullptr || Start->IsPendingDestroy()) {
                continue;
            }

            if (Fallback == nullptr) {
                Fallback = Start;
            }

            if (!EffectiveTag.empty() && Start->GetPlayerStartTag() == EffectiveTag) {
                return Start;
            }
        }

        if (!EffectiveTag.empty() && Fallback != nullptr) {
            MACAW_LOG(LogGameMode, Warning, "PlayerStart with tag '{}' was not found; falling back to '{}'.", EffectiveTag, Fallback->GetName());
        }

        return Fallback;
    }

    /**
     * @brief 지정한 플레이어 액터를 선택한 APlayerStart의 위치와 회전으로 배치합니다.
     */
    bool Engine::AGameModeBase::RestartPlayer(Engine::AActor* Player, const Core::FString& IncomingTag) {
        if (Player == nullptr || Player->IsPendingDestroy()) {
            return false;
        }

        Engine::APlayerStart* Start{FindPlayerStart(IncomingTag)};

        if (Start == nullptr) {
            return false;
        }

        FTransform SpawnTransform{Start->GetActorTransform()};
        SpawnTransform.mScale = Player->GetActorTransform().mScale;

        if (!Player->SetActorTransform(SpawnTransform)) {
            return false;
        }

        MACAW_LOG(LogGameMode, Log, "Placed player '{}' at PlayerStart '{}' (tag='{}', location=({:.2f}, {:.2f}, {:.2f})).",
            Player->GetName(), Start->GetName(), Start->GetPlayerStartTag(), SpawnTransform.mLocation.x, SpawnTransform.mLocation.y, SpawnTransform.mLocation.z);

        return true;
    }

    /**
     * @brief 기본 PlayerStart 태그를 반환합니다.
     */
    const Core::FString& Engine::AGameModeBase::GetDefaultPlayerStartTag() const {
        return mDefaultPlayerStartTag;
    }

    /**
     * @brief 기본 PlayerStart 태그를 설정합니다.
     */
    bool Engine::AGameModeBase::SetDefaultPlayerStartTag(const Core::FString& Tag) {
        mDefaultPlayerStartTag = Tag;

        return true;
    }

}
