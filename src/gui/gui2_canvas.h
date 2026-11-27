#ifndef GUI2_CANVAS_H
#define GUI2_CANVAS_H

#include "Renderable.h"
#include "gui2_container.h"


class GuiLayout;
class GuiCanvas : public Renderable, public GuiContainer
{
private:
    GuiElement* click_element;
    GuiElement* focus_element;
    glm::vec2 mouse_position{0,0};
    bool enable_debug_rendering;
    bool remote_navigation = false;
    bool remote_editing = false;
    bool remote_rendered = false;
    GuiElement* remote_element = nullptr;
    string remote_initial_id;
    string remote_back_id;
public:
    GuiCanvas(RenderLayer* renderLayer=nullptr);
    virtual ~GuiCanvas();

    virtual void render(sp::RenderTarget& window) override;
    virtual bool onPointerMove(glm::vec2 position, sp::io::Pointer::ID id) override;
    virtual void onPointerLeave(sp::io::Pointer::ID id) override;
    virtual bool onPointerDown(sp::io::Pointer::Button button, glm::vec2 position, sp::io::Pointer::ID id) override;
    virtual void onPointerDrag(glm::vec2 position, sp::io::Pointer::ID id) override;
    virtual void onPointerUp(glm::vec2 position, sp::io::Pointer::ID id) override;
    virtual void onMouseWheelScroll(glm::vec2 position, float value) override;
    virtual void onTextInput(const string& text) override;
    virtual void onTextInput(sp::TextInputEvent e) override;

    void focus(GuiElement* element);
    //Called when an element is destroyed in this tree. Recursive tests if the given element or any of it's children currently has focus, and unsets that focus.
    void unfocusElementTree(GuiElement* element);

    void enableRemoteNavigation(const string& initial_id, const string& back_id = "");
    void remoteBack();

private:
    void runUpdates(GuiContainer* parent);
    std::vector<GuiElement*> remoteCandidates();
    void updateRemoteSelection(const std::vector<GuiElement*>& candidates);
    void activateRemoteSelection();
    bool remoteInput(sp::TextInputEvent e);
};

#endif//GUI2_CANVAS_H
