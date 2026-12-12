#include <Jevaing/Jevaing.h>

#include <filesystem>
#include <iostream>
#include <string>

#include "GameManager.h"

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

    // Headless check: loads the game scene, lets the spawner run, then puts
    // the player on a coin and checks that the score goes up.
    int RunLogicTest(const char* executable)
    {
        using namespace Jevaing;
        const std::filesystem::path project = FindProjectDirectory(executable);
        Scene scene;
        std::string error;
        if (project.empty() ||
            !scene.Load((project / "Scenes" / "game.scene").string(), (project / "Assets").string(), error))
        {
            std::cout << "[FAIL] CoinRush2D could not load its scene: " << error << '\n';
            return 2;
        }
        Random::InitState(7);
        for (int frame = 0; frame < 90; ++frame) scene.Update(1.0 / 60.0);

        const SceneEntity* managerEntity = scene.FindEntityByName("Game Manager");
        const SceneEntity* playerEntity = scene.FindEntityByName("Player");
        GameManager* manager = managerEntity
            ? GameObject(&scene, managerEntity->Id).GetBehaviour<GameManager>() : nullptr;
        const auto coins = scene.FindEntitiesWithTag("Coin");
        const auto enemies = scene.FindEntitiesWithTag("Enemy");
        if (!manager || !playerEntity || coins.size() < 3 || enemies.empty())
        {
            std::cout << "[FAIL] CoinRush2D spawner: coins=" << coins.size()
                      << " enemies=" << enemies.size() << '\n';
            return 2;
        }

        GameObject player(&scene, playerEntity->Id);
        const int before = manager->Score;
        player.SetPosition(GameObject(&scene, coins.front()).GetPosition());
        for (int frame = 0; frame < 10; ++frame) scene.Update(1.0 / 60.0);
        if (manager->Score <= before)
        {
            std::cout << "[FAIL] CoinRush2D: touching a coin did not add score\n";
            return 2;
        }
        const int score = manager->Score;
        scene.OnUnload();
        Time::SetTimeScale(1.0f);
        std::cout << "[PASS] CoinRush2D logic (score " << score << ")\n";
        return 0;
    }
}

int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "--logic-test")
        return RunLogicTest(argv[0]);

    // Everything else is data: jevaing.project, the scenes, the prefabs and
    // the Behaviour scripts in this folder.
    Jevaing::GameConfig config;
    config.Width = 1280;
    config.Height = 720;
    return Jevaing::RunProject(argc, argv, config);
}
