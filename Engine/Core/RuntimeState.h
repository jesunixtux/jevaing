#pragma once

namespace Jevaing::Internal::RuntimeState
{
    // Called by the application loop once per frame with the raw timer delta.
    void BeginFrame(double rawDeltaTime);
    void SetScreenSize(int width, int height);
    // Clears time, quit request and frame counters before a new run.
    void Reset();
}
