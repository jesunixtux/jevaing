#pragma once

#include <string>
#include "Entity.h"

namespace Jevaing
{
    class Scene;
    using ScriptUpdate = void (*)(Scene&, EntityId, double);

    // The game registers compiled C++ callbacks under their project-relative source path.
    void RegisterScript(const std::string& path, ScriptUpdate update);
    ScriptUpdate FindScript(const std::string& path);
}
