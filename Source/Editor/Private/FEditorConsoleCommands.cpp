/**
 * @file FEditorConsoleCommands.cpp
 * @brief 에디터·렌더링·통계 설정을 콘솔로 조회하고 변경합니다.
 * @ingroup Editor
 */

#include "Editor/FEditorContext.h"
#include "Core/FilePath.h"
#include "Core/Stats.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/AActor.h"
#include "Engine/ALandscape.h"
#include "Editor/FEditorViewport.h"
#include "Engine/EPrimitiveType.h"
#include "Engine/Navigation/FNavAgentLocation.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"
#include "RenderCore/IRendererModule.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>

namespace Editor {

    /**
     * @brief 이 파일에서 사용하는 내부 보조 기능과 상태를 묶습니다.
     */
    namespace {
        /**
         * @brief 문자열을 소문자로 변환해 반환합니다.
         * @param[in] Text 해석·변환·탐색할 원문 문자열입니다.
         * @return 해석·변환한 문자열입니다.
         */
        Core::FString Lowercase(std::string_view Text) {
            Core::FString Lower{Text};
            std::transform(Lower.begin(), Lower.end(), Lower.begin(), [](unsigned char Character) {
                return static_cast<char>(std::tolower(Character));
            });

            return Lower;
        }

        /**
         * @brief 콘솔 인자에서 공백을 정리한 단일 값을 읽고 잘못된 입력을 거부합니다.
         * @param[in] Arguments 호출·파싱에 사용할 인자 목록입니다.
         * @return 유효한 단일 인자이며 잘못된 입력이면 빈 optional입니다.
         */
        std::optional<Core::FString> ReadConsoleValue(std::string_view Arguments) {
            std::istringstream Input{Core::FString{Arguments}};
            Core::FString Value{};
            Core::FString Extra{};

            Input >> Value >> Extra;

            if (!Extra.empty()) {
                return std::nullopt;
            }

            return Lowercase(Value);
        }

        /**
         * @brief 콘솔 호출 정보에서 사용법 안내 문자열을 구성합니다.
         * @param[in] Invocation 명령 이름·사용법·입력·인자입니다.
         * @return 해석·변환한 문자열입니다.
         */
        Core::FString MakeUsage(const Editor::FConsoleInvocation& Invocation) {
            Core::FString Usage{"Usage: "};

            Usage += Invocation.mName;

            if (!Invocation.mUsage.empty()) {
                Usage += ' ';
                Usage += Invocation.mUsage;
            }

            return Usage;
        }
    }

    /**
     * @brief 편집 기능·렌더 설정·통계 명령을 콘솔에 등록합니다.
     */
    void Editor::FEditorContext::RegisterConsoleCommands() {
        mConsoleCommands.Register({"clear", {}, {}, [this](const Editor::FConsoleInvocation&) {
            ClearLogs();
        }});
        mConsoleCommands.Register({"help", {}, {}, [this](const Editor::FConsoleInvocation&) {
            AddLog("Available commands (Up/Down for history, Ctrl+Up/Ctrl+Down to select a suggestion, Tab to complete)");

            for (const Core::FString& Line : mConsoleCommands.GetHelp()) {
                AddLog(Line);
            }
        }});

        const auto SceneCommand{[this](bool (Editor::FEditorContext::*Operation)(const std::filesystem::path&)) {
            return [this, Operation](const Editor::FConsoleInvocation& Invocation) {
                const std::filesystem::path Path{Invocation.mArguments.empty() ? mScenePath : Core::FilePath::FromUtf8(Core::FString{Invocation.mArguments})};

                if (Path.empty()) {
                    AddLog("Specify a scene path.");
                } else {
                    (this->*Operation)(Path);
                }
            };
        }};
        mConsoleCommands.Register({"load", "[Maps/Scene.masset]", {}, SceneCommand(&Editor::FEditorContext::LoadScene)});
        mConsoleCommands.Register({"save", "[Maps/Scene.masset]", {}, SceneCommand(&Editor::FEditorContext::SaveScene)});
        mConsoleCommands.Register({"spawn", "<plane/cube/sphere>", {"plane", "cube", "sphere"}, [this](const Editor::FConsoleInvocation& Invocation) {
            std::istringstream Input{Core::FString{Invocation.mArguments}};
            Core::FString Type{};
            Input >> Type;

            if (Type == "plane" || Type == "cube" || Type == "sphere") {
                SpawnPrimitive(Type == "plane" ? Engine::EPrimitiveType::Plane : Type == "sphere" ? Engine::EPrimitiveType::Sphere : Engine::EPrimitiveType::Cube);
            } else {
                AddLog("Expected plane, cube or sphere.");
            }
        }});
        mConsoleCommands.Register({"navmesh", "[show|hide]", {"show", "hide"}, [this](const Editor::FConsoleInvocation& Invocation) {
            std::istringstream Input{Core::FString{Invocation.mArguments}};
            Core::FString Argument{};
            Core::FString Extra{};
            Input >> Argument >> Extra;

            if (Argument.empty()) {
                BuildNavMesh();
            } else if (Argument == "show" && Extra.empty()) {
                ShowNavMesh();
            } else if (Argument == "hide" && Extra.empty()) {
                mShowNavMesh = false;
                AddLog("navmesh: hidden.");
            } else {
                AddLog(MakeUsage(Invocation));
            }
        }});

        mConsoleCommands.Register({"navpath", "[clear]", {"clear"}, [this](const Editor::FConsoleInvocation& Invocation) {
            std::istringstream Input{Core::FString{Invocation.mArguments}};
            Core::FString Argument{};
            Core::FString Extra{};
            Input >> Argument >> Extra;

            if (Argument.empty()) {
                FindNavPath();
            } else if (Argument == "clear" && Extra.empty()) {
                mNavPath = {};
                AddLog("navpath: cleared.");
            } else {
                AddLog(MakeUsage(Invocation));
            }
        }});

        mConsoleCommands.Register({"cooklandscape", {}, {}, [this](const Editor::FConsoleInvocation& Invocation) {
            if (!Invocation.mArguments.empty()) {
                AddLog(MakeUsage(Invocation));

                return;
            }

            CookLandscapeHeightFields();
        }});

        mConsoleCommands.Register({"Reload Shader", {}, {}, [this](const Editor::FConsoleInvocation& Invocation) {
            if (!Invocation.mArguments.empty()) {
                AddLog(MakeUsage(Invocation));

                return;
            }

            RenderCore::IRendererModule* Renderer{GetRenderer()};

            if (Renderer == nullptr) {
                AddLog("Reload Shader: renderer is unavailable.");

                return;
            }

            AddLog(Renderer->ReloadAllShaders() ? "All loaded shaders reloaded." : "Shader reload failed. See the Console for details.");
        }});

        mConsoleCommands.Register({"Allow Tearing", "[on/off/status]", {"on", "off", "status"}, [this](const Editor::FConsoleInvocation& Invocation) {
            ExecuteAllowTearing(Invocation);
        }});
        mConsoleCommands.Register({"cloth.grid", "[on/off]", {"on", "off"}, [this](const Editor::FConsoleInvocation& Invocation) {
            const Core::FString Value{Invocation.mArguments};
            const bool Enable{Value.empty() ? !mClothGridTest : Value == "on"};

            if (!Value.empty() && Value != "on" && Value != "off") {
                AddLog(MakeUsage(Invocation));

                return;
            }

            SetClothGridTest(Enable);
            AddLog(mClothGridTest != nullptr ? "Cloth grid on. Use stat cloth for timing." : "Cloth grid off.");
        }});
        mConsoleCommands.Register({"cloth.asset", "<section/off>", {"off"}, [this](const Editor::FConsoleInvocation& Invocation) {
            const std::optional<Core::FString> Value{ReadConsoleValue(Invocation.mArguments)};

            if (Value && *Value == "off") {
                ClearClothAssetTest();
                AddLog("Cloth asset view off.");

                return;
            }

            if (!Value || Value->empty()) {
                AddLog(MakeUsage(Invocation));

                return;
            }

            Uint32 SubMeshIndex{};
            const auto [End, Error]{std::from_chars(Value->data(), Value->data() + Value->size(), SubMeshIndex)};

            if (Error != std::errc{} || End != Value->data() + Value->size()) {
                AddLog(MakeUsage(Invocation));

                return;
            }

            SetClothAssetTest(SubMeshIndex);
        }});
        mConsoleCommands.Register({"cloth.physicsasset", "<path/mesh/none>", {"mesh", "none"}, [this](const Editor::FConsoleInvocation& Invocation) {
            const std::optional<Core::FString> Value{ReadConsoleValue(Invocation.mArguments)};

            if (!Value || Value->empty()) {
                AddLog(MakeUsage(Invocation));

                return;
            }

            SetClothPhysicsAssetTest(*Value);
        }});
        mConsoleCommands.Register({"cloth.config", "[name value...]", {}, [this](const Editor::FConsoleInvocation& Invocation) {
            std::istringstream Input{Core::FString{Invocation.mArguments}};
            Core::FString Name{};
            Core::TArray<float> Values{};
            float Value{};

            Input >> Name;

            while (Input >> Value) {
                Values.push_back(Value);
            }

            // 숫자가 아닌 값이 남아 있으면 잘못된 입력입니다.
            if (!Input.eof()) {
                AddLog(MakeUsage(Invocation));

                return;
            }

            SetClothConfigTest(Lowercase(Name), Values);
        }});
        mConsoleCommands.Register({"cloth.save", {}, {}, [this](const Editor::FConsoleInvocation&) {
            SaveClothMesh();
        }});
        mConsoleCommands.Register({"cloth.remove", "<section>", {}, [this](const Editor::FConsoleInvocation& Invocation) {
            const std::optional<Core::FString> Value{ReadConsoleValue(Invocation.mArguments)};
            Uint32 SubMeshIndex{};

            if (!Value || Value->empty() || std::from_chars(Value->data(), Value->data() + Value->size(), SubMeshIndex).ec != std::errc{}) {
                AddLog(MakeUsage(Invocation));

                return;
            }

            RemoveClothTest(SubMeshIndex);
        }});
        mConsoleCommands.Register({"cloth.sim", "<section/off>", {"off"}, [this](const Editor::FConsoleInvocation& Invocation) {
            const std::optional<Core::FString> Value{ReadConsoleValue(Invocation.mArguments)};

            if (Value && *Value == "off") {
                ClearClothSimTest();
                AddLog("Cloth sim off.");

                return;
            }

            if (!Value || Value->empty()) {
                AddLog(MakeUsage(Invocation));

                return;
            }

            Uint32 SubMeshIndex{};
            const auto [End, Error]{std::from_chars(Value->data(), Value->data() + Value->size(), SubMeshIndex)};

            if (Error != std::errc{} || End != Value->data() + Value->size()) {
                AddLog(MakeUsage(Invocation));

                return;
            }

            SetClothSimTest(SubMeshIndex);
        }});
        mConsoleCommands.Register({"cloth.debug", "[on/off]", {"on", "off"}, [this](const Editor::FConsoleInvocation& Invocation) {
            const Core::FString Value{Invocation.mArguments};

            if (!Value.empty() && Value != "on" && Value != "off") {
                AddLog(MakeUsage(Invocation));

                return;
            }

            SetClothDebugDrawEnabled(Value.empty() ? !IsClothDebugDrawEnabled() : Value == "on");
            AddLog(IsClothDebugDrawEnabled() ? "Cloth debug draw on." : "Cloth debug draw off.");
        }});
        mConsoleCommands.Register({"Shadow Atlas", {}, {}, [this](const Editor::FConsoleInvocation& Invocation) {
            if (Invocation.mArguments.empty()) {
                SetShadowAtlasOpen(true);
            } else {
                AddLog(MakeUsage(Invocation));
            }
        }});

        const auto RegisterShadow{[this](Core::FString Name, Core::FString Usage, Core::TArray<Core::FString> Choices, auto Update, Core::FString Alias = {}) {
            Editor::FConsoleCommand Command{std::move(Name), std::move(Usage), std::move(Choices), [this, Update](const Editor::FConsoleInvocation& Invocation) {
                const std::optional<Core::FString> Value{ReadConsoleValue(Invocation.mArguments)};

                if (!Value) {
                    AddLog("Expected at most one value.");

                    return;
                }

                const Core::FString LogName{Lowercase(Invocation.mName)};
                RenderCore::IRendererModule* Renderer{GetRenderer()};

                if (Renderer == nullptr) {
                    AddLog(LogName + ": renderer is unavailable.");

                    return;
                }

                RenderCore::FShadowSettings Settings{Renderer->GetShadowSettings()};
                const std::optional<Core::FString> Current{Update(Settings, *Value)};

                if (!Current) {
                    AddLog(MakeUsage(Invocation));

                    return;
                }

                Renderer->SetShadowSettings(Settings);
                AddLog(LogName + " = " + *Current);
            }};

            if (!Alias.empty()) {
                mConsoleCommands.Register(Command);

                Command.mUsage += " (" + Command.mName + " alias)";
                Command.mName = std::move(Alias);
            }

            mConsoleCommands.Register(std::move(Command));
        }};
        const auto RegisterShadowNumber{[&RegisterShadow](Core::FString Name, Core::FString Usage, Core::TArray<Core::FString> Choices, auto Field, Uint32 Minimum, Uint32 Maximum, Uint32 Step = 1, Core::FString Alias = {}) {
            RegisterShadow(std::move(Name), std::move(Usage), std::move(Choices), [Field, Minimum, Maximum, Step](RenderCore::FShadowSettings& Settings, std::string_view Value) -> std::optional<Core::FString> {
                auto& Current{Settings.*Field};

                if (!Value.empty()) {
                    Uint32 Parsed{};
                    const auto [End, Error]{std::from_chars(Value.data(), Value.data() + Value.size(), Parsed)};

                    if (Error != std::errc{} || End != Value.data() + Value.size() || Parsed < Minimum || Parsed > Maximum || (Parsed - Minimum) % Step != 0) {
                        return std::nullopt;
                    }

                    Current = static_cast<std::remove_reference_t<decltype(Current)>>(Parsed);
                }

                return std::to_string(static_cast<Uint32>(Current));
            }, std::move(Alias));
        }};
        RegisterShadowNumber("r.shadow.CacheWholeSceneShadows", "[0/1]", {"0", "1"}, &RenderCore::FShadowSettings::mCacheWholeSceneShadows, 0, 1, 1, "r.shadow.CWSS");
        RegisterShadowNumber("r.shadow.CSM.Count", "[0-4] (0 uses the light's CascadeCount)", {"0", "1", "2", "3", "4"}, &RenderCore::FShadowSettings::mCascadeOverride, 0, 4);
        RegisterShadowNumber("r.shadow.PCF.Size", "[3/5/7]", {"3", "5", "7"}, &RenderCore::FShadowSettings::mPCFSize, 3, 7, 2);
        RegisterShadowNumber("r.shadow.PCSS.MaxFilter", "[1-64]", {}, &RenderCore::FShadowSettings::mPCSSMaxFilterTexels, 1, 64);
        RegisterShadowNumber("r.shadow.SkipUnseenLights", "[0/1]", {"0", "1"}, &RenderCore::FShadowSettings::mSkipUnseenLights, 0, 1);
        RegisterShadow("r.shadow.Filter", "[hard/pcf/pcss]", {"hard", "pcf", "pcss"}, [](RenderCore::FShadowSettings& Settings, std::string_view Value) -> std::optional<Core::FString> {
            if (Value == "hard" || Value == "0") {
                Settings.mFilter = RenderCore::EShadowFilter::Hard;
            } else if (Value == "pcf" || Value == "1") {
                Settings.mFilter = RenderCore::EShadowFilter::PCF;
            } else if (Value == "pcss" || Value == "2") {
                Settings.mFilter = RenderCore::EShadowFilter::PCSS;
            } else if (!Value.empty()) {
                return std::nullopt;
            }

            return Settings.mFilter == RenderCore::EShadowFilter::Hard ? "hard" : Settings.mFilter == RenderCore::EShadowFilter::PCF ? "pcf" : "pcss";
        });

        const auto RegisterShowFlag{[this](Core::FString Name, bool Engine::FEngineShowFlags::*Field) {
            mConsoleCommands.Register({std::move(Name), "[on/off]", {"on", "off"}, [this, Field](const Editor::FConsoleInvocation& Invocation) {
                const std::optional<Core::FString> State{ReadConsoleValue(Invocation.mArguments)};

                if (!State || (!State->empty() && *State != "on" && *State != "off" && *State != "0" && *State != "1")) {
                    AddLog(MakeUsage(Invocation));
                    return;
                }

                Editor::FEditorViewport* Viewport{GetActiveViewport()};

                if (Viewport == nullptr) {
                    AddLog("Viewport is unavailable.");
                    return;
                }

                Editor::FEditorViewportClient* Client{Viewport->GetClient()};
                Engine::FEngineShowFlags Flags{Client->GetShowFlags()};
                bool& Enabled{Flags.*Field};
                Enabled = State->empty() ? !Enabled : *State == "on" || *State == "1";
                Client->SetShowFlags(Flags);
                AddLog(Lowercase(Invocation.mName) + (Enabled ? ": on" : ": off"));
            }});
        }};
        RegisterShowFlag("ShowFlag.Fog", &Engine::FEngineShowFlags::mFog);
        RegisterShowFlag("ShowFlag.DepthOfField", &Engine::FEngineShowFlags::mDepthOfField);
        RegisterShowFlag("ShowFlag.FXAA", &Engine::FEngineShowFlags::mFXAA);
        RegisterShowFlag("ShowFlag.Shadows", &Engine::FEngineShowFlags::mShadows);
        RegisterShowFlag("ShowFlag.Sky", &Engine::FEngineShowFlags::mSky);

        const auto ExecuteStat{[this](const Editor::FConsoleInvocation& Invocation) {
            Editor::FEditorViewport* Viewport{GetActiveViewport()};

            if (Viewport == nullptr) {
                AddLog("Viewport is unavailable.");

                return;
            }

            Core::FString Output{};

            if (Viewport->GetStatistics()->ExecuteCommand(Core::FString{Invocation.mInput}, Output) && !Output.empty()) {
                AddLog(Output);
            }
        }};
        mConsoleCommands.Register({"stat", "[<group> [on/off]]", {}, ExecuteStat});
        mConsoleCommands.Register({"stat all", "[on/off]", {"on", "off"}, ExecuteStat});
        mConsoleCommands.Register({"stat list", {}, {}, ExecuteStat});
        mConsoleCommands.Register({"stat none", {}, {}, ExecuteStat});
        mConsoleCommands.Register({"stat reset", {}, {}, ExecuteStat});
        const auto ExecuteGraph{[this](const Editor::FConsoleInvocation& Invocation) {
            AddLog(mStatGraphs.ExecuteCommand(Invocation.mArguments));
        }};
        mConsoleCommands.RegisterSource([ExecuteStat, ExecuteGraph]() {
            Core::TArray<Editor::FConsoleCommand> Commands{};
            Core::TArray<Core::FString> GraphArguments{"all", "clear", "off"};

            for (const Core::FString& Group : Core::FStats::Get().GetGroups()) {
                const Core::FString Name{Lowercase(Group)};

                if (Name == "all" || Name == "list" || Name == "none" || Name == "reset" || Name == "shadows") {
                    continue;
                }

                Commands.push_back({"stat " + Group, "[on/off]", {"on", "off"}, ExecuteStat});
                GraphArguments.push_back(Group);

                if (Name == "shadow") {
                    Commands.push_back({"stat shadows", "[on/off] (stat shadow alias)", {"on", "off"}, ExecuteStat});
                }
            }

            Commands.push_back({"stat graph", "[<group> [<stat name>] | all | clear | off]", std::move(GraphArguments), ExecuteGraph});

            return Commands;
        });
    }

    /**
     * @brief 편집 컨텍스트가 소유하는 통계 그래프 창을 반환합니다.
     */
    Editor::FStatGraphs& Editor::FEditorContext::GetStatGraphs() {
        return mStatGraphs;
    }

    /**
     * @brief 콘솔 문자열을 공통 편집 동작으로 전달합니다.
     */
    void Editor::FEditorContext::ExecuteConsoleCommand(const Core::FString& Command) {
        AddLog("> " + Command);

        if (!mConsoleCommands.Execute(Command) && Command.find_first_not_of(" \t\n\r\f\v") != Core::FString::npos) {
            AddLog("Unknown command. Type help for the list.");
        }
    }

    /**
     * @brief 콘솔 명령에서 입력 접두어에 맞는 후보를 조회합니다.
     */
    Core::TArray<Core::FString> Editor::FEditorContext::GetConsoleSuggestions(std::string_view Input) const {
        return mConsoleCommands.GetSuggestions(Input);
    }

    /**
     * @brief 현재 월드의 형상으로 내비메시를 빌드합니다.
     */
    void Editor::FEditorContext::BuildNavMesh() {
        Engine::UWorld* World{GetWorld()};

        if (World == nullptr) {
            AddLog("navmesh: there is no world.");

            return;
        }

        const auto Start{std::chrono::steady_clock::now()};
        std::size_t TriangleCount{};
        Core::FString Error{};

        if (!World->BuildNavMesh(Error, &TriangleCount)) {
            AddLog("navmesh: build failed. " + Error + " (" + std::to_string(TriangleCount) + " triangles)");

            return;
        }

        const auto Elapsed{std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - Start)};

        mNavMeshGeometry = World->GetNavMesh().GetDebugGeometry();
        mNavMeshWorld = mWorld;
        mShowNavMesh = true;
        mNavPath = {};
        MarkSceneDirty();

        AddLog("navmesh:" + std::to_string(TriangleCount) + " triangles -> " + std::to_string(World->GetNavMesh().GetPolygonCount()) + " polygons in " + std::to_string(Elapsed.count()) + " ms.");
    }

    /**
     * @brief 월드가 이미 가진 내비메시를 표시합니다.
     */
    void Editor::FEditorContext::ShowNavMesh() {
        const Engine::UWorld* World{GetWorld()};

        if (World == nullptr || !World->GetNavMesh().IsValid()) {
            AddLog("navmesh: there is no navmesh to show. Run navmesh to build one.");

            return;
        }

        mNavMeshGeometry = World->GetNavMesh().GetDebugGeometry();
        mNavMeshWorld = mWorld;
        mShowNavMesh = true;
        mNavPath = {};

        AddLog("navmesh: showing " + std::to_string(World->GetNavMesh().GetPolygonCount()) + " polygons without rebuilding.");
    }

    /**
     * @brief 선택한 두 액터 사이의 경로를 찾습니다.
     */
    void Editor::FEditorContext::FindNavPath() {
        // 실패한 요청 뒤에 이전 경로가 남아 새 결과처럼 보이지 않게 먼저 지웁니다.
        mNavPath = {};

        Engine::UWorld* World{GetWorld()};

        // FindPath는 내비메시가 없으면 스스로 빌드하므로, 화면 표시와 어긋나지 않게 먼저 확인합니다.
        if (World == nullptr || !World->GetNavMesh().IsValid() || !(mNavMeshWorld == mWorld)) {
            AddLog("navpath: run navmesh or navmesh show first.");

            return;
        }

        const Core::TArray<CoreUObject::TObjectRef<Engine::AActor>> Selected{GetSelectedActors()};
        const Engine::AActor* StartActor{Selected.size() == 2 ? CoreUObject::Cast<Engine::AActor>(ResolveObject(Selected[0])) : nullptr};
        const Engine::AActor* EndActor{Selected.size() == 2 ? CoreUObject::Cast<Engine::AActor>(ResolveObject(Selected[1])) : nullptr};

        if (StartActor == nullptr || EndActor == nullptr) {
            AddLog("navpath: select two actors (start first, then destination).");

            return;
        }

        const FVector Start{Engine::FNavAgentLocation::FindFootLocation(*StartActor)};
        const FVector End{Engine::FNavAgentLocation::FindFootLocation(*EndActor)};
        const auto Describe{[](const FVector& Position) {
            std::ostringstream Text{};
            Text << std::fixed << std::setprecision(2) << '(' << Position.x << ", " << Position.y << ", " << Position.z << ')';

            return Text.str();
        }};

        mNavPath = World->FindPath(Start, End);

        if (mNavPath.mStatus == Engine::ENavPathStatus::StartOffMesh) {
            AddLog("navpath: no navmesh near the start foot " + Describe(Start) + ".");
        } else if (mNavPath.mStatus == Engine::ENavPathStatus::EndOffMesh) {
            AddLog("navpath: no navmesh near the destination foot " + Describe(End) + ".");
        } else if (mNavPath.mStatus == Engine::ENavPathStatus::Complete || mNavPath.mStatus == Engine::ENavPathStatus::Partial) {
            float Length{};

            for (Index_t Index{}; Index + 1 < mNavPath.mPoints.size(); ++Index) {
                Length += (mNavPath.mPoints[Index + 1] - mNavPath.mPoints[Index]).Length();
            }

            std::ostringstream Text{};
            Text << std::fixed << std::setprecision(2) << (mNavPath.mStatus == Engine::ENavPathStatus::Complete ? "navpath: " : mNavPath.mSearchLimitReached ? "navpath: search limit reached, partial path " : "navpath: destination unreachable, partial path ") << Length << " m, " << mNavPath.mPoints.size() << " points. " << Describe(Start) << " -> " << Describe(End);
            AddLog(Text.str());
        } else {
            AddLog("navpath: path query failed.");
        }
    }

    /**
     * @brief 현재 월드의 모든 지형을 PhysX 하이트필드 바이너리 에셋으로 오프라인 쿠킹해 저장하고 연결합니다.
     */
    void Editor::FEditorContext::CookLandscapeHeightFields() {
        Engine::UWorld* World{GetWorld()};
        Engine::ULevel* Level{World != nullptr ? World->GetPersistentLevel() : nullptr};

        if (Level == nullptr) {
            AddLog("cooklandscape: there is no world.");

            return;
        }

        if (!CanModifyScene()) {
            AddLog("cooklandscape: stop PIE before cooking landscape height fields.");

            return;
        }

        Core::TArray<Engine::ALandscape*> Landscapes{};

        for (const auto& Actor : Level->GetActors()) {
            if (Actor == nullptr || Actor->IsPendingDestroy()) {
                continue;
            }

            if (Engine::ALandscape* Landscape{CoreUObject::Cast<Engine::ALandscape>(Actor.get())}) {
                Landscapes.push_back(Landscape);
            }
        }

        if (Landscapes.empty()) {
            AddLog("cooklandscape: there is no landscape in the level.");

            return;
        }

        std::size_t CookedCount{};

        for (Engine::ALandscape* Landscape : Landscapes) {
            Core::FString TargetPath{Landscape->GetCookedHeightFieldPath()};

            if (TargetPath.empty()) {
                Core::FString SafeName{};
                const Core::FString& ActorName{Landscape->GetName()};
                SafeName.reserve(ActorName.size());

                for (unsigned char Character : ActorName) {
                    if (std::isalnum(Character) || Character == '_' || Character == '-') {
                        SafeName.push_back(static_cast<char>(Character));
                    } else {
                        SafeName.push_back('_');
                    }
                }

                if (SafeName.empty()) {
                    SafeName = "Landscape";
                }

                TargetPath = "Heightmaps/" + SafeName + "_HeightField.masset";
            }

            const auto Start{std::chrono::steady_clock::now()};
            Core::FString Error{};
            std::size_t CookedBytes{};

            if (!Landscape->CookHeightFieldAsset(TargetPath, Error, &CookedBytes)) {
                AddLog("cooklandscape: " + Landscape->GetName() + " failed. " + Error);
                continue;
            }

            const auto Elapsed{std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - Start)};
            ++CookedCount;

            AddLog("cooklandscape: " + Landscape->GetName() + " -> " + Landscape->GetCookedHeightFieldPath() + " (" + std::to_string(Landscape->GetLandscapeComponents().size()) + " components, " + std::to_string(CookedBytes) + " B in " + std::to_string(Elapsed.count()) + " ms).");
        }

        if (CookedCount > 0) {
            MarkSceneDirty();
        }
    }

    /**
     * @brief 콘솔 인자로 화면 찢김 허용 설정을 조회하거나 변경합니다.
     */
    void Editor::FEditorContext::ExecuteAllowTearing(const Editor::FConsoleInvocation& Invocation) {
        const std::optional<Core::FString> State{ReadConsoleValue(Invocation.mArguments)};

        if (!State || (!State->empty() && *State != "on" && *State != "off" && *State != "status")) {
            AddLog(MakeUsage(Invocation));

            return;
        }

        RenderCore::IRendererModule* Renderer{GetRenderer()};

        if (Renderer == nullptr) {
            AddLog("Allow Tearing: renderer is unavailable.");

            return;
        }

        if (*State == "status") {
            AddLog(Renderer->IsTearingSupported() ? Renderer->IsTearingAllowed() ? "Allow Tearing: on (VSync off in windowed mode)." : "Allow Tearing: off (VSync on)." : "Allow Tearing: unsupported (VSync on).");

            return;
        }

        if (!Renderer->SetAllowTearing(*State != "off")) {
            AddLog("Allow Tearing: unsupported or renderer is not initialized.");

            return;
        }

        AddLog(Renderer->IsTearingAllowed() ? "Allow Tearing: on (VSync off in windowed mode)." : "Allow Tearing: off (VSync on).");
    }

}
