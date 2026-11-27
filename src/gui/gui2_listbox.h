#pragma once

#include "gui2_entrylist.h"

class GuiScrollbar;

class GuiListbox : public GuiEntryList
{
    int remote_index = -1;
protected:
    float text_size;
    float button_height;
    sp::Alignment text_alignment;
    GuiScrollbar* scroll;
    sp::Rect last_rect;

    const GuiThemeStyle* back_style;
    const GuiThemeStyle* front_style;
    const GuiThemeStyle* back_selected_style;
    const GuiThemeStyle* front_selected_style;
public:
    GuiListbox(GuiContainer* owner, string id, func_t func);

    GuiListbox* setTextSize(float size);
    GuiListbox* setButtonHeight(float height);

    GuiListbox* scrollTo(int index);
    bool moveRemoteSelection(int direction);
    void activateRemoteSelection();
    sp::Rect getRemoteSelectionRect() const;

    virtual void onDraw(sp::RenderTarget& renderer) override;
    virtual bool onMouseDown(sp::io::Pointer::Button button, glm::vec2 position, sp::io::Pointer::ID id) override;
    virtual void onMouseUp(glm::vec2 position, sp::io::Pointer::ID id) override;
    virtual bool onMouseWheelScroll(glm::vec2 position, float value) override;
};
