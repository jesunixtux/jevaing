#pragma once

#include <string>
#include <vector>

#include <Jevaing/Scene.h>

// Editor-facing checks for component combinations. They never modify the
// scene; the Inspector shows the messages and tests exercise them headlessly.
namespace Jevaing::Internal
{
    enum class ValidationSeverity
    {
        Info,
        Warning,
        Error
    };

    struct ValidationIssue
    {
        ValidationSeverity Severity = ValidationSeverity::Info;
        std::string Message;
    };

    std::vector<ValidationIssue> ValidatePhysicsComponents(const SceneEntity& entity);

    // Approximate mass from collider area/volume, world scale and density.
    // Returns 0 when the entity has no collider of that dimension.
    float EstimateMass2D(const SceneEntity& entity);
    float EstimateMass3D(const SceneEntity& entity);

    enum class ScriptStatus
    {
        Ok,
        InvalidPath,
        UnsupportedType,
        Missing,
        NotRegistered,
        RegisteredUnderOtherPath
    };

    // Checks a project-relative script path from SceneEntity::Scripts. The
    // registration check is textual: the source must call RegisterScript with
    // its own project-relative path, which is what the generated template does.
    ScriptStatus CheckScript(const std::string& projectDirectory,
        const std::string& relativeScript);
    const char* ScriptStatusMessage(ScriptStatus status);

    bool ComponentValidationTest(std::string& error);

    // Saves and reloads a scene that sets every serialized physics and UI field
    // to a non-default value, so a field dropped by Scene::Save/Load is caught.
    bool ComponentRoundTripTest(std::string& error);
}
