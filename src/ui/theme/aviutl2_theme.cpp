#include "ui/theme/aviutl2_theme.h"

#include "imgui.h"

namespace ui {

void applyAviutl2Theme(const aviutl2::ConfigService& config)
{
    auto& style      = ImGui::GetStyle();

    constexpr struct {
        ImGuiCol color;
        const char* key;
    } colors[] = {
        {ImGuiCol_Text, "Text"},
        {ImGuiCol_TextDisabled, "TextDisable"},
        {ImGuiCol_WindowBg, "Grouping"},
        {ImGuiCol_ChildBg, "Grouping"},
        {ImGuiCol_PopupBg, "Background"},
        {ImGuiCol_Border, "Border"},
        {ImGuiCol_BorderShadow, "Border"},
        {ImGuiCol_FrameBg, "ButtonBody"},
        {ImGuiCol_FrameBgHovered, "ButtonBodyHover"},
        {ImGuiCol_FrameBgActive, "ButtonBodySelect"},
        {ImGuiCol_TitleBg, "Background"},
        {ImGuiCol_TitleBgActive, "Background"},
        {ImGuiCol_TitleBgCollapsed, "Background"},
        {ImGuiCol_MenuBarBg, "GroupingHover"},
        {ImGuiCol_ScrollbarBg, "Background"},
        {ImGuiCol_ScrollbarGrab, "ButtonBody"},
        {ImGuiCol_ScrollbarGrabHovered, "ButtonBodyHover"},
        {ImGuiCol_ScrollbarGrabActive, "ButtonBodyPress"},
        {ImGuiCol_CheckMark, "Text"},
        {ImGuiCol_CheckboxSelectedBg, "ButtonBody"},
        {ImGuiCol_SliderGrab, "SliderCursor"},
        {ImGuiCol_SliderGrabActive, "SliderCursor"},
        {ImGuiCol_Button, "ButtonBody"},
        {ImGuiCol_ButtonHovered, "ButtonBodyHover"},
        {ImGuiCol_ButtonActive, "ButtonBodyPress"},
        {ImGuiCol_Header, "ButtonBodySelect"},
        {ImGuiCol_HeaderHovered, "ButtonBodyHover"},
        {ImGuiCol_HeaderActive, "ButtonBodySelect"},
        {ImGuiCol_Separator, "Border"},
        {ImGuiCol_SeparatorHovered, "Border"},
        {ImGuiCol_SeparatorActive, "BorderFocus"},
        {ImGuiCol_ResizeGrip, "Border"},
        {ImGuiCol_ResizeGripHovered, "Border"},
        {ImGuiCol_ResizeGripActive, "BorderFocus"},
        {ImGuiCol_InputTextCursor, "Text"},
        {ImGuiCol_TabHovered, "GroupingHover"},
        {ImGuiCol_Tab, "Grouping"},
        {ImGuiCol_TabSelected, "GroupingSelect"},
        {ImGuiCol_TabSelectedOverline, "BorderFocus"},
        {ImGuiCol_TabDimmed, "GroupingHover"},
        {ImGuiCol_TabDimmedSelected, "GroupingSelect"},
        {ImGuiCol_TabDimmedSelectedOverline, "GroupingSelect"},
        {ImGuiCol_TextSelectedBg, "BorderFocus"},
        {ImGuiCol_DragDropTarget, "BorderFocus"},
    };
    constexpr float channel_scale = 1.0f / 255.0f;
    for (const auto& entry : colors) {
        const unsigned rgb        = static_cast<unsigned>(config.getColorCode(entry.key));
        style.Colors[entry.color] = ImVec4(((rgb >> 16) & 0xff) * channel_scale, ((rgb >> 8) & 0xff) * channel_scale,
                                           (rgb & 0xff) * channel_scale, 1.0f);
    }
}

}  // namespace ui
