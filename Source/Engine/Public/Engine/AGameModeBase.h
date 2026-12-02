/**
 * @file AGameModeBase.h
 * @brief 월드의 플레이어 시작 지점 탐색과 배치를 담당하는 게임 모드 액터입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/AActor.h"
#include "AGameModeBase.generated.h"

namespace Engine {

    class APlayerStart;

    /**
     * @brief 월드의 플레이어 시작 지점 탐색과 플레이어 배치를 담당하는 게임 모드 액터입니다.
     * @details 언리얼 AGameModeBase의 FindPlayerStart·RestartPlayer 책임에 대응합니다.
     *          레벨에 직접 배치하면 그 인스턴스를 사용하고, 배치하지 않으면 UWorld::BeginPlay가 기본 인스턴스를 생성합니다.
     * @ingroup Engine
     */
    UCLASS()
    class AGameModeBase : public Engine::AActor {
        GENERATED_BODY()

    public:
        /**
         * @brief 기본 게임 모드 액터를 구성합니다.
         */
        AGameModeBase();

        /**
         * @brief 게임 모드 액터를 정리합니다.
         */
        ~AGameModeBase() override;

    public:
        /**
         * @brief 태그와 일치하는 플레이어 시작 지점을 찾습니다. 일치하는 지점이 없으면 첫 번째 시작 지점을 반환합니다.
         * @param[in] IncomingTag 우선 비교할 태그이며, 비어 있으면 월드의 전환 태그와 기본 태그 순으로 사용합니다.
         * @return 찾은 APlayerStart의 비소유 주소이며, 레벨에 시작 지점이 없으면 nullptr입니다.
         */
        virtual Engine::APlayerStart* FindPlayerStart(const Core::FString& IncomingTag = {}) const;

        /**
         * @brief 지정한 플레이어 액터를 선택한 APlayerStart의 위치와 회전으로 배치합니다.
         * @param[in,out] Player 시작 지점으로 옮길 플레이어 액터입니다.
         * @param[in] IncomingTag 시작 지점 선택에 사용할 태그이며, 비어 있으면 월드의 전환 태그와 기본 태그 순으로 사용합니다.
         * @return 유효한 시작 지점을 찾아 플레이어를 배치했으면 true입니다.
         */
        virtual bool RestartPlayer(Engine::AActor* Player, const Core::FString& IncomingTag = {});

        /**
         * @brief 레벨 전환 태그가 비어 있을 때 사용할 기본 PlayerStart 태그를 반환합니다.
         * @return 기본 태그 문자열이며, 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetDefaultPlayerStartTag() const;

        /**
         * @brief 레벨 전환 태그가 비어 있을 때 사용할 기본 PlayerStart 태그를 설정합니다.
         * @param[in] Tag 기본 시작 지점 태그입니다.
         * @return 항상 true입니다.
         */
        bool SetDefaultPlayerStartTag(const Core::FString& Tag);

    private:
        /**
         * @brief 레벨 전환 태그가 지정되지 않았을 때 우선 선택할 APlayerStart 태그입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "GameMode", Getter = GetDefaultPlayerStartTag, Setter = SetDefaultPlayerStartTag)
        Core::FString mDefaultPlayerStartTag{};
    };

}
