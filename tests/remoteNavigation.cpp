// Keep assertions enabled in Release builds.
#undef NDEBUG
#include <cassert>
#include "gui/gui2_canvas.h"
#include "gui/gui2_button.h"
#include "gui/gui2_togglebutton.h"
#include "gui/gui2_listbox.h"
#include "gui/gui2_overlay.h"
#include "gui/gui2_textentry.h"
#include "gui/theme.h"
#include "resources.h"
#include "soundManager.h"

using Input = sp::TextInputEvent;

class TextEntry : public GuiTextEntry
{
public:
    int opened = 0;
    TextEntry(GuiContainer* owner) : GuiTextEntry(owner, "IP", "old address") {}
    void onFocusGained() override { ++opened; }
};

int main(int, char**)
{
    new DirectoryResourceProvider("resources");
    assert(GuiTheme::loadTheme("default", "gui/default.theme.txt"));
    SoundManager sound;
    soundManager = &sound;

    // Directional navigation skips disabled controls and hidden ancestors.
    auto canvas = std::make_unique<GuiCanvas>();
    canvas->enableRemoteNavigation("START_CLIENT", "BACK");
    int connected = 0, backed = 0;
    (new GuiButton(canvas.get(), "START_CLIENT", "Connect", [&] { ++connected; }))
        ->setPosition(20, 20)->setSize(200, 50);
    (new GuiButton(canvas.get(), "DISABLED", "", [] { assert(false); }))
        ->setPosition(20, 80)->setSize(200, 50)->disable();
    auto hidden = new GuiElement(canvas.get(), "");
    hidden->setSize(800, 600)->hide();
    (new GuiButton(hidden, "HIDDEN", "", [] { assert(false); }))
        ->setPosition(20, 100)->setSize(200, 50);
    (new GuiButton(canvas.get(), "BACK", "Back", [&] { ++backed; }))
        ->setPosition(20, 160)->setSize(200, 50);
    // New canvases can see the event that created them; ignore input until laid out.
    canvas->onTextInput(Input::Return);
    assert(connected == 0 && backed == 0);
    canvas->updateLayout({0, 0, 800, 600});
    canvas->onTextInput(Input::Return);
    assert(connected == 1);
    canvas->onTextInput(Input::Down);
    canvas->onTextInput(Input::Return);
    assert(backed == 1);
    canvas->onTextInput(Input::Up);
    canvas->remoteBack();
    assert(backed == 2 && connected == 1);

    // An overlay captures navigation, including Back. Toggling main screen enables Ready.
    auto modal = new GuiOverlay(canvas.get(), "STATIONS", {0, 0, 0, 64});
    int ready = 0;
    auto ready_button = new GuiButton(modal, "READY", "Ready", [&] { ++ready; });
    ready_button->setPosition(320, 160)->setSize(200, 50)->disable();
    (new GuiToggleButton(modal, "MAIN_SCREEN", "Main screen", [&](bool value) {
        ready_button->setEnable(value);
    }))->setPosition(320, 20)->setSize(200, 50);
    (new GuiButton(modal, "CANCEL", "Cancel", [&] { modal->hide(); }))
        ->setPosition(20, 160)->setSize(200, 50);
    canvas->updateLayout({0, 0, 800, 600});
    canvas->onTextInput(Input::Return);
    assert(ready_button->isEnabled());
    canvas->onTextInput(Input::Down);
    canvas->onTextInput(Input::Return);
    assert(ready == 1 && connected == 1);
    canvas->remoteBack();
    assert(!modal->isVisible() && backed == 2);
    canvas->onTextInput(Input::Return);
    assert(connected == 2);

    // Destroyed targets must never receive another activation.
    for (auto child : canvas->children)
        if (child->getID() == "START_CLIENT") child->destroy();
    canvas->onTextInput(Input::Return);
    assert(backed == 3 && connected == 2);

    // Browse a long list without invoking callbacks; Select commits exactly one row.
    auto lists = std::make_unique<GuiCanvas>();
    lists->enableRemoteNavigation("SHIPS", "BACK");
    int selected = -1, selections = 0;
    auto list = new GuiListbox(lists.get(), "SHIPS", [&](int index, string value) {
        selected = index;
        assert(value == string(index));
        ++selections;
    });
    for (int i = 0; i < 20; ++i) list->addEntry(string(i), string(i));
    list->setPosition(20, 20)->setSize(200, 100);
    (new GuiButton(lists.get(), "BACK", "Back", [&] { ++backed; }))
        ->setPosition(20, 160)->setSize(200, 50);
    lists->updateLayout({0, 0, 800, 600});
    for (int i = 0; i < 19; ++i) lists->onTextInput(Input::Down);
    assert(selections == 0 && list->getSelectionIndex() == -1);
    auto row = list->getRemoteSelectionRect();
    assert(row.position.y >= 20 && row.position.y + row.size.y <= 120);
    lists->onTextInput(Input::Return);
    assert(selected == 19 && selections == 1);
    lists->onTextInput(Input::Down);
    lists->onTextInput(Input::Return);
    assert(backed == 4);
    lists->onTextInput(Input::Up);
    list->clear();
    lists->onTextInput(Input::Return);
    assert(backed == 5 && selections == 1);

    // Highlighting a field must not open the keyboard. Select opens it and replaces existing text.
    auto text_canvas = std::make_unique<GuiCanvas>();
    text_canvas->enableRemoteNavigation("IP");
    auto entry = new TextEntry(text_canvas.get());
    entry->setPosition(20, 20)->setSize(200, 50);
    int submitted = 0;
    entry->enterCallback([&](string text) { assert(text == "192.168.1.10:35666"); ++submitted; });
    text_canvas->updateLayout({0, 0, 800, 600});
    text_canvas->onTextInput(Input::Left);
    assert(entry->opened == 0);
    text_canvas->onTextInput(Input::Return);
    assert(entry->opened == 1);
    text_canvas->onTextInput(string("192.168.1.10:35666"));
    text_canvas->onTextInput(Input::Return);
    assert(submitted == 1 && entry->opened == 1);

    // Ordinary desktop canvases retain their pointer-only behavior.
    auto desktop = std::make_unique<GuiCanvas>();
    (new GuiButton(desktop.get(), "", "", [] { assert(false); }))->setSize(100, 50);
    desktop->updateLayout({0, 0, 800, 600});
    desktop->onTextInput(Input::Return);
}
