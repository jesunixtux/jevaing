#include "RollerGame.h"

#include <string>

using namespace Jevaing;

void RollerGame::Start()
{
    // Place the pickup prefab in a ring around the centre of the arena.
    for (int i = 0; i < PickupCount; ++i)
    {
        const float angle = 2.0f * Mathf::PI * static_cast<float>(i) / static_cast<float>(PickupCount);
        Instantiate("Prefabs/Pickup.prefab", { Mathf::Cos(angle) * 6.0f, 0.6f, Mathf::Sin(angle) * 6.0f });
    }
}

void RollerGame::Update(float deltaTime)
{
    if (!Won) ElapsedSeconds += deltaTime;
    if (Input::GetKeyDown(Key::R)) SceneManager::ReloadScene();
    if (Input::GetButtonDown("Cancel")) Application::Quit();
}

void RollerGame::Collect()
{
    ++Collected;
    if (Collected >= PickupCount && !Won)
    {
        Won = true;
        const float best = PlayerPrefs::GetFloat("BestTime", 0.0f);
        if (best <= 0.0f || ElapsedSeconds < best) PlayerPrefs::SetFloat("BestTime", ElapsedSeconds);
        Debug::Log("All pickups collected in ", ElapsedSeconds, " s");
    }
}

void RollerGame::OnGUI(Graphics2D& gui)
{
    const std::string count = "PICKUPS " + std::to_string(Collected) + "/" + std::to_string(PickupCount);
    gui.DrawText2D(count, { 0.0f, 0.90f }, 0.06f, { 1.0f, 0.85f, 0.2f, 1.0f });
    gui.DrawText2D("TIME " + std::to_string(static_cast<int>(ElapsedSeconds)), { 0.0f, 0.80f }, 0.04f,
        Color::White());
    gui.DrawText2D("WASD ROLL - SPACE JUMP - R RESTART", { 0.0f, -0.92f }, 0.035f, Color::White());
    if (Won)
    {
        gui.DrawQuad({ 0.0f, 0.0f }, { 1.1f, 0.4f }, { 0.0f, 0.0f, 0.0f, 0.6f });
        gui.DrawText2D("YOU WIN!", { 0.0f, 0.05f }, 0.12f, { 1.0f, 0.85f, 0.2f, 1.0f });
        const float best = PlayerPrefs::GetFloat("BestTime", 0.0f);
        gui.DrawText2D("BEST TIME " + std::to_string(static_cast<int>(best)) + " S", { 0.0f, -0.10f },
            0.045f, Color::White());
    }
}

JEVAING_BEHAVIOUR(RollerGame)
