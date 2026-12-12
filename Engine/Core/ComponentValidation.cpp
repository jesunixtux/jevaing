#include "ComponentValidation.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

namespace Jevaing::Internal
{
    namespace
    {
        namespace fs = std::filesystem;

        void Add(std::vector<ValidationIssue>& issues, ValidationSeverity severity,
            std::string message)
        {
            issues.push_back({ severity, std::move(message) });
        }

        void CheckMaterial(std::vector<ValidationIssue>& issues, const char* collider,
            const PhysicsMaterial& material, bool needsDensity)
        {
            if (needsDensity && !(material.Density > 0.0f))
                Add(issues, ValidationSeverity::Error, std::string(collider) +
                    ": density must be greater than 0 on a dynamic body.");
            if (material.Friction < 0.0f)
                Add(issues, ValidationSeverity::Warning, std::string(collider) +
                    ": friction should not be negative.");
            if (material.Restitution < 0.0f || material.Restitution > 1.0f)
                Add(issues, ValidationSeverity::Warning, std::string(collider) +
                    ": bounciness outside 0..1 can add energy to the simulation.");
        }

        bool Finite(float value)
        {
            return std::isfinite(value);
        }

        float MaxAbs(const Vec3& value)
        {
            return std::max({ std::fabs(value.X), std::fabs(value.Y), std::fabs(value.Z) });
        }

        bool ReadSmallTextFile(const fs::path& path, std::string& text)
        {
            std::error_code ec;
            const auto size = fs::file_size(path, ec);
            if (ec || size > 4u * 1024u * 1024u) return false;
            std::ifstream file(path, std::ios::binary);
            if (!file) return false;
            text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
            return true;
        }
    }

    std::vector<ValidationIssue> ValidatePhysicsComponents(const SceneEntity& entity)
    {
        std::vector<ValidationIssue> issues;
        const Vec3& scale = entity.Transform.LocalTransform.Scale;
        const bool has2DCollider = entity.BoxCollider2D || entity.CircleCollider2D;
        const bool has3DCollider =
            entity.BoxCollider3D || entity.SphereCollider3D || entity.CapsuleCollider3D;
        const bool any2D = has2DCollider || entity.RigidBody2D;
        const bool any3D = has3DCollider || entity.RigidBody3D;

        if (any2D && any3D)
            Add(issues, ValidationSeverity::Warning,
                "Mixes 2D and 3D physics. Both worlds simulate this object independently; "
                "keep only the dimension your game uses.");

        if (!any2D && !any3D) return issues;

        if (!Finite(scale.X) || !Finite(scale.Y) || !Finite(scale.Z) ||
            std::fabs(scale.X) < 1e-4f || std::fabs(scale.Y) < 1e-4f ||
            (any3D && std::fabs(scale.Z) < 1e-4f))
            Add(issues, ValidationSeverity::Error,
                "Transform scale is zero or invalid on an axis used by its collider.");

        // ---- 2D ----
        if (entity.RigidBody2D && !has2DCollider)
            Add(issues, ValidationSeverity::Error,
                "RigidBody2D has no collider, so no physics body is created. "
                "Add a Box Collider 2D or Circle Collider 2D.");
        if (has2DCollider && !entity.RigidBody2D)
            Add(issues, ValidationSeverity::Info,
                "2D collider without RigidBody2D behaves as a static collider.");
        if (entity.BoxCollider2D && entity.CircleCollider2D)
            Add(issues, ValidationSeverity::Info,
                "Box and Circle Collider 2D are combined into one compound body.");

        const BodyType type2D = entity.RigidBody2D ? entity.RigidBody2D->Type : BodyType::Static;
        const bool dynamic2D = entity.RigidBody2D && type2D == BodyType::Dynamic;
        if (entity.RigidBody2D)
        {
            const auto& body = *entity.RigidBody2D;
            if (!body.Enabled)
                Add(issues, ValidationSeverity::Info, "RigidBody2D is disabled and will not move.");
            if (body.LinearDamping < 0.0f || body.AngularDamping < 0.0f)
                Add(issues, ValidationSeverity::Error, "RigidBody2D damping cannot be negative.");
            if (type2D == BodyType::Kinematic && std::fabs(body.GravityScale - 1.0f) > 1e-4f)
                Add(issues, ValidationSeverity::Info,
                    "Gravity scale is ignored by kinematic bodies.");
            if (type2D == BodyType::Static && (body.LinearDamping > 0.0f || body.AngularDamping > 0.0f))
                Add(issues, ValidationSeverity::Info,
                    "Damping has no effect on a static body.");
        }
        if (dynamic2D && entity.Parent != InvalidEntityId)
            Add(issues, ValidationSeverity::Error,
                "Dynamic RigidBody2D must be a root object. Unparent it in Hierarchy, "
                "otherwise the physics body is not created.");
        if (entity.BoxCollider2D)
        {
            const auto& box = *entity.BoxCollider2D;
            if (!(box.Size.X > 0.0f) || !(box.Size.Y > 0.0f))
                Add(issues, ValidationSeverity::Error, "Box Collider 2D size must be greater than 0.");
            CheckMaterial(issues, "Box Collider 2D", box.Material, dynamic2D);
        }
        if (entity.CircleCollider2D)
        {
            const auto& circle = *entity.CircleCollider2D;
            if (!(circle.Radius > 0.0f))
                Add(issues, ValidationSeverity::Error, "Circle Collider 2D radius must be greater than 0.");
            CheckMaterial(issues, "Circle Collider 2D", circle.Material, dynamic2D);
        }
        if (dynamic2D && has2DCollider &&
            (!entity.BoxCollider2D || entity.BoxCollider2D->IsTrigger) &&
            (!entity.CircleCollider2D || entity.CircleCollider2D->IsTrigger))
            Add(issues, ValidationSeverity::Warning,
                "Dynamic body with only trigger colliders falls through other objects.");

        // ---- 3D ----
        const int colliders3D = (entity.BoxCollider3D ? 1 : 0) +
            (entity.SphereCollider3D ? 1 : 0) + (entity.CapsuleCollider3D ? 1 : 0);
        if (entity.RigidBody3D && !has3DCollider)
            Add(issues, ValidationSeverity::Error,
                "RigidBody3D has no collider, so no physics body is created. "
                "Add a Box, Sphere or Capsule Collider.");
        if (has3DCollider && !entity.RigidBody3D)
            Add(issues, ValidationSeverity::Info,
                "3D collider without RigidBody3D behaves as a static collider.");
        if (colliders3D > 1)
            Add(issues, ValidationSeverity::Warning,
                "Only one 3D collider is used per object (Sphere, then Capsule, then Box). "
                "Remove the extra colliders or use child objects.");

        const BodyType type3D = entity.RigidBody3D ? entity.RigidBody3D->Type : BodyType::Static;
        const bool dynamic3D = entity.RigidBody3D && type3D == BodyType::Dynamic;
        if (entity.RigidBody3D)
        {
            const auto& body = *entity.RigidBody3D;
            if (!body.Enabled)
                Add(issues, ValidationSeverity::Info, "RigidBody3D is disabled and will not move.");
            if (body.LinearDamping < 0.0f || body.AngularDamping < 0.0f)
                Add(issues, ValidationSeverity::Error, "RigidBody3D damping cannot be negative.");
            if (type3D == BodyType::Kinematic && std::fabs(body.GravityFactor - 1.0f) > 1e-4f)
                Add(issues, ValidationSeverity::Info,
                    "Gravity factor is ignored by kinematic bodies.");
            if (type3D == BodyType::Static && (body.LinearDamping > 0.0f || body.AngularDamping > 0.0f))
                Add(issues, ValidationSeverity::Info,
                    "Damping has no effect on a static body.");
        }
        if (dynamic3D && entity.Parent != InvalidEntityId)
            Add(issues, ValidationSeverity::Error,
                "Dynamic RigidBody3D must be a root object. Unparent it in Hierarchy, "
                "otherwise the physics body is not created.");
        if (entity.BoxCollider3D)
        {
            const auto& box = *entity.BoxCollider3D;
            if (!(box.Size.X > 0.0f) || !(box.Size.Y > 0.0f) || !(box.Size.Z > 0.0f))
                Add(issues, ValidationSeverity::Error, "Box Collider size must be greater than 0.");
            CheckMaterial(issues, "Box Collider", box.Material, dynamic3D);
        }
        if (entity.SphereCollider3D)
        {
            const auto& sphere = *entity.SphereCollider3D;
            if (!(sphere.Radius > 0.0f))
                Add(issues, ValidationSeverity::Error, "Sphere Collider radius must be greater than 0.");
            CheckMaterial(issues, "Sphere Collider", sphere.Material, dynamic3D);
        }
        if (entity.CapsuleCollider3D)
        {
            const auto& capsule = *entity.CapsuleCollider3D;
            if (!(capsule.Radius > 0.0f) || !(capsule.Height > 0.0f))
                Add(issues, ValidationSeverity::Error,
                    "Capsule Collider radius and height must be greater than 0.");
            CheckMaterial(issues, "Capsule Collider", capsule.Material, dynamic3D);
        }
        if (dynamic3D && has3DCollider)
        {
            // The collider actually used follows the backend priority.
            const bool trigger = entity.SphereCollider3D ? entity.SphereCollider3D->IsTrigger :
                entity.CapsuleCollider3D ? entity.CapsuleCollider3D->IsTrigger :
                entity.BoxCollider3D->IsTrigger;
            if (trigger)
                Add(issues, ValidationSeverity::Warning,
                    "Dynamic body with a trigger collider falls through other objects.");
        }
        return issues;
    }

    float EstimateMass2D(const SceneEntity& entity)
    {
        const Vec3& scale = entity.Transform.LocalTransform.Scale;
        float mass = 0.0f;
        if (entity.BoxCollider2D)
        {
            const auto& box = *entity.BoxCollider2D;
            mass += std::max(0.0f, box.Material.Density) *
                std::fabs(box.Size.X * scale.X) * std::fabs(box.Size.Y * scale.Y);
        }
        if (entity.CircleCollider2D)
        {
            const auto& circle = *entity.CircleCollider2D;
            const float radius = circle.Radius * std::max(std::fabs(scale.X), std::fabs(scale.Y));
            mass += std::max(0.0f, circle.Material.Density) * Pi * radius * radius;
        }
        return mass;
    }

    float EstimateMass3D(const SceneEntity& entity)
    {
        const Vec3& scale = entity.Transform.LocalTransform.Scale;
        if (entity.SphereCollider3D)
        {
            const auto& sphere = *entity.SphereCollider3D;
            const float radius = sphere.Radius * MaxAbs(scale);
            return std::max(0.0f, sphere.Material.Density) * (4.0f / 3.0f) * Pi * radius * radius * radius;
        }
        if (entity.CapsuleCollider3D)
        {
            const auto& capsule = *entity.CapsuleCollider3D;
            const float radius = capsule.Radius * MaxAbs(scale);
            const float cylinder = capsule.Height * std::fabs(scale.Y);
            return std::max(0.0f, capsule.Material.Density) *
                (Pi * radius * radius * cylinder + (4.0f / 3.0f) * Pi * radius * radius * radius);
        }
        if (entity.BoxCollider3D)
        {
            const auto& box = *entity.BoxCollider3D;
            return std::max(0.0f, box.Material.Density) * std::fabs(box.Size.X * scale.X) *
                std::fabs(box.Size.Y * scale.Y) * std::fabs(box.Size.Z * scale.Z);
        }
        return 0.0f;
    }

    ScriptStatus CheckScript(const std::string& projectDirectory,
        const std::string& relativeScript)
    {
        const fs::path relative(relativeScript);
        if (relativeScript.empty() || relative.is_absolute() || relative.has_root_name())
            return ScriptStatus::InvalidPath;
        for (const auto& part : relative)
            if (part == "..") return ScriptStatus::InvalidPath;
        std::string extension = relative.extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c)
        {
            return static_cast<char>(std::tolower(c));
        });
        if (extension != ".cpp") return ScriptStatus::UnsupportedType;

        std::error_code ec;
        const fs::path file = fs::path(projectDirectory) / relative;
        if (!fs::is_regular_file(file, ec) || fs::is_symlink(file, ec))
            return ScriptStatus::Missing;
        std::string text;
        if (!ReadSmallTextFile(file, text)) return ScriptStatus::Missing;
        // JEVAING_BEHAVIOUR(Type) registers under the file's own path (__FILE__),
        // so renaming or moving the file keeps it working.
        if (text.find("JEVAING_BEHAVIOUR(") != std::string::npos)
            return ScriptStatus::Ok;
        if (text.find("RegisterScript") == std::string::npos &&
            text.find("JEVAING_BEHAVIOUR_AT(") == std::string::npos)
            return ScriptStatus::NotRegistered;
        const std::string literal = "\"" + relative.generic_string() + "\"";
        if (text.find(literal) == std::string::npos)
            return ScriptStatus::RegisteredUnderOtherPath;
        return ScriptStatus::Ok;
    }

    const char* ScriptStatusMessage(ScriptStatus status)
    {
        switch (status)
        {
            case ScriptStatus::Ok: return "Registered";
            case ScriptStatus::InvalidPath: return "Invalid path: scripts must be project-relative.";
            case ScriptStatus::UnsupportedType: return "Only .cpp files can be attached as scripts.";
            case ScriptStatus::Missing: return "Script file not found. Was it moved, renamed or deleted?";
            case ScriptStatus::NotRegistered:
                return "No JEVAING_BEHAVIOUR(ClassName) or RegisterScript call found; this script will not run.";
            case ScriptStatus::RegisteredUnderOtherPath:
                return "RegisterScript uses a different path (file renamed or moved?). "
                    "Update the string to this path.";
        }
        return "Unknown";
    }

    bool ComponentValidationTest(std::string& error)
    {
        error.clear();
        auto has = [](const std::vector<ValidationIssue>& issues, ValidationSeverity severity,
            const std::string& fragment)
        {
            return std::any_of(issues.begin(), issues.end(), [&](const ValidationIssue& issue)
            {
                return issue.Severity == severity && issue.Message.find(fragment) != std::string::npos;
            });
        };

        SceneEntity valid;
        valid.RigidBody3D = RigidBody3DComponent{};
        valid.BoxCollider3D = BoxCollider3DComponent{};
        for (const ValidationIssue& issue : ValidatePhysicsComponents(valid))
            if (issue.Severity != ValidationSeverity::Info)
            {
                error = "Valid dynamic body + box collider reported: " + issue.Message;
                return false;
            }

        SceneEntity bodyOnly;
        bodyOnly.RigidBody2D = RigidBody2DComponent{};
        if (!has(ValidatePhysicsComponents(bodyOnly), ValidationSeverity::Error, "no collider"))
        { error = "RigidBody2D without collider was not reported."; return false; }

        SceneEntity mixed;
        mixed.BoxCollider2D = BoxCollider2DComponent{};
        mixed.SphereCollider3D = SphereCollider3DComponent{};
        if (!has(ValidatePhysicsComponents(mixed), ValidationSeverity::Warning, "Mixes 2D and 3D"))
        { error = "Mixed 2D/3D physics was not reported."; return false; }

        SceneEntity multi;
        multi.RigidBody3D = RigidBody3DComponent{};
        multi.BoxCollider3D = BoxCollider3DComponent{};
        multi.CapsuleCollider3D = CapsuleCollider3DComponent{};
        if (!has(ValidatePhysicsComponents(multi), ValidationSeverity::Warning, "Only one 3D collider"))
        { error = "Multiple 3D colliders were not reported."; return false; }

        SceneEntity child;
        child.Parent = 7;
        child.RigidBody2D = RigidBody2DComponent{};
        child.CircleCollider2D = CircleCollider2DComponent{};
        child.CircleCollider2D->Radius = 0.0f;
        child.CircleCollider2D->Material.Density = 0.0f;
        const auto childIssues = ValidatePhysicsComponents(child);
        if (!has(childIssues, ValidationSeverity::Error, "root object") ||
            !has(childIssues, ValidationSeverity::Error, "radius") ||
            !has(childIssues, ValidationSeverity::Error, "density"))
        { error = "Parented dynamic body / zero radius / zero density were not reported."; return false; }

        SceneEntity trigger;
        trigger.RigidBody3D = RigidBody3DComponent{};
        trigger.SphereCollider3D = SphereCollider3DComponent{};
        trigger.SphereCollider3D->IsTrigger = true;
        if (!has(ValidatePhysicsComponents(trigger), ValidationSeverity::Warning, "trigger"))
        { error = "Trigger-only dynamic body was not reported."; return false; }

        SceneEntity ground;
        ground.BoxCollider2D = BoxCollider2DComponent{};
        ground.BoxCollider2D->Size = { 4.0f, 0.5f };
        ground.BoxCollider2D->Material.Density = 2.0f;
        if (std::fabs(EstimateMass2D(ground) - 4.0f) > 0.001f)
        { error = "2D mass estimate is wrong."; return false; }
        SceneEntity cube;
        cube.BoxCollider3D = BoxCollider3DComponent{};
        cube.Transform.LocalTransform.Scale = { 2.0f, 2.0f, 2.0f };
        if (std::fabs(EstimateMass3D(cube) - 8.0f) > 0.001f)
        { error = "3D mass estimate is wrong."; return false; }

        // Script checks against a temporary project.
        const fs::path root = fs::temp_directory_path() /
            ("jevaing-script-check-" + std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count()));
        std::error_code ec;
        fs::create_directories(root / "Source", ec);
        if (ec) { error = "Cannot create temporary project: " + ec.message(); return false; }
        {
            std::ofstream(root / "Source" / "Good.cpp") <<
                "void U(Jevaing::Scene&, Jevaing::EntityId, double) {}\n"
                "static int r = (Jevaing::RegisterScript(\"Source/Good.cpp\", U), 0);\n";
            std::ofstream(root / "Source" / "Plain.cpp") << "int Plain() { return 1; }\n";
            std::ofstream(root / "Source" / "Moved.cpp") <<
                "static int r = (Jevaing::RegisterScript(\"Source/Old.cpp\", nullptr), 0);\n";
        }
        const bool scriptsOk =
            CheckScript(root.string(), "Source/Good.cpp") == ScriptStatus::Ok &&
            CheckScript(root.string(), "Source/Plain.cpp") == ScriptStatus::NotRegistered &&
            CheckScript(root.string(), "Source/Moved.cpp") == ScriptStatus::RegisteredUnderOtherPath &&
            CheckScript(root.string(), "Source/Gone.cpp") == ScriptStatus::Missing &&
            CheckScript(root.string(), "Source/Code.c") == ScriptStatus::UnsupportedType &&
            CheckScript(root.string(), "../Outside.cpp") == ScriptStatus::InvalidPath &&
            CheckScript(root.string(), (root / "Source" / "Good.cpp").string()) == ScriptStatus::InvalidPath;
        fs::remove_all(root, ec);
        if (!scriptsOk) { error = "Script registration checks returned unexpected results."; return false; }
        return true;
    }

    bool ComponentRoundTripTest(std::string& error)
    {
        error.clear();
        Scene scene("component-roundtrip");
        SceneEntity* body3D = scene.FindEntity(scene.CreateEntityWithId(11, "Body3D"));
        body3D->Transform.LocalTransform.Position = { 1.5f, -2.0f, 3.25f };
        body3D->Transform.LocalTransform.Rotation = { 0.1f, 0.2f, 0.3f };
        body3D->Transform.LocalTransform.Scale = { 2.0f, 3.0f, 4.0f };
        body3D->RigidBody3D = RigidBody3DComponent{};
        body3D->RigidBody3D->Type = BodyType::Kinematic;
        body3D->RigidBody3D->GravityFactor = 0.25f;
        body3D->RigidBody3D->LinearDamping = 0.5f;
        body3D->RigidBody3D->AngularDamping = 0.75f;
        body3D->RigidBody3D->Enabled = false;
        body3D->BoxCollider3D = BoxCollider3DComponent{};
        body3D->BoxCollider3D->Size = { 1.1f, 2.2f, 3.3f };
        body3D->BoxCollider3D->Offset = { 0.1f, 0.2f, 0.3f };
        body3D->BoxCollider3D->IsTrigger = true;
        body3D->BoxCollider3D->Material = { 0.11f, 0.22f, 3.5f };
        SceneEntity* sphere = scene.FindEntity(scene.CreateEntityWithId(12, "Sphere"));
        sphere->SphereCollider3D = SphereCollider3DComponent{};
        sphere->SphereCollider3D->Radius = 1.75f;
        sphere->SphereCollider3D->Offset = { -0.5f, 0.25f, 0.0f };
        sphere->SphereCollider3D->IsTrigger = true;
        sphere->SphereCollider3D->Material = { 0.33f, 0.44f, 5.5f };
        SceneEntity* capsule = scene.FindEntity(scene.CreateEntityWithId(13, "Capsule"));
        capsule->RigidBody3D = RigidBody3DComponent{};
        capsule->RigidBody3D->Type = BodyType::Static;
        capsule->CapsuleCollider3D = CapsuleCollider3DComponent{};
        capsule->CapsuleCollider3D->Radius = 0.45f;
        capsule->CapsuleCollider3D->Height = 2.5f;
        capsule->CapsuleCollider3D->Offset = { 0.0f, 1.0f, 0.0f };
        capsule->CapsuleCollider3D->Material = { 0.66f, 0.77f, 8.5f };
        SceneEntity* body2D = scene.FindEntity(scene.CreateEntityWithId(21, "Body2D"));
        body2D->RigidBody2D = RigidBody2DComponent{};
        body2D->RigidBody2D->Type = BodyType::Dynamic;
        body2D->RigidBody2D->GravityScale = -0.5f;
        body2D->RigidBody2D->LinearDamping = 0.3f;
        body2D->RigidBody2D->AngularDamping = 0.4f;
        body2D->RigidBody2D->Enabled = false;
        body2D->BoxCollider2D = BoxCollider2DComponent{};
        body2D->BoxCollider2D->Size = { 0.6f, 0.7f };
        body2D->BoxCollider2D->Offset = { 0.05f, -0.05f };
        body2D->BoxCollider2D->IsTrigger = true;
        body2D->BoxCollider2D->Material = { 0.12f, 0.34f, 5.6f };
        body2D->CircleCollider2D = CircleCollider2DComponent{};
        body2D->CircleCollider2D->Radius = 0.9f;
        body2D->CircleCollider2D->Offset = { 0.4f, 0.6f };
        body2D->CircleCollider2D->Material = { 0.21f, 0.43f, 6.5f };
        SceneEntity* canvas = scene.FindEntity(scene.CreateEntityWithId(31, "Canvas"));
        canvas->Canvas = CanvasComponent{};
        canvas->Canvas->RenderMode = CanvasRenderMode::WorldSpace;
        canvas->Canvas->ReferenceResolution = { 1280.0f, 720.0f };
        canvas->Canvas->MatchWidthOrHeight = 0.8f;
        canvas->Canvas->PixelPerfect = true;
        canvas->Canvas->SortingOrder = 7;
        canvas->RectTransform = RectTransformComponent{};
        SceneEntity* button = scene.FindEntity(scene.CreateEntityWithId(32, "Button"));
        button->RectTransform = RectTransformComponent{};
        button->RectTransform->AnchorMin = { 0.1f, 0.2f };
        button->RectTransform->AnchorMax = { 0.3f, 0.4f };
        button->RectTransform->Pivot = { 0.0f, 1.0f };
        button->RectTransform->AnchoredPosition = { 12.0f, -34.0f };
        button->RectTransform->SizeDelta = { 220.0f, 48.0f };
        button->UIImage = UIImageComponent{};
        button->UIImage->TexturePath = "Textures/button.png";
        button->UIImage->Color = { 0.1f, 0.2f, 0.3f, 0.4f };
        button->UIImage->PreserveAspect = true;
        button->UIImage->RaycastTarget = false;
        button->UIText = UITextComponent{};
        button->UIText->Text = "Start game";
        button->UIText->Color = { 0.9f, 0.8f, 0.7f, 0.6f };
        button->UIText->FontSize = 31.0f;
        button->UIText->RaycastTarget = true;
        button->UIButton = UIButtonComponent{};
        button->UIButton->Interactable = false;
        button->UIButton->NormalColor = { 0.1f, 0.1f, 0.1f, 1.0f };
        button->UIButton->HighlightedColor = { 0.2f, 0.2f, 0.2f, 1.0f };
        button->UIButton->PressedColor = { 0.3f, 0.3f, 0.3f, 1.0f };
        button->Scripts = { "Source/UI/ButtonScript.cpp" };
        if (!scene.SetParent(32, 31, &error)) return false;
        Skybox sky;
        sky.Zenith = { 0.1f, 0.2f, 0.9f, 1.0f };
        sky.Horizon = { 0.8f, 0.7f, 0.6f, 1.0f };
        sky.Nadir = { 0.05f, 0.04f, 0.03f, 1.0f };
        scene.SetSkybox(sky);
        // CreateEntity may reallocate the entity vector: refresh the pointers.
        body3D = scene.FindEntity(11);
        sphere = scene.FindEntity(12);
        capsule = scene.FindEntity(13);
        body2D = scene.FindEntity(21);
        button = scene.FindEntity(32);

        // The loader requires referenced textures to exist inside the asset root.
        const fs::path assetRoot = fs::temp_directory_path() /
            ("jevaing-component-roundtrip-" + std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count()));
        const fs::path file = assetRoot / "roundtrip.scene";
        std::error_code ignored;
        fs::create_directories(assetRoot / "Textures", ignored);
        {
            // 1x1 white RGBA PNG.
            const unsigned char png[] = {
                137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 1,
                0, 0, 0, 1, 8, 6, 0, 0, 0, 31, 21, 196, 137, 0, 0, 0, 13, 73, 68, 65,
                84, 120, 156, 99, 248, 255, 255, 255, 127, 0, 9, 251, 3, 253, 42, 134, 227, 138, 0, 0,
                0, 0, 73, 69, 78, 68, 174, 66, 96, 130, };
            std::ofstream(assetRoot / "Textures" / "button.png", std::ios::binary)
                .write(reinterpret_cast<const char*>(png), sizeof(png));
        }
        Scene loaded;
        const bool read = scene.Save(file.string(), error) &&
            loaded.Load(file.string(), assetRoot.string(), error);
        fs::remove_all(assetRoot, ignored);
        if (!read) return false;

        auto near = [](float a, float b) { return std::fabs(a - b) < 0.0005f; };
        auto near2 = [&](const Vec2& a, const Vec2& b) { return near(a.X, b.X) && near(a.Y, b.Y); };
        auto near3 = [&](const Vec3& a, const Vec3& b)
        { return near(a.X, b.X) && near(a.Y, b.Y) && near(a.Z, b.Z); };
        auto nearColor = [&](const Color& a, const Color& b)
        { return near(a.R, b.R) && near(a.G, b.G) && near(a.B, b.B) && near(a.A, b.A); };
        auto sameMaterial = [&](const PhysicsMaterial& a, const PhysicsMaterial& b)
        { return near(a.Friction, b.Friction) && near(a.Restitution, b.Restitution) && near(a.Density, b.Density); };
        auto fail = [&](const char* what) { error = std::string("Scene roundtrip lost: ") + what; return false; };

        const SceneEntity* b3 = loaded.FindEntity(11);
        if (!b3 || !near3(b3->Transform.LocalTransform.Position, body3D->Transform.LocalTransform.Position) ||
            !near3(b3->Transform.LocalTransform.Rotation, body3D->Transform.LocalTransform.Rotation) ||
            !near3(b3->Transform.LocalTransform.Scale, body3D->Transform.LocalTransform.Scale))
            return fail("Transform");
        if (!b3->RigidBody3D || b3->RigidBody3D->Type != BodyType::Kinematic ||
            !near(b3->RigidBody3D->GravityFactor, 0.25f) || !near(b3->RigidBody3D->LinearDamping, 0.5f) ||
            !near(b3->RigidBody3D->AngularDamping, 0.75f) || b3->RigidBody3D->Enabled)
            return fail("RigidBody3D fields");
        if (!b3->BoxCollider3D || !near3(b3->BoxCollider3D->Size, body3D->BoxCollider3D->Size) ||
            !near3(b3->BoxCollider3D->Offset, body3D->BoxCollider3D->Offset) ||
            !b3->BoxCollider3D->IsTrigger || !sameMaterial(b3->BoxCollider3D->Material, body3D->BoxCollider3D->Material))
            return fail("BoxCollider3D fields");
        const SceneEntity* s3 = loaded.FindEntity(12);
        if (!s3 || !s3->SphereCollider3D || !near(s3->SphereCollider3D->Radius, 1.75f) ||
            !near3(s3->SphereCollider3D->Offset, sphere->SphereCollider3D->Offset) ||
            !s3->SphereCollider3D->IsTrigger || !sameMaterial(s3->SphereCollider3D->Material, sphere->SphereCollider3D->Material) ||
            s3->RigidBody3D)
            return fail("SphereCollider3D fields");
        const SceneEntity* c3 = loaded.FindEntity(13);
        if (!c3 || !c3->RigidBody3D || c3->RigidBody3D->Type != BodyType::Static || !c3->CapsuleCollider3D ||
            !near(c3->CapsuleCollider3D->Radius, 0.45f) || !near(c3->CapsuleCollider3D->Height, 2.5f) ||
            !near3(c3->CapsuleCollider3D->Offset, capsule->CapsuleCollider3D->Offset) ||
            c3->CapsuleCollider3D->IsTrigger || !sameMaterial(c3->CapsuleCollider3D->Material, capsule->CapsuleCollider3D->Material))
            return fail("CapsuleCollider3D fields");
        const SceneEntity* b2 = loaded.FindEntity(21);
        if (!b2 || !b2->RigidBody2D || b2->RigidBody2D->Type != BodyType::Dynamic ||
            !near(b2->RigidBody2D->GravityScale, -0.5f) || !near(b2->RigidBody2D->LinearDamping, 0.3f) ||
            !near(b2->RigidBody2D->AngularDamping, 0.4f) || b2->RigidBody2D->Enabled)
            return fail("RigidBody2D fields");
        if (!b2->BoxCollider2D || !near2(b2->BoxCollider2D->Size, body2D->BoxCollider2D->Size) ||
            !near2(b2->BoxCollider2D->Offset, body2D->BoxCollider2D->Offset) || !b2->BoxCollider2D->IsTrigger ||
            !sameMaterial(b2->BoxCollider2D->Material, body2D->BoxCollider2D->Material))
            return fail("BoxCollider2D fields");
        if (!b2->CircleCollider2D || !near(b2->CircleCollider2D->Radius, 0.9f) ||
            !near2(b2->CircleCollider2D->Offset, body2D->CircleCollider2D->Offset) || b2->CircleCollider2D->IsTrigger ||
            !sameMaterial(b2->CircleCollider2D->Material, body2D->CircleCollider2D->Material))
            return fail("CircleCollider2D fields");
        const SceneEntity* cv = loaded.FindEntity(31);
        if (!cv || !cv->Canvas || cv->Canvas->RenderMode != CanvasRenderMode::WorldSpace ||
            !near2(cv->Canvas->ReferenceResolution, { 1280.0f, 720.0f }) ||
            !near(cv->Canvas->MatchWidthOrHeight, 0.8f) || !cv->Canvas->PixelPerfect ||
            cv->Canvas->SortingOrder != 7 || !cv->RectTransform)
            return fail("Canvas fields");
        const SceneEntity* bt = loaded.FindEntity(32);
        if (!bt || bt->Parent != 31 || !bt->RectTransform ||
            !near2(bt->RectTransform->AnchorMin, button->RectTransform->AnchorMin) ||
            !near2(bt->RectTransform->AnchorMax, button->RectTransform->AnchorMax) ||
            !near2(bt->RectTransform->Pivot, button->RectTransform->Pivot) ||
            !near2(bt->RectTransform->AnchoredPosition, button->RectTransform->AnchoredPosition) ||
            !near2(bt->RectTransform->SizeDelta, button->RectTransform->SizeDelta))
            return fail("RectTransform fields");
        if (!bt->UIImage || bt->UIImage->TexturePath != "Textures/button.png" ||
            !nearColor(bt->UIImage->Color, button->UIImage->Color) || !bt->UIImage->PreserveAspect ||
            bt->UIImage->RaycastTarget)
            return fail("Image fields");
        if (!bt->UIText || bt->UIText->Text != "Start game" || !nearColor(bt->UIText->Color, button->UIText->Color) ||
            !near(bt->UIText->FontSize, 31.0f) || !bt->UIText->RaycastTarget)
            return fail("Text fields");
        if (!bt->UIButton || bt->UIButton->Interactable ||
            !nearColor(bt->UIButton->NormalColor, button->UIButton->NormalColor) ||
            !nearColor(bt->UIButton->HighlightedColor, button->UIButton->HighlightedColor) ||
            !nearColor(bt->UIButton->PressedColor, button->UIButton->PressedColor))
            return fail("Button fields");
        if (bt->Scripts != button->Scripts) return fail("attached scripts");
        if (!loaded.GetSkybox() || !nearColor(loaded.GetSkybox()->Zenith, sky.Zenith) ||
            !nearColor(loaded.GetSkybox()->Horizon, sky.Horizon) ||
            !nearColor(loaded.GetSkybox()->Nadir, sky.Nadir))
            return fail("skybox colors");
        return true;
    }
}
