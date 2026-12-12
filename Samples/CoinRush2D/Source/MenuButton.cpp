#include <Jevaing/Jevaing.h>

#include <string>

using namespace Jevaing;

// Shared by the menu buttons. The entity name decides what the button does.
class MenuButton : public Behaviour
{
public:
    void OnClick() override
    {
        Audio::Play("Audio/click.wav", 0.7f);
        if (gameObject.GetName() == "QuitButton") Application::Quit();
        else SceneManager::LoadScene("game");
    }

    void Update(float) override
    {
        // Keyboard shortcuts work too (only the Play button listens).
        if (gameObject.GetName() == "PlayButton" && Input::GetButtonDown("Submit"))
            OnClick();
        if (gameObject.GetName() == "QuitButton" && Input::GetButtonDown("Cancel"))
            Application::Quit();
    }

    void OnGUI(Graphics2D& gui) override
    {
        if (gameObject.GetName() != "PlayButton") return;
        const int best = PlayerPrefs::GetInt("BestScore", 0);
        gui.DrawText2D("BEST SCORE " + std::to_string(best), { 0.0f, -0.62f }, 0.05f,
            { 1.0f, 0.85f, 0.25f, 1.0f });
        gui.DrawText2D("ENTER TO PLAY - ESC TO QUIT", { 0.0f, -0.75f }, 0.035f,
            { 0.7f, 0.8f, 0.9f, 1.0f });
    }
};

JEVAING_BEHAVIOUR(MenuButton)
