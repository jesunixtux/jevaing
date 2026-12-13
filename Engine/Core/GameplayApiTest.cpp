#include "GameplayApiTest.h"

#include <Jevaing/Jevaing.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

#include "InputState.h"
#include "RuntimeState.h"

namespace
{
    using namespace Jevaing;

    struct ProbeCounters
    {
        int Awake = 0;
        int Enable = 0;
        int Start = 0;
        int Update = 0;
        int Fixed = 0;
        int Late = 0;
        int Disable = 0;
        int Destroy = 0;
        int Invoked = 0;
        int Repeats = 0;
        int TriggerEnter = 0;
        int Clicks = 0;
        int AxisSamples = 0;
        int AxisMisses = 0;
    };

    ProbeCounters Counters;

    class LifecycleProbe final : public Behaviour
    {
    public:
        float Speed = 2.0f;
        void Awake() override { ++Counters.Awake; }
        void OnEnable() override { ++Counters.Enable; }
        void Start() override
        {
            ++Counters.Start;
            Invoke([] { ++Counters.Invoked; }, 0.05f);
        }
        void Update(float deltaTime) override
        {
            ++Counters.Update;
            gameObject.Translate({ Speed * deltaTime, 0.0f, 0.0f });
        }
        void FixedUpdate(float) override { ++Counters.Fixed; }
        void LateUpdate(float) override { ++Counters.Late; }
        void OnDisable() override { ++Counters.Disable; }
        void OnDestroy() override { ++Counters.Destroy; }
    };

    class RepeatProbe final : public Behaviour
    {
    public:
        void Start() override { InvokeRepeating([] { ++Counters.Repeats; }, 0.0f, 0.1f); }
    };

    class TriggerProbe final : public Behaviour
    {
    public:
        void OnTriggerEnter2D(const GameObject& other) override
        {
            if (other.CompareTag("Coin")) ++Counters.TriggerEnter;
        }
    };

    class AxisProbe final : public Behaviour
    {
    public:
        void FixedUpdate(float) override
        {
            ++Counters.AxisSamples;
            if (Input::GetAxisRaw("Horizontal") != -1.0f) ++Counters.AxisMisses;
        }
    };

    // Exercises JEVAING_FIELD: default values must survive when no override
    // is saved, and saved overrides must be applied before Awake runs.
    class FieldProbe final : public Behaviour
    {
    public:
        float Speed = 5.0f;
        int Lives = 3;
        bool Flying = false;
        float SpeedAtAwake = 0.0f;
        void Awake() override { SpeedAtAwake = Speed; }
    };

    JEVAING_BEHAVIOUR_AT(AxisProbe, "Tests/AxisProbe.cpp")
    JEVAING_BEHAVIOUR_AT(LifecycleProbe, "Tests/LifecycleProbe.cpp")
    JEVAING_BEHAVIOUR_AT(RepeatProbe, "Tests/RepeatProbe.cpp")
    JEVAING_BEHAVIOUR_AT(TriggerProbe, "Tests/TriggerProbe.cpp")
    JEVAING_BEHAVIOUR_AT(FieldProbe, "Tests/FieldProbe.cpp")
    JEVAING_FIELD_AT(FieldProbe, Speed, "Tests/FieldProbe.cpp")
    JEVAING_FIELD_AT(FieldProbe, Lives, "Tests/FieldProbe.cpp")
    JEVAING_FIELD_AT(FieldProbe, Flying, "Tests/FieldProbe.cpp")

    bool Near(float a, float b, float tolerance = 0.001f)
    {
        return std::fabs(a - b) <= tolerance;
    }

    std::filesystem::path TempFile(const std::string& name)
    {
        return std::filesystem::temp_directory_path() / ("jevaing-gameplay-" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" + name);
    }

    void WriteU16(std::ofstream& out, std::uint16_t value)
    {
        out.put(static_cast<char>(value & 0xff));
        out.put(static_cast<char>((value >> 8) & 0xff));
    }

    void WriteU32(std::ofstream& out, std::uint32_t value)
    {
        for (int i = 0; i < 4; ++i) out.put(static_cast<char>((value >> (8 * i)) & 0xff));
    }

    void WriteWav16(const std::filesystem::path& path, int sampleRate, int channels, int frames)
    {
        std::ofstream out(path, std::ios::binary);
        const std::uint32_t dataSize = static_cast<std::uint32_t>(frames * channels * 2);
        out.write("RIFF", 4);
        WriteU32(out, 36 + dataSize);
        out.write("WAVEfmt ", 8);
        WriteU32(out, 16);
        WriteU16(out, 1);
        WriteU16(out, static_cast<std::uint16_t>(channels));
        WriteU32(out, static_cast<std::uint32_t>(sampleRate));
        WriteU32(out, static_cast<std::uint32_t>(sampleRate * channels * 2));
        WriteU16(out, static_cast<std::uint16_t>(channels * 2));
        WriteU16(out, 16);
        out.write("data", 4);
        WriteU32(out, dataSize);
        for (int i = 0; i < frames * channels; ++i)
            WriteU16(out, static_cast<std::uint16_t>(static_cast<std::int16_t>((i % 2) ? 16000 : -16000)));
    }
}

namespace Jevaing::Internal
{
    bool GameplayApiTest(std::string& error)
    {
        auto fail = [&](const std::string& message) { error = message; return false; };
        Counters = {};
        namespace fs = std::filesystem;

        // --- Behaviour lifecycle --------------------------------------------
        Scene scene("gameplay");
        const EntityId playerId = scene.CreateEntity("Player");
        scene.FindEntity(playerId)->Scripts.push_back("Tests/LifecycleProbe.cpp");
        scene.FindEntity(playerId)->Tag = "Player";
        const EntityId childId = scene.CreateEntity("Hat");
        scene.SetParent(childId, playerId);

        GameObject player(&scene, playerId);
        if (!player.GetBehaviour<LifecycleProbe>() || Counters.Awake != 1 || Counters.Enable != 1)
            return fail("GetBehaviour did not create the attached behaviour with Awake/OnEnable.");
        scene.Update(0.1);
        if (Counters.Start != 1 || Counters.Update != 1 || Counters.Late != 1 || Counters.Fixed < 5)
            return fail("Start/Update/LateUpdate/FixedUpdate were not called as expected.");
        if (!Near(player.GetPosition().X, 0.2f))
            return fail("Behaviour Update did not move its GameObject.");
        if (!Near(GameObject(&scene, childId).GetPosition().X, 0.2f))
            return fail("Child world position did not follow its parent.");

        scene.Update(0.1);
        if (Counters.Invoked != 1) return fail("Invoke did not run after its delay.");

        player.SetActive(false);
        if (Counters.Disable != 1) return fail("SetActive(false) did not call OnDisable.");
        const int updatesBefore = Counters.Update;
        scene.Update(0.1);
        if (Counters.Update != updatesBefore) return fail("Inactive objects still received Update.");
        player.SetActive(true);
        if (Counters.Enable != 2) return fail("SetActive(true) did not call OnEnable.");

        // --- Instantiate / Destroy ------------------------------------------
        const EntityId cloneId = scene.Instantiate(playerId);
        GameObject clone(&scene, cloneId);
        if (!clone || clone.GetName() != "Player (Clone)" || Counters.Awake != 2 ||
            clone.GetChildren().size() != 1 || !clone.GetBehaviour<LifecycleProbe>())
            return fail("Instantiate did not copy the hierarchy and Awake its behaviour.");
        clone.GetBehaviour<LifecycleProbe>()->Speed = 0.0f;
        const std::size_t countWithClone = scene.GetEntities().size();
        clone.Destroy();
        if (clone.IsValid()) return fail("A destroyed GameObject still reports valid this frame.");
        scene.Update(0.016);
        if (scene.GetEntities().size() != countWithClone - 2 || Counters.Destroy != 1)
            return fail("Destroy did not remove the clone and its child at the end of the frame.");

        const EntityId delayed = scene.CreateEntity("Delayed");
        scene.Destroy(delayed, 0.2f);
        scene.Update(0.1);
        if (!scene.FindEntity(delayed)) return fail("Destroy with delay removed the object too early.");
        scene.Update(0.15);
        scene.Update(0.01);
        if (scene.FindEntity(delayed)) return fail("Destroy with delay never removed the object.");

        // --- Tags, prefabs ----------------------------------------------------
        if (scene.FindEntitiesWithTag("Player").size() != 1)
            return fail("FindEntitiesWithTag returned the wrong count.");
        const fs::path prefabFile = TempFile("player.prefab");
        if (!scene.SavePrefab(playerId, prefabFile.string(), error)) return false;
        const EntityId fromPrefab = scene.InstantiatePrefab(prefabFile.string(), &error);
        std::error_code ignored;
        fs::remove(prefabFile, ignored);
        fs::remove(prefabFile.string() + ".bak", ignored);
        if (fromPrefab == InvalidEntityId) return false;
        if (scene.FindEntitiesWithTag("Player").size() != 2 ||
            GameObject(&scene, fromPrefab).GetChildren().size() != 1 || Counters.Awake != 3)
            return fail("InstantiatePrefab did not restore tag, children and behaviours.");

        // --- Repeating timers -------------------------------------------------
        Scene timers("timers");
        timers.FindEntity(timers.CreateEntity("Clock"))->Scripts.push_back("Tests/RepeatProbe.cpp");
        for (int frame = 0; frame < 10; ++frame) timers.Update(0.05);
        if (Counters.Repeats < 4 || Counters.Repeats > 6)
            return fail("InvokeRepeating ran " + std::to_string(Counters.Repeats) + " times, expected ~5.");

        // --- 2D trigger callbacks ---------------------------------------------
        {
            Scene physics("physics");
            if (physics.Physics2D().IsAvailable())
            {
                SceneEntity* coin = physics.FindEntity(physics.CreateEntity("Coin"));
                coin->Tag = "Coin";
                coin->Transform.LocalTransform.Position = { 0.0f, 1.0f, 0.0f };
                coin->BoxCollider2D = BoxCollider2DComponent{};
                coin->BoxCollider2D->Size = { 3.0f, 1.0f };
                coin->BoxCollider2D->IsTrigger = true;
                SceneEntity* ball = physics.FindEntity(physics.CreateEntity("Ball"));
                ball->Transform.LocalTransform.Position = { 0.0f, 3.0f, 0.0f };
                ball->RigidBody2D = RigidBody2DComponent{};
                ball->BoxCollider2D = BoxCollider2DComponent{};
                ball->Scripts.push_back("Tests/TriggerProbe.cpp");
                for (int step = 0; step < 120; ++step) physics.Update(1.0 / 60.0);
                if (Counters.TriggerEnter < 1) return fail("OnTriggerEnter2D was not called.");
            }
        }

        // --- Script properties (JEVAING_FIELD) --------------------------------
        {
            // No override saved: constructor defaults must be used untouched.
            Scene defaults("field-defaults");
            SceneEntity* plain = defaults.FindEntity(defaults.CreateEntity("Plain"));
            plain->Scripts.push_back("Tests/FieldProbe.cpp");
            GameObject plainObject(&defaults, plain->Id);
            FieldProbe* plainProbe = plainObject.GetBehaviour<FieldProbe>();
            if (!plainProbe || !Near(plainProbe->Speed, 5.0f) || plainProbe->Lives != 3 || plainProbe->Flying)
                return fail("A script with no saved field overrides did not keep its C++ defaults.");

            // Overrides saved on the entity must apply before Awake runs, and
            // a field with no saved override must keep its C++ default.
            Scene overridden("field-overrides");
            SceneEntity* tuned = overridden.FindEntity(overridden.CreateEntity("Tuned"));
            tuned->Scripts.push_back("Tests/FieldProbe.cpp");
            tuned->ScriptFieldValues.push_back({ "Tests/FieldProbe.cpp", "Speed", "9.5" });
            tuned->ScriptFieldValues.push_back({ "Tests/FieldProbe.cpp", "Flying", "true" });
            GameObject tunedObject(&overridden, tuned->Id);
            FieldProbe* tunedProbe = tunedObject.GetBehaviour<FieldProbe>();
            if (!tunedProbe || !Near(tunedProbe->Speed, 9.5f) || !Near(tunedProbe->SpeedAtAwake, 9.5f) ||
                tunedProbe->Lives != 3 || !tunedProbe->Flying)
                return fail("Saved script field overrides were not applied before Awake, or a field "
                    "without an override lost its default.");

            // Overrides round-trip through the .scene file text format.
            const fs::path fieldSceneFile = TempFile("fields.scene");
            if (!overridden.Save(fieldSceneFile.string(), error)) return false;
            Scene reloadedFields;
            const bool fieldsRead = reloadedFields.Load(fieldSceneFile.string(), "", error);
            fs::remove(fieldSceneFile, ignored);
            fs::remove(fieldSceneFile.string() + ".bak", ignored);
            if (!fieldsRead) return false;
            const SceneEntity& reloadedEntity = reloadedFields.GetEntities().front();
            if (reloadedEntity.ScriptFieldValues.size() != 2)
                return fail("Script field overrides did not survive a save/load round-trip.");
            GameObject reloadedObject(&reloadedFields, reloadedEntity.Id);
            FieldProbe* reloadedProbe = reloadedObject.GetBehaviour<FieldProbe>();
            if (!reloadedProbe || !Near(reloadedProbe->Speed, 9.5f) || !reloadedProbe->Flying)
                return fail("Reloaded script field overrides were not re-applied to a fresh Behaviour instance.");
        }

        // --- Serialization of the new fields ----------------------------------
        {
            Scene saved("serialization");
            SceneEntity* entity = saved.FindEntity(saved.CreateEntity("Everything"));
            entity->Active = false;
            entity->Tag = "Enemy";
            entity->Layer = 5;
            entity->Camera2D = Camera2DComponent{};
            entity->Camera2D->OrthographicSize = 7.5f;
            entity->Camera2D->ClearBackground = false;
            entity->Light = LightComponent{};
            entity->Light->Intensity = 2.5f;
            entity->AudioSource = AudioSourceComponent{};
            entity->AudioSource->ClipPath = "Audio/jump.wav";
            entity->AudioSource->Loop = true;
            entity->AudioSource->PlayOnAwake = false;
            entity->AudioSource->Volume = 0.25f;
            entity->SpriteAnimator = SpriteAnimatorComponent{};
            entity->SpriteAnimator->FramePaths = { "a.png", "b.png" };
            entity->SpriteAnimator->FramesPerSecond = 12.0f;
            entity->SpriteAnimator->Loop = false;
            const fs::path sceneFile = TempFile("roundtrip.scene");
            if (!saved.Save(sceneFile.string(), error)) return false;
            // Animation frames are not on disk, so read the raw fields without assets.
            std::ifstream text(sceneFile);
            const std::string content((std::istreambuf_iterator<char>(text)), std::istreambuf_iterator<char>());
            text.close();
            fs::remove(sceneFile, ignored);
            fs::remove(sceneFile.string() + ".bak", ignored);
            for (const char* expected : { "active=0", "tag=Enemy", "layer=5", "camera2d.size=7.5",
                "light.intensity=2.5", "audio.clip=Audio/jump.wav", "audio.loop=1",
                "animator.frames=a.png;b.png", "animator.fps=12", "animator.loop=0" })
                if (content.find(expected) == std::string::npos)
                    return fail(std::string("Scene file is missing '") + expected + "'.");

            entity = saved.FindEntity(saved.GetEntities().front().Id);
            entity->SpriteAnimator.reset();
            const fs::path reloadFile = TempFile("reload.scene");
            if (!saved.Save(reloadFile.string(), error)) return false;
            Scene loaded;
            const bool read = loaded.Load(reloadFile.string(), "", error);
            fs::remove(reloadFile, ignored);
            fs::remove(reloadFile.string() + ".bak", ignored);
            if (!read) return false;
            const SceneEntity& back = loaded.GetEntities().front();
            if (back.Active || back.Tag != "Enemy" || back.Layer != 5 || !back.Camera2D ||
                !Near(back.Camera2D->OrthographicSize, 7.5f) || back.Camera2D->ClearBackground ||
                !back.Light || !Near(back.Light->Intensity, 2.5f) || !back.AudioSource ||
                back.AudioSource->ClipPath != "Audio/jump.wav" || !back.AudioSource->Loop ||
                back.AudioSource->PlayOnAwake || !Near(back.AudioSource->Volume, 0.25f))
                return fail("Tag/active/layer/Camera2D/Light/AudioSource did not survive save/load.");
        }

        // --- ProjectGame + SceneManager ---------------------------------------
        {
            const fs::path root = TempFile("project");
            fs::create_directories(root / "Assets");
            fs::create_directories(root / "Scenes");
            std::ofstream(root / "jevaing.project") <<
                "name=SceneSwitch\nstartupScene=Scenes/first.scene\nassetRoot=Assets\nsceneRoot=Scenes\n";
            Scene first("first");
            first.CreateEntity("FirstMarker");
            Scene second("second");
            second.CreateEntity("SecondMarker");
            const bool saved = first.Save((root / "Scenes" / "first.scene").string(), error) &&
                second.Save((root / "Scenes" / "second.scene").string(), error);
            bool ok = saved;
            if (saved)
            {
                ProjectGame game((root / "jevaing.project").string());
                game.OnStart();
                ok = !game.Failed() && SceneManager::GetActiveScene() &&
                    SceneManager::GetActiveScene()->FindEntityByName("FirstMarker");
                SceneManager::LoadScene("second");
                game.OnUpdate(0.016);
                ok = ok && SceneManager::GetActiveScenePath() == "Scenes/second.scene" &&
                    SceneManager::GetActiveScene()->FindEntityByName("SecondMarker");
                SceneManager::ReloadScene();
                game.OnUpdate(0.016);
                ok = ok && SceneManager::GetActiveScene()->FindEntityByName("SecondMarker");
                game.OnStop();
                ok = ok && SceneManager::GetActiveScene() == nullptr;
            }
            fs::remove_all(root, ignored);
            Application::SetProductName("JevaingGame");
            if (!saved) return false;
            if (!ok) return fail("ProjectGame/SceneManager did not load, switch or reload scenes.");
        }

        // --- Camera2D coordinate conversion ----------------------------------
        {
            RuntimeState::SetScreenSize(200, 100);
            Scene view("camera");
            SceneEntity* camera = view.FindEntity(view.CreateEntity("Camera"));
            camera->Camera2D = Camera2DComponent{};
            camera->Camera2D->OrthographicSize = 5.0f;
            camera->Transform.LocalTransform.Position = { 10.0f, 0.0f, 0.0f };
            const Vec2 centre = view.ScreenToWorld2D({ 100.0f, 50.0f });
            const Vec2 corner = view.ScreenToWorld2D({ 200.0f, 0.0f });
            const Vec2 back = view.WorldToScreen2D(corner);
            RuntimeState::SetScreenSize(0, 0);
            if (!Near(centre.X, 10.0f) || !Near(centre.Y, 0.0f) || !Near(corner.X, 20.0f) ||
                !Near(corner.Y, 5.0f) || !Near(back.X, 200.0f) || !Near(back.Y, 0.0f))
                return fail("ScreenToWorld2D/WorldToScreen2D gave wrong coordinates.");
        }

        // --- PlayerPrefs --------------------------------------------------------
        {
            const fs::path prefs = TempFile("prefs.txt");
            PlayerPrefs::SetStoragePathForTesting(prefs.string());
            PlayerPrefs::DeleteAll();
            PlayerPrefs::SetInt("HighScore", 42);
            PlayerPrefs::SetFloat("Volume", 0.75f);
            PlayerPrefs::SetString("Name=Line", "a=b\nc");
            PlayerPrefs::SetStoragePathForTesting(prefs.string());
            const bool ok = PlayerPrefs::GetInt("HighScore") == 42 &&
                Near(PlayerPrefs::GetFloat("Volume"), 0.75f) &&
                PlayerPrefs::GetString("Name=Line") == "a=b\nc" &&
                PlayerPrefs::GetInt("Missing", 7) == 7 && PlayerPrefs::HasKey("HighScore");
            PlayerPrefs::DeleteKey("HighScore");
            const bool deleted = !PlayerPrefs::HasKey("HighScore");
            PlayerPrefs::SetStoragePathForTesting({});
            fs::remove(prefs, ignored);
            fs::remove(prefs.string() + ".bak", ignored);
            if (!ok || !deleted) return fail("PlayerPrefs did not persist int/float/string values.");
        }

        // --- Audio decoding -----------------------------------------------------
        {
            const fs::path wav = TempFile("beep.wav");
            WriteWav16(wav, 22050, 2, 441);
            std::string audioError;
            const auto clip = Audio::LoadClip(wav.string(), &audioError);
            fs::remove(wav, ignored);
            if (!clip) return fail("Audio::LoadClip failed: " + audioError);
            if (clip->SampleRate != 22050 || clip->Channels != 2 || clip->Samples.size() != 882 ||
                !Near(clip->LengthSeconds(), 0.02f) || clip->Samples[0] > -15000)
                return fail("WAV decoding produced the wrong format or samples.");
        }

        // --- Mathf / Random -----------------------------------------------------
        Random::InitState(1234);
        for (int i = 0; i < 200; ++i)
        {
            const int value = Random::Range(0, 3);
            const float real = Random::Range(-1.0f, 1.0f);
            if (value < 0 || value > 2 || real < -1.0f || real > 1.0f)
                return fail("Random::Range returned a value out of range.");
        }
        if (!Near(Mathf::MoveTowards(0.0f, 10.0f, 3.0f), 3.0f) || !Near(Mathf::Lerp(0.0f, 10.0f, 2.0f), 10.0f) ||
            !Near(Mathf::InverseLerp(0.0f, 10.0f, 5.0f), 0.5f) || !Near(Mathf::PingPong(3.0f, 2.0f), 1.0f) ||
            !Near(Mathf::DeltaAngle(350.0f, 10.0f), 20.0f) || !Mathf::Approximately(0.1f + 0.2f, 0.3f))
            return fail("Mathf helpers returned unexpected values.");

        // --- Virtual input and Time ------------------------------------------
        InputState::Reset();
        InputState::BeginFrame();
        InputState::SetKeyState(Key::D, true);
        InputState::SetKeyState(Key::Space, true);
        const bool inputOk = Input::GetAxisRaw("Horizontal") == 1.0f && Input::GetButtonDown("Jump") &&
            Input::GetButton("Submit") && Input::AnyKeyDown() && !Input::GetButton("Fire1");
        InputState::Reset();
        if (!inputOk) return fail("Input::GetAxisRaw/GetButton mappings are wrong.");

        // A held key must read the same in every FixedUpdate of every frame.
        {
            Scene axis("axis");
            axis.FindEntity(axis.CreateEntity("Reader"))->Scripts.push_back("Tests/AxisProbe.cpp");
            for (int frame = 0; frame < 120; ++frame)
            {
                InputState::BeginFrame();
                InputState::SetKeyState(Key::A, true);
                axis.Update(frame % 3 == 0 ? 0.05 : 0.007);
            }
            InputState::Reset();
            if (Counters.AxisSamples < 50 || Counters.AxisMisses != 0)
                return fail("GetAxisRaw changed while a key was held (" +
                    std::to_string(Counters.AxisMisses) + " misses).");
        }

        RuntimeState::Reset();
        RuntimeState::BeginFrame(1.0);
        const bool clamped = Near(Time::DeltaTime(), Time::MaximumDeltaTime());
        Time::SetTimeScale(0.5f);
        RuntimeState::BeginFrame(0.1);
        const bool scaled = Near(Time::DeltaTime(), 0.05f) && Near(Time::UnscaledDeltaTime(), 0.1f) &&
            Time::FrameCount() == 2;
        Time::SetTimeScale(1.0f);
        RuntimeState::Reset();
        if (!clamped || !scaled) return fail("Time delta clamping or time scale is wrong.");

        error.clear();
        return true;
    }
}
