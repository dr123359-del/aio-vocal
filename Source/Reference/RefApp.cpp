// AIO Reference: aplikacja (okno) porównująca miks z utworem referencyjnym
#include "RefComponent.h"

class AIOReferenceApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "AIO Reference"; }
    const juce::String getApplicationVersion() override { return "1.0.0"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String& commandLine) override
    {
        window = std::make_unique<MainWindow>();
        // pliki podane przy starcie (np. przeciągnięte na ikonę .exe)
        auto args = juce::StringArray::fromTokens (commandLine, true);
        int slot = 0;
        for (auto a : args)
        {
            const juce::File f (a.unquoted());
            if (f.existsAsFile() && slot < 2)
                if (auto* c = dynamic_cast<RefComponent*> (window->getContentComponent())) c->load (slot++, f);
        }
    }

    void shutdown() override { window = nullptr; }
    void systemRequestedQuit() override { quit(); }

private:
    struct MainWindow : juce::DocumentWindow
    {
        MainWindow() : DocumentWindow ("AIO Reference", juce::Colour (0xff050505), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new RefComponent(), true);
            setResizable (false, false);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (AIOReferenceApp)
