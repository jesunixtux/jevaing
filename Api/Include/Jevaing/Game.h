#pragma once

#include <string>

#include "Graphics2D.h"
#include "Graphics3D.h"

namespace Jevaing
{
    struct GameConfig
    {
        std::string Title = "Jevaing";
        int Width = 1280;
        int Height = 720;
        // Close the window when Escape is pressed. Unity games do not do this;
        // RunProject sets it to false so Escape can be used for pause menus.
        bool QuitOnEscape = true;
        // Window behaviour (0.0.15 Project Settings). RunProject fills these
        // in from jevaing.project when left at their defaults, the same way
        // it fills in Title; set them explicitly here to override the project.
        bool Fullscreen = false;
        bool Resizable = true;
        // Path to a .ico/.png file (resolved like other project assets) used
        // as the window/taskbar icon. Empty keeps the engine's default icon.
        std::string IconPath;
    };

    class Game
    {
    public:
        virtual ~Game() = default;

        virtual void OnStart()
        {
        }

        virtual void OnUpdate(double)
        {
        }

        virtual void OnRender(Graphics2D&)
        {
        }

        virtual void OnRender(Graphics3D&)
        {
        }

        virtual void OnResize(int, int)
        {
        }

        virtual void OnStop()
        {
        }
    };
}
