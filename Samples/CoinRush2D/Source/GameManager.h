#pragma once

#include <Jevaing/Jevaing.h>

// Keeps score and lives, spawns coins and enemies, draws the HUD.
// Other scripts find it with FindObjectOfType<GameManager>().
class GameManager : public Jevaing::Behaviour
{
public:
    enum class State { Playing, Paused, Won, Lost };

    static constexpr int Goal = 15;
    static constexpr int MaxCoins = 6;
    static constexpr int MaxEnemies = 6;

    int Score = 0;
    int Lives = 3;
    int Best = 0;
    State Current = State::Playing;

    void Start() override;
    void Update(float deltaTime) override;
    void OnGUI(Jevaing::Graphics2D& gui) override;
    void OnDestroy() override;

    void AddCoin();
    void PlayerHit();
    bool IsPlaying() const { return Current == State::Playing; }

private:
    void SpawnCoin();
    void SpawnEnemy();
    void Finish(State result);
    Jevaing::Vec2 RandomPointAwayFromPlayer(float minimumDistance) const;
};
