#pragma once

#include <string>

namespace Jevaing::Internal
{
    // Headless checks for the Unity-style gameplay layer: Behaviour lifecycle,
    // Instantiate/Destroy, SetActive, prefabs, tags, Invoke, physics callbacks,
    // scene serialization of the new components, PlayerPrefs, audio decoding,
    // Mathf/Random, virtual input and Time.
    bool GameplayApiTest(std::string& error);
}
