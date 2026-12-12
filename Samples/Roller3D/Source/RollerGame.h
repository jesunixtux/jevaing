#pragma once

#include <Jevaing/Jevaing.h>

// Spawns the pickups in a ring, counts them and shows the HUD.
class RollerGame : public Jevaing::Behaviour
{
public:
    int PickupCount = 8;
    int Collected = 0;
    float ElapsedSeconds = 0.0f;
    bool Won = false;

    void Start() override;
    void Update(float deltaTime) override;
    void OnGUI(Jevaing::Graphics2D& gui) override;

    void Collect();
};
