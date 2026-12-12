#include "GameManager.h"

#include <string>

using namespace Jevaing;

namespace
{
    // Draws text whose left edge is at x (DrawText2D centres its text).
    void DrawTextLeft(Graphics2D& gui, const std::string& text, float x, float y, float height,
        const Color& color)
    {
        gui.DrawText2D(text, { x + MeasureText2D(text, height) * 0.5f, y }, height, color);
    }
}

void GameManager::Start()
{
    Best = PlayerPrefs::GetInt("BestScore", 0);
    Time::SetTimeScale(1.0f);

    for (int i = 0; i < 3; ++i) SpawnCoin();
    SpawnEnemy();

    // Like MonoBehaviour.InvokeRepeating(nameof(SpawnCoin), 1f, 1.5f).
    InvokeRepeating([this] { SpawnCoin(); }, 1.0f, 1.5f);
    InvokeRepeating([this] { SpawnEnemy(); }, 5.0f, 7.0f);
}

void GameManager::Update(float)
{
    if (Input::GetKeyDown(Key::P) && (Current == State::Playing || Current == State::Paused))
    {
        Current = Current == State::Playing ? State::Paused : State::Playing;
        Time::SetTimeScale(Current == State::Paused ? 0.0f : 1.0f);
    }

    if (Current == State::Won || Current == State::Lost)
    {
        if (Input::GetKeyDown(Key::R) || Input::GetButtonDown("Submit"))
            SceneManager::ReloadScene();
    }

    if (Input::GetButtonDown("Cancel"))
        SceneManager::LoadScene("menu");
}

void GameManager::OnDestroy()
{
    // Never leave the next scene frozen.
    Time::SetTimeScale(1.0f);
}

Vec2 GameManager::RandomPointAwayFromPlayer(float minimumDistance) const
{
    const GameObject player = FindWithTag("Player");
    const Vec2 playerPosition = player ? player.GetPosition2D() : Vec2{};
    Vec2 point;
    for (int attempt = 0; attempt < 20; ++attempt)
    {
        point = { Random::Range(-10.5f, 10.5f), Random::Range(-5.5f, 5.5f) };
        if (Distance(point, playerPosition) >= minimumDistance) break;
    }
    return point;
}

void GameManager::SpawnCoin()
{
    if (!IsPlaying() || static_cast<int>(FindGameObjectsWithTag("Coin").size()) >= MaxCoins) return;
    const Vec2 point = RandomPointAwayFromPlayer(2.0f);
    Instantiate("Prefabs/Coin.prefab", { point.X, point.Y, 0.0f });
}

void GameManager::SpawnEnemy()
{
    if (!IsPlaying() || static_cast<int>(FindGameObjectsWithTag("Enemy").size()) >= MaxEnemies) return;
    const Vec2 point = RandomPointAwayFromPlayer(5.0f);
    Instantiate("Prefabs/Enemy.prefab", { point.X, point.Y, 0.0f });
}

void GameManager::AddCoin()
{
    if (!IsPlaying()) return;
    ++Score;
    Audio::Play("Audio/coin.wav", 0.6f);
    if (Score >= Goal) Finish(State::Won);
}

void GameManager::PlayerHit()
{
    if (!IsPlaying()) return;
    --Lives;
    Audio::Play("Audio/hit.wav", 0.8f);
    if (Lives <= 0) Finish(State::Lost);
}

void GameManager::Finish(State result)
{
    Current = result;
    if (Score > Best)
    {
        Best = Score;
        PlayerPrefs::SetInt("BestScore", Best);
    }
    Time::SetTimeScale(0.0f);
    Debug::Log(result == State::Won ? "You win! " : "Game over. ", "Score: ", Score);
}

void GameManager::OnGUI(Graphics2D& gui)
{
    const Color white = Color::White();
    const Color gold = { 1.0f, 0.85f, 0.25f, 1.0f };

    DrawTextLeft(gui, "COINS " + std::to_string(Score) + "/" + std::to_string(Goal), -0.95f, 0.90f, 0.06f, gold);
    DrawTextLeft(gui, "BEST " + std::to_string(Best), -0.95f, 0.80f, 0.04f, white);
    for (int i = 0; i < 3; ++i)
    {
        const Color heart = i < Lives ? Color{ 0.95f, 0.30f, 0.38f, 1.0f } : Color{ 0.25f, 0.28f, 0.35f, 1.0f };
        gui.DrawQuad({ 0.90f - i * 0.06f, 0.90f }, { 0.035f, 0.06f }, heart);
    }
    gui.DrawText2D("WASD MOVE  P PAUSE  ESC MENU", { 0.0f, -0.93f }, 0.035f, { 0.7f, 0.8f, 0.9f, 1.0f });

    if (Current == State::Playing) return;
    gui.DrawQuad({ 0.0f, 0.0f }, { 1.2f, 0.7f }, { 0.02f, 0.03f, 0.08f, 0.85f });
    if (Current == State::Paused)
    {
        gui.DrawText2D("PAUSED", { 0.0f, 0.08f }, 0.14f, white);
        gui.DrawText2D("PRESS P TO CONTINUE", { 0.0f, -0.12f }, 0.05f, gold);
        return;
    }
    gui.DrawText2D(Current == State::Won ? "YOU WIN!" : "GAME OVER", { 0.0f, 0.12f }, 0.14f,
        Current == State::Won ? gold : Color{ 1.0f, 0.4f, 0.4f, 1.0f });
    gui.DrawText2D("SCORE " + std::to_string(Score) + "  BEST " + std::to_string(Best),
        { 0.0f, -0.06f }, 0.05f, white);
    gui.DrawText2D("R OR ENTER TO RETRY - ESC FOR MENU", { 0.0f, -0.20f }, 0.04f, gold);
}

JEVAING_BEHAVIOUR(GameManager)
