/**
 * @file ALevelTransitionVolume.h
 * @brief 캐릭터가 상자 영역에 겹치면 지정한 목적지 레벨로 전환을 예약하는 트리거 볼륨 액터입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/AActor.h"
#include "ALevelTransitionVolume.generated.h"

namespace Engine {

    class UBoxComponent;
    class UPrimitiveComponent;

    /**
     * @brief 상자 영역에 대상 액터가 겹치면 목적지 씬으로 레벨 전환을 요청하는 트리거 볼륨입니다.
     * @details 언리얼의 Trigger Volume + Open Level 조합에 대응합니다.
     *          에디터 Details 패널에서 TargetScene(씬 에셋)과 TargetPlayerStartTag(목적지 APlayerStart 태그)를 지정할 수 있습니다.
     * @ingroup Engine
     */
    UCLASS()
    class ALevelTransitionVolume : public Engine::AActor {
        GENERATED_BODY()

    public:
        /**
         * @brief 컴포넌트가 없는 레벨 전환 트리거 볼륨을 구성합니다.
         */
        ALevelTransitionVolume();

        /**
         * @brief 레벨 전환 트리거 볼륨을 정리합니다.
         */
        ~ALevelTransitionVolume() override;

    public:
        /**
         * @brief 겹침 감지가 켜진 기본 상자 컴포넌트를 추가합니다.
         * @return 컴포넌트가 없던 액터에 추가하면 true입니다.
         */
        bool InitializeDefaultComponents() override;

        /**
         * @brief 트리거 상자의 겹침 시작 이벤트를 구독합니다.
         */
        void BeginPlay() override;

        /**
         * @brief 구독한 겹침 시작 이벤트를 해제합니다.
         */
        void EndPlay() override;

        /**
         * @brief 겹침 영역을 정의하는 기본 상자 컴포넌트를 반환합니다.
         * @return 액터가 소유한 컴포넌트의 비소유 주소이며, 없으면 nullptr입니다.
         */
        Engine::UBoxComponent* GetTriggerBox() const;

        /**
         * @brief 전환할 목적지 씬의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며, 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetTargetScenePath() const;

        /**
         * @brief 전환할 목적지 씬의 콘텐츠 경로를 설정합니다.
         * @param[in] Path 콘텐츠 폴더 기준의 씬(.masset) 경로입니다.
         * @return 항상 true입니다.
         */
        bool SetTargetScenePath(const Core::FString& Path);

        /**
         * @brief 목적지 레벨에서 선택할 APlayerStart 태그를 반환합니다.
         * @return UTF-8 태그 문자열이며, 비어 있으면 목적지 레벨의 기본 시작 지점을 사용합니다.
         */
        const Core::FString& GetTargetPlayerStartTag() const;

        /**
         * @brief 목적지 레벨에서 선택할 APlayerStart 태그를 설정합니다.
         * @param[in] Tag 목적지 APlayerStart 태그입니다.
         * @return 항상 true입니다.
         */
        bool SetTargetPlayerStartTag(const Core::FString& Tag);

        /**
         * @brief 트리거를 발동할 특정 액터 이름을 반환합니다.
         * @return 비어 있으면 캡슐 컴포넌트를 가진 액터에 반응합니다.
         */
        const Core::FString& GetTriggerActorName() const;

        /**
         * @brief 트리거를 발동할 특정 액터 이름을 설정합니다.
         * @param[in] Name 반응할 액터 이름이며, 비우면 캡슐 컴포넌트를 가진 액터에 반응합니다.
         * @return 항상 true입니다.
         */
        bool SetTriggerActorName(const Core::FString& Name);

    protected:
        /**
         * @brief 트리거 상자와 다른 컴포넌트가 겹치기 시작할 때 목적지 레벨 전환을 예약합니다.
         */
        virtual void HandleBeginOverlap(Engine::UPrimitiveComponent* OverlappedComponent, Engine::AActor* OtherActor, Engine::UPrimitiveComponent* OtherComponent);

    private:
        /**
         * @brief 전환할 목적지 씬(.masset)의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "LevelTransition", Name = "TargetScene", Meta = (AssetType = "Scene", EmptyLabel = "None"), Getter = GetTargetScenePath, Setter = SetTargetScenePath)
        Core::FString mTargetScenePath{};

        /**
         * @brief 목적지 레벨에서 플레이어가 배치될 APlayerStart 태그입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "LevelTransition", Getter = GetTargetPlayerStartTag, Setter = SetTargetPlayerStartTag)
        Core::FString mTargetPlayerStartTag{};

        /**
         * @brief 지정하면 해당 이름의 액터만 트리거를 발동하고, 비어 있으면 캡슐 컴포넌트를 가진 액터가 발동합니다.
         */
        UPROPERTY(Edit, Serialize, Category = "LevelTransition", Getter = GetTriggerActorName, Setter = SetTriggerActorName)
        Core::FString mTriggerActorName{};

        /**
         * @brief TriggerBox의 OnComponentBeginOverlap 구독 핸들입니다.
         */
        CoreUObject::FDelegateHandle mOverlapHandle{};

        /**
         * @brief 같은 실행에서 중복 전환 요청을 막는 상태입니다.
         */
        bool mTriggered{};
    };

}
