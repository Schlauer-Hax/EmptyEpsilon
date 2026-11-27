#include "gui2_canvas.h"
#include "gui2_element.h"
#include "theme.h"
#include "gui2_button.h"
#include "gui2_listbox.h"
#include "gui2_overlay.h"
#include "gui2_textentry.h"
#ifdef DEBUG
#include "engine.h"
#include "gui/mouseRenderer.h"
#endif

GuiCanvas::GuiCanvas(RenderLayer* renderLayer)
: Renderable(renderLayer), click_element(nullptr), focus_element(nullptr)
{
    enable_debug_rendering = false;
    theme = GuiTheme::getCurrentTheme();
}

//due to a suspected compiler bug this deconstructor needs to be explicitly defined
GuiCanvas::~GuiCanvas()
{
}

void GuiCanvas::render(sp::RenderTarget& renderer)
{
    auto window_size = renderer.getVirtualSize();
    sp::Rect window_rect(0, 0, window_size.x, window_size.y);

    runUpdates(this);
    updateLayout(window_rect);
    if (remote_navigation)
    {
        // Keep the keyboard's dismissal press from also activating a menu item.
        bool was_editing = remote_editing;
        if (remote_editing && !SDL_IsScreenKeyboardShown(SDL_GetKeyboardFocus()))
        {
            focus(nullptr);
            remote_editing = false;
        }
        updateRemoteSelection(remoteCandidates());
        // A screen opened by Back must not process that same press again.
        if (remote_rendered && !was_editing && keys.escape.getDown())
        {
            remoteBack();
            updateRemoteSelection(remoteCandidates());
        }
        remote_rendered = true;
    }
    drawElements(mouse_position, window_rect, renderer);
    if (remote_navigation && remote_element && !remote_editing)
    {
        auto bounds = remote_element->getRect();
        if (auto list = dynamic_cast<GuiListbox*>(remote_element))
            bounds = list->getRemoteSelectionRect();
        for (int n = 1; n <= 3; ++n)
            renderer.outlineRect(sp::Rect(bounds.position - glm::vec2(n), bounds.size + glm::vec2(n * 2)), {255, 220, 80, 255});
    }

    if (enable_debug_rendering)
    {
        drawDebugElements(window_rect, renderer);
    }
}

bool GuiCanvas::onPointerMove(glm::vec2 position, sp::io::Pointer::ID id)
{
    mouse_position = position;
    return false;
}

void GuiCanvas::onPointerLeave(sp::io::Pointer::ID id)
{
    mouse_position = {-100, -100};
}

bool GuiCanvas::onPointerDown(sp::io::Pointer::Button button, glm::vec2 position, sp::io::Pointer::ID id)
{
#ifdef EE_TVOS
    // The remote touch surface also emits pointer events at unrelated screen coordinates.
    if (remote_navigation)
        return true;
#endif
    mouse_position = position;
    click_element = getClickElement(button, position, id);
    focus(click_element);
    return click_element != nullptr;
}

void GuiCanvas::onPointerDrag(glm::vec2 position, sp::io::Pointer::ID id)
{
    mouse_position = position;
    if (click_element)
        click_element->onMouseDrag(position, id);
}

void GuiCanvas::onPointerUp(glm::vec2 position, sp::io::Pointer::ID id)
{
    mouse_position = position;
    if (click_element)
    {
        click_element->onMouseUp(position, id);
        click_element = nullptr;
    }
}

void GuiCanvas::onMouseWheelScroll(glm::vec2 position, float value)
{
    mouse_position = position;
    executeScrollOnElement(position, value);
}

void GuiCanvas::onTextInput(const string& text)
{
    if (focus_element)
        focus_element->onTextInput(text);
}

#ifdef DEBUG
static void dumpGuiTree(FILE* f, GuiContainer* c)
{
    for(GuiElement* child : c->children) {
        auto r = child->getRect();
        fprintf(f, "<div style='position:fixed;left:%fpx;top:%fpx;width:%fpx;height:%fpx;background:rgba(0,0,0,0.1);'>ID:%s", double(r.position.x), double(r.position.y), double(r.size.x), double(r.size.y), child->getID().c_str());
        fprintf(f, "<br>%s", typeid(child).name());
        fprintf(f, "<br>size=%f,%f", double(child->layout.size.x), double(child->layout.size.y));
        if (child->layout.match_content_size)
            fprintf(f, "<br>match_content_size=true");
        if (child->layout.fill_width)
            fprintf(f, "<br>fill_width=true");
        if (child->layout.fill_height)
            fprintf(f, "<br>fill_height=true");
        dumpGuiTree(f, child);
        fprintf(f, "</div>");
    }
}
#endif

void GuiCanvas::onTextInput(sp::TextInputEvent e)
{
    if (remote_navigation && !remote_editing && remoteInput(e))
        return;
#ifdef DEBUG
    if (e == sp::TextInputEvent::Cut) {
        FILE* f = fopen("ui.html", "wb");
        dumpGuiTree(f, this);
        fclose(f);
    }

    if (e == sp::TextInputEvent::Copy)
    {
        // Toggle UI debug rendering rects and labels.
        enable_debug_rendering = !enable_debug_rendering;
        // Link debug rendering behavior to MouseRenderer show_bounds.
        // This isn't a toggle because multiple GuiCanvases can fire at once.
        P<MouseRenderer> mouse_renderer = engine->getObject("mouseRenderer");
        if (mouse_renderer)
            mouse_renderer->show_bounds = enable_debug_rendering;
        else
            LOG(Debug, "No mouse renderer found on copy event");
    }
#endif
    if (focus_element)
        focus_element->onTextInput(e);
}

void GuiCanvas::focus(GuiElement* element)
{
    if (element == focus_element)
        return;

    if (focus_element)
    {
        focus_element->focus = false;
        focus_element->onFocusLost();
    }
    focus_element = element;
    if (focus_element)
    {
        focus_element->focus = true;
        focus_element->onFocusGained();
        if (remote_navigation && dynamic_cast<GuiTextEntry*>(focus_element))
        {
            remote_element = focus_element;
            remote_editing = true;
        }
    }
}

void GuiCanvas::unfocusElementTree(GuiElement* element)
{
    if (remote_element == element)
        remote_element = nullptr;
    if (focus_element == element)
        focus_element = nullptr;
    if (click_element == element)
        click_element = nullptr;
    for(GuiElement* child : element->children)
        unfocusElementTree(child);
}

void GuiCanvas::enableRemoteNavigation(const string& initial_id, const string& back_id)
{
    remote_navigation = true;
    remote_initial_id = initial_id;
    remote_back_id = back_id;
}

std::vector<GuiElement*> GuiCanvas::remoteCandidates()
{
    std::vector<GuiElement*> result;
    std::function<void(GuiContainer*)> visit = [&](GuiContainer* parent) {
        for (auto element : parent->children)
        {
            if (element->isDestroyed() || !element->isVisible() || !element->isEnabled())
                continue;
            // In these menus a populated overlay is a modal dialog; backdrops have no children.
            if (dynamic_cast<GuiOverlay*>(element) && !element->children.empty())
                result.clear();
            if (auto list = dynamic_cast<GuiListbox*>(element))
            {
                if (list->entryCount() > 0)
                    result.push_back(element);
            }
            else if (dynamic_cast<GuiButton*>(element) || dynamic_cast<GuiTextEntry*>(element))
                result.push_back(element);
            else
                visit(element);
        }
    };
    visit(this);
    result.erase(std::remove_if(result.begin(), result.end(), [&](GuiElement* element) {
        const auto& bounds = element->getRect();
        return bounds.size.x <= 0 || bounds.size.y <= 0 || !getRect().contains(element->getCenterPoint());
    }), result.end());
    return result;
}

void GuiCanvas::updateRemoteSelection(const std::vector<GuiElement*>& candidates)
{
    if (std::find(candidates.begin(), candidates.end(), remote_element) != candidates.end())
    {
        if (auto list = dynamic_cast<GuiListbox*>(remote_element))
            list->moveRemoteSelection(0);
        return;
    }
    remote_element = nullptr;
    for (auto element : candidates)
    {
        if (!remote_initial_id.empty() && element->getID() == remote_initial_id)
        {
            remote_element = element;
            break;
        }
        if (!remote_element || element->getRect().position.y < remote_element->getRect().position.y)
            remote_element = element;
    }
    if (auto list = dynamic_cast<GuiListbox*>(remote_element))
        list->moveRemoteSelection(0);
}

void GuiCanvas::activateRemoteSelection()
{
    if (auto list = dynamic_cast<GuiListbox*>(remote_element))
    {
        list->activateRemoteSelection();
    }
    else if (auto entry = dynamic_cast<GuiTextEntry*>(remote_element))
    {
        // The same entry can be selected again after the native editor was dismissed.
        if (focus_element == entry)
            entry->onFocusGained();
        else
            focus(entry);
        entry->onTextInput(sp::TextInputEvent::SelectAll);
        remote_editing = true;
    }
    else if (remote_element)
    {
        auto element = remote_element;
        auto position = element->getCenterPoint();
        focus(nullptr);
        if (element->onMouseDown(sp::io::Pointer::Button::Left, position, 0))
            element->onMouseUp(position, 0);
    }
}

bool GuiCanvas::remoteInput(sp::TextInputEvent e)
{
    glm::vec2 direction{0, 0};
    switch(e)
    {
    case sp::TextInputEvent::Up: direction.y = -1; break;
    case sp::TextInputEvent::Down: direction.y = 1; break;
    case sp::TextInputEvent::Left: direction.x = -1; break;
    case sp::TextInputEvent::Right: direction.x = 1; break;
    case sp::TextInputEvent::Return: break;
    default: return false;
    }
    auto candidates = remoteCandidates();
    updateRemoteSelection(candidates);
    if (!remote_element)
        return true;
    if (e == sp::TextInputEvent::Return)
    {
        activateRemoteSelection();
        return true;
    }
    if (auto list = dynamic_cast<GuiListbox*>(remote_element))
        if (direction.y && list->moveRemoteSelection(int(direction.y)))
            return true;

    GuiElement* next = nullptr;
    float best_score = std::numeric_limits<float>::max();
    for (auto element : candidates)
    {
        auto delta = element->getCenterPoint() - remote_element->getCenterPoint();
        float forward = glm::dot(delta, direction);
        if (forward <= 0)
            continue;
        float sideways = std::abs(delta.x * direction.y - delta.y * direction.x);
        float score = forward + sideways * 3;
        if (score < best_score)
        {
            next = element;
            best_score = score;
        }
    }
    if (next)
    {
        focus(nullptr);
        remote_element = next;
        if (auto list = dynamic_cast<GuiListbox*>(next))
            list->moveRemoteSelection(0);
    }
    return true;
}

void GuiCanvas::remoteBack()
{
    auto candidates = remoteCandidates();
    for (auto element : candidates)
    {
        const auto& id = element->getID();
        if (id == "PASSWORD_CANCEL_BUTTON" || id == "CANCEL" || (!remote_back_id.empty() && id == remote_back_id))
        {
            remote_element = element;
            activateRemoteSelection();
            return;
        }
    }
}

void GuiCanvas::runUpdates(GuiContainer* parent)
{
    for(auto it = parent->children.begin(); it != parent->children.end(); )
    {
        GuiElement* element = *it;
        if (element->destroyed)
        {
            //Find the owning cancas, as we need to remove ourselves if we are the focus or click element.
            unfocusElementTree(element);

            //Delete it from our list.
            it = parent->children.erase(it);

            // Free up the memory used by the element.
            element->owner = nullptr;
            delete element;
        }else{
            element->hover = element->rect.contains(mouse_position);
            element->hover_coordinates = mouse_position;

            element->onUpdate();
            if (element->isVisible())
                runUpdates(element);

            it++;
        }
    }
}
