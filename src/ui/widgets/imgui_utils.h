#pragma once

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>

#include "gradient/gradient_types.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "rendering/svg_icon_cache.h"

namespace ui::imgui_utils {

constexpr ImVec4 toImVec4(const gradient::Color4& c) noexcept
{
    return ImVec4{c.r, c.g, c.b, c.a};
}

constexpr gradient::Color4 toColor4(const ImVec4& c) noexcept
{
    return gradient::Color4{c.x, c.y, c.z, c.w};
}

// 次に配置する要素の位置を指定する
// https://github.com/ocornut/imgui/discussions/3862#discussioncomment-422097
inline void alignForWidth(float width, float alignment = 0.5f)
{
    float avail = ImGui::GetContentRegionAvail().x;
    float off   = (avail - width) * alignment;
    if (off > 0.0f)
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + off);
}

// スピンコントロール
// https://github.com/ocornut/imgui/issues/2649#issue-464385323
inline bool spinScalar(const char* label, ImGuiDataType data_type, void* p_data, const void* p_step, const void* p_step_fast, const char* format, ImGuiInputTextFlags flags)
{
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems)
        return false;

    ImGuiContext& g   = *GImGui;
    ImGuiStyle& style = g.Style;
    IM_ASSERT((flags & ImGuiInputTextFlags_EnterReturnsTrue) == 0);

    if (format == nullptr)
        format = ImGui::DataTypeGetInfo(data_type)->PrintFmt;

    void* p_data_default = (g.NextItemData.HasFlags & ImGuiNextItemDataFlags_HasRefVal) ? &g.NextItemData.RefVal : &g.DataTypeZeroValue;

    char buf[64];
    if ((flags & ImGuiInputTextFlags_DisplayEmptyRefVal) && ImGui::DataTypeCompare(data_type, p_data, p_data_default) == 0)
        buf[0] = 0;
    else
        ImGui::DataTypeFormatString(buf, IM_ARRAYSIZE(buf), data_type, p_data, format);

    g.NextItemData.ItemFlagsSet |= ImGuiItemFlags_NoMarkEdited;
    flags |= ImGuiInputTextFlags_AutoSelectAll | static_cast<ImGuiInputTextFlags>(ImGuiInputTextFlags_LocalizeDecimalPoint);

    bool value_changed = false;
    if (p_step == nullptr) {
        if (ImGui::InputText(label, buf, IM_ARRAYSIZE(buf), flags))
            value_changed = ImGui::DataTypeApplyFromText(buf, data_type, p_data, format, (flags & ImGuiInputTextFlags_ParseEmptyRefVal) ? p_data_default : nullptr);
    } else {
        const float button_size = ImGui::GetFrameHeight();

        ImGui::BeginGroup();
        ImGui::PushID(label);
        ImGui::SetNextItemWidth(ImMax(1.0f, ImGui::CalcItemWidth() - (button_size + style.ItemInnerSpacing.x) * 2));
        if (ImGui::InputText("", buf, IM_ARRAYSIZE(buf), flags))
            value_changed = ImGui::DataTypeApplyFromText(buf, data_type, p_data, format, (flags & ImGuiInputTextFlags_ParseEmptyRefVal) ? p_data_default : nullptr);
        IMGUI_TEST_ENGINE_ITEM_INFO(g.LastItemData.ID, label, g.LastItemData.StatusFlags | ImGuiItemStatusFlags_Inputable);

        const ImVec2 backup_frame_padding = style.FramePadding;
        style.FramePadding.x              = style.FramePadding.y;
        if (flags & ImGuiInputTextFlags_ReadOnly)
            ImGui::BeginDisabled();
        ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
        ImGui::SameLine(0.0f, 0.0f);

        float frame_height  = ImGui::GetFrameHeight();
        float arrow_size    = frame_height * 0.5f;
        float arrow_spacing = 0.0f;

        ImGui::BeginGroup();
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{g.Style.ItemSpacing.x, arrow_spacing});

        float org_font_size                      = ImGui::GetDrawListSharedData()->FontSize;
        ImGui::GetDrawListSharedData()->FontSize = arrow_size;

        if (ImGui::ArrowButtonEx("+", ImGuiDir_Up, ImVec2(arrow_size, arrow_size))) {
            ImGui::DataTypeApplyOp(data_type, '+', p_data, p_data, g.IO.KeyCtrl && p_step_fast ? p_step_fast : p_step);
            value_changed = true;
        }

        if (ImGui::ArrowButtonEx("-", ImGuiDir_Down, ImVec2(arrow_size, arrow_size))) {
            ImGui::DataTypeApplyOp(data_type, '-', p_data, p_data, g.IO.KeyCtrl && p_step_fast ? p_step_fast : p_step);
            value_changed = true;
        }

        ImGui::PopItemFlag();
        if (flags & ImGuiInputTextFlags_ReadOnly)
            ImGui::EndDisabled();

        ImGui::GetDrawListSharedData()->FontSize = org_font_size;

        ImGui::PopStyleVar(1);
        ImGui::EndGroup();

        const char* label_end = ImGui::FindRenderedTextEnd(label);
        if (label != label_end) {
            ImGui::SameLine(0, style.ItemInnerSpacing.x);
            ImGui::TextEx(label, label_end);
        }
        style.FramePadding = backup_frame_padding;

        ImGui::PopID();
        ImGui::EndGroup();
    }

    g.LastItemData.ItemFlags &= ~ImGuiItemFlags_NoMarkEdited;
    if (value_changed)
        ImGui::MarkItemEdited(g.LastItemData.ID);

    return value_changed;
}

inline bool spinInt(const char* label, int* v, int step = 1, int step_fast = 100, ImGuiInputTextFlags flags = 0)
{
    const char* format = (flags & ImGuiInputTextFlags_CharsHexadecimal) ? "%08X" : "%d";
    return spinScalar(label, ImGuiDataType_S32, v, (step > 0 ? &step : nullptr), (step_fast > 0 ? &step_fast : nullptr), format, flags);
}

enum class ForceState : int {
    None,
    ForceOn,
    ForceOff,
};

inline bool pushToggleButton(const char* label, bool* v, ForceState* force, const ImVec2& size = ImVec2(0, 0))
{
    ForceState fs = *force;
    *force        = ForceState::None;

    if (fs == ForceState::ForceOn) *v = true;
    if (fs == ForceState::ForceOff) *v = false;

    if (*v) {
        ImVec4 active_color = ImGui::GetStyle().Colors[ImGuiCol_ButtonActive];
        ImGui::PushStyleColor(ImGuiCol_Button, active_color);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active_color);
    }

    bool pressed = ImGui::Button(label, size);

    if (*v) {
        ImGui::PopStyleColor(2);
    }
    if (pressed) {
        *v = !(*v);
    }

    return pressed;
}

inline bool squareIconButton(rendering::SvgIconCache& icons, WORD icon_id, const std::string& label)
{
    const float frame_height = ImGui::GetFrameHeight();
    const bool pressed       = ImGui::Button(label.c_str(), ImVec2(frame_height, frame_height));

    const float icon_size = std::clamp(ImGui::GetFontSize(), 1.0f, (std::max)(1.0f, frame_height - 2.0f));
    const int32_t icon_px = (std::max)(1, static_cast<int32_t>(std::lround(icon_size)));
    if (auto* srv = icons.getOrRender(icon_id, icon_px)) {
        const ImVec2 rect_min = ImGui::GetItemRectMin();
        const ImVec2 rect_max = ImGui::GetItemRectMax();
        const ImVec2 p0(std::floor((rect_min.x + rect_max.x - icon_size) * 0.5f),
                        std::floor((rect_min.y + rect_max.y - icon_size) * 0.5f));
        const ImVec2 p1(p0.x + icon_size, p0.y + icon_size);
        ImGui::GetWindowDrawList()->AddImage(
            reinterpret_cast<ImTextureID>(srv), p0, p1, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), ImGui::GetColorU32(ImGuiCol_Text));
    }

    return pressed;
}

inline void helpMarker(rendering::SvgIconCache& icons, WORD icon_id, const char* desc)
{
    const float icon_size   = (std::max)(1.0f, ImGui::GetFontSize());
    const float line_height = ImGui::GetTextLineHeight();
    const int32_t icon_px   = (std::max)(1, static_cast<int32_t>(std::lround(icon_size)));

    ImGui::Dummy(ImVec2(icon_size, line_height));
    if (auto* srv = icons.getOrRender(icon_id, icon_px)) {
        const ImVec2 rect_min = ImGui::GetItemRectMin();
        const ImVec2 rect_max = ImGui::GetItemRectMax();
        const ImVec2 p0(rect_min.x, std::floor((rect_min.y + rect_max.y - icon_size) * 0.5f));
        const ImVec2 p1(p0.x + icon_size, p0.y + icon_size);
        ImGui::GetWindowDrawList()->AddImage(
            reinterpret_cast<ImTextureID>(srv), p0, p1, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), ImGui::GetColorU32(ImGuiCol_TextDisabled));
    }

    if (ImGui::BeginItemTooltip()) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
        ImGui::TextUnformatted(desc);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

inline bool iconSelectable(rendering::SvgIconCache& icons,
                           std::initializer_list<WORD> icon_ids,
                           const char* text,
                           const char* id_label,
                           bool selected              = false,
                           ImGuiSelectableFlags flags = 0)
{
    const bool clicked    = ImGui::Selectable(id_label, selected, flags);
    const ImVec2 rect_min = ImGui::GetItemRectMin();
    const ImVec2 rect_max = ImGui::GetItemRectMax();

    const float icon_size  = (std::max)(1.0f, ImGui::GetFontSize());
    const int32_t icon_px  = (std::max)(1, static_cast<int32_t>(std::lround(icon_size)));
    const float gap        = ImGui::GetStyle().ItemInnerSpacing.x;
    const float center_y   = (rect_min.y + rect_max.y) * 0.5f;
    const ImU32 text_color = ImGui::GetColorU32(ImGuiCol_Text);
    ImDrawList* draw_list  = ImGui::GetWindowDrawList();

    float x = rect_min.x;
    for (WORD icon_id : icon_ids) {
        if (auto* srv = icons.getOrRender(icon_id, icon_px)) {
            const ImVec2 p0(std::floor(x), std::floor(center_y - icon_size * 0.5f));
            const ImVec2 p1(p0.x + icon_size, p0.y + icon_size);
            draw_list->AddImage(reinterpret_cast<ImTextureID>(srv), p0, p1, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), text_color);
        }
        x += icon_size + gap;
    }

    const float text_y = std::floor(center_y - ImGui::GetTextLineHeight() * 0.5f);
    draw_list->AddText(ImVec2(x, text_y), text_color, text);
    return clicked;
}

inline void drawSvgIconAlignedToFrame(rendering::SvgIconCache& icons, WORD icon_id, ImGuiCol color_idx = ImGuiCol_Text)
{
    const float frame_height = ImGui::GetFrameHeight();
    const float icon_size    = (std::max)(1.0f, ImGui::GetFontSize());
    const int32_t icon_px    = (std::max)(1, static_cast<int32_t>(std::lround(icon_size)));

    ImGui::Dummy(ImVec2(icon_size, frame_height));
    if (auto* srv = icons.getOrRender(icon_id, icon_px)) {
        const ImVec2 rect_min = ImGui::GetItemRectMin();
        const ImVec2 rect_max = ImGui::GetItemRectMax();
        const ImVec2 p0(rect_min.x, std::floor((rect_min.y + rect_max.y - icon_size) * 0.5f));
        const ImVec2 p1(p0.x + icon_size, p0.y + icon_size);
        ImGui::GetWindowDrawList()->AddImage(
            reinterpret_cast<ImTextureID>(srv), p0, p1, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), ImGui::GetColorU32(color_idx));
    }
}

}  // namespace ui::imgui_utils
