#include <Jevaing/Jevaing.h>

#include <filesystem>
#include <iostream>
#include <string>

#include "RollerGame.h"

namespace
{
    std::filesystem::path FindProjectDirectory(const char* executable)
    {
        std::error_code error;
        std::filesystem::path current = std::filesystem::absolute(executable, error).parent_path();
        for (int depth = 0; depth < 6 && !current.empty(); ++depth)
        {
            if (std::filesystem::exists(current / "jevaing.project", error)) return current;
            if (current == current.parent_path()) break;
            current = current.parent_path();
        }
        return {};
    }

    // Headless check: pickups spawn from the prefab, the ball rests on the
    // ground, and rolling it into a pickup counts it.
    int RunLogicTest(const char* executable)
    {
        using namespace Jevaing;
        const std::filesystem::path project = FindProjectDirectory(executable);
        Scene scene;
        std::string error;
        if (project.empty() ||
            !scene.Load((project / "Scenes" / "main.scene").string(), (project / "Assets").string(), error))
        {
            std::cout << "[FAIL] Roller3D could not load its scene: " << error << '\n';
            return 2;
        }
        for (int frame = 0; frame < 120; ++frame) scene.Update(1.0 / 60.0);

        const SceneEntity* ballEntity = scene.FindEntityByName("Player Sphere");
        const SceneEntity* managerEntity = scene.FindEntityByName("Game Manager");
        RollerGame* game = managerEntity ? GameObject(&scene, managerEntity->Id).GetBehaviour<RollerGame>() : nullptr;
        const auto pickups = scene.FindEntitiesWithTag("Pickup");
        if (!ballEntity || !game || pickups.size() != 8)
        {
            std::cout << "[FAIL] Roller3D setup: pickups=" << pickups.size() << '\n';
            return 2;
        }
        GameObject ball(&scene, ballEntity->Id);
        const float restingHeight = ball.GetPosition().Y;
        if (restingHeight < 0.3f || restingHeight > 0.8f)
        {
            std::cout << "[FAIL] Roller3D ball is not resting on the ground (y=" << restingHeight << ")\n";
            return 2;
        }

        // Teleport next to the first pickup and push the ball into it.
        const Vec3 target = GameObject(&scene, pickups.front()).GetPosition();
        ball.SetPosition({ target.X, 0.5f, target.Z - 1.5f });
        ball.SetVelocity({ 0.0f, 0.0f, 4.0f });
        for (int frame = 0; frame < 60 && game->Collected == 0; ++frame) scene.Update(1.0 / 60.0);
        const int collected = game->Collected;
        scene.OnUnload();
        if (collected < 1)
        {
            std::cout << "[FAIL] Roller3D: rolling into a pickup did not collect it\n";
            return 2;
        }
        std::cout << "[PASS] Roller3D logic (ball y=" << restingHeight << ", collected " << collected << ")\n";
        return 0;
    }
}

int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "--logic-test")
        return RunLogicTest(argv[0]);

    Jevaing::GameConfig config;
    config.Width = 1280;
    config.Height = 720;
    return Jevaing::RunProject(argc, argv, config);
}
