#include "ui/theme/aviutl2_theme.h"

#include "imgui.h"

namespace ui {

void applyAviutl2Theme(const aviutl2::ConfigService& config)
{
    auto aulColor2imVec4 = [&config](const char* name) -> ImVec4 {
        auto rgb                = config.getColorCode(name);
        constexpr float inv_255 = 1.0f / 255.0f;
        float r                 = static_cast<float>((rgb >> 16) & 0xFF) * inv_255;
        float g                 = static_cast<float>((rgb >> 8) & 0xFF) * inv_255;
        float b                 = static_cast<float>(rgb & 0xFF) * inv_255;
        return {r, g, b, 1.0f};
    };

    ImGuiStyle& style = ImGui::GetStyle();

    // テキスト
    style.Colors[ImGuiCol_Text]         = aulColor2imVec4("Text");
    style.Colors[ImGuiCol_TextDisabled] = aulColor2imVec4("TextDisable");
    // ウィンドウ
    style.Colors[ImGuiCol_WindowBg] = aulColor2imVec4("Grouping");
    style.Colors[ImGuiCol_ChildBg]  = aulColor2imVec4("Grouping");
    style.Colors[ImGuiCol_PopupBg]  = aulColor2imVec4("Grouping");
    // 境界線
    style.Colors[ImGuiCol_Border]       = aulColor2imVec4("Border");
    style.Colors[ImGuiCol_BorderShadow] = aulColor2imVec4("Border");
    // フレーム
    style.Colors[ImGuiCol_FrameBg]        = aulColor2imVec4("ButtonBody");
    style.Colors[ImGuiCol_FrameBgHovered] = aulColor2imVec4("ButtonBodyHover");
    style.Colors[ImGuiCol_FrameBgActive]  = aulColor2imVec4("ButtonBodySelect");
    // タイトルバー
    style.Colors[ImGuiCol_TitleBg]          = aulColor2imVec4("Background");
    style.Colors[ImGuiCol_TitleBgActive]    = aulColor2imVec4("Background");
    style.Colors[ImGuiCol_TitleBgCollapsed] = aulColor2imVec4("Background");
    // メニューバー
    style.Colors[ImGuiCol_MenuBarBg] = aulColor2imVec4("GroupingHover");
    // スクロールバー
    style.Colors[ImGuiCol_ScrollbarBg]          = aulColor2imVec4("Background");
    style.Colors[ImGuiCol_ScrollbarGrab]        = aulColor2imVec4("ButtonBody");
    style.Colors[ImGuiCol_ScrollbarGrabHovered] = aulColor2imVec4("ButtonBodyHover");
    style.Colors[ImGuiCol_ScrollbarGrabActive]  = aulColor2imVec4("ButtonBodyPress");
    // チェックボックス
    style.Colors[ImGuiCol_CheckMark]          = aulColor2imVec4("Text");
    style.Colors[ImGuiCol_CheckboxSelectedBg] = aulColor2imVec4("ButtonBody");
    // スライダー
    style.Colors[ImGuiCol_SliderGrab]       = aulColor2imVec4("SliderCursor");
    style.Colors[ImGuiCol_SliderGrabActive] = aulColor2imVec4("SliderCursor");
    // ボタン
    style.Colors[ImGuiCol_Button]        = aulColor2imVec4("ButtonBody");
    style.Colors[ImGuiCol_ButtonHovered] = aulColor2imVec4("ButtonBodyHover");
    style.Colors[ImGuiCol_ButtonActive]  = aulColor2imVec4("ButtonBodyPress");
    // コンボボックス
    style.Colors[ImGuiCol_Header]        = aulColor2imVec4("ButtonBodySelect");
    style.Colors[ImGuiCol_HeaderHovered] = aulColor2imVec4("ButtonBodySelect");
    style.Colors[ImGuiCol_HeaderActive]  = aulColor2imVec4("ButtonBodySelect");
    // セパレーター
    style.Colors[ImGuiCol_Separator]        = aulColor2imVec4("Border");
    style.Colors[ImGuiCol_SeparatorHovered] = aulColor2imVec4("Border");
    style.Colors[ImGuiCol_SeparatorActive]  = aulColor2imVec4("BorderFocus");
    // リサイズグリップ
    style.Colors[ImGuiCol_ResizeGrip]        = aulColor2imVec4("Border");
    style.Colors[ImGuiCol_ResizeGripHovered] = aulColor2imVec4("Border");
    style.Colors[ImGuiCol_ResizeGripActive]  = aulColor2imVec4("BorderFocus");
    // テキストカーソル
    style.Colors[ImGuiCol_InputTextCursor] = aulColor2imVec4("Text");
    // タブ
    style.Colors[ImGuiCol_TabHovered]                = aulColor2imVec4("ButtonBodySelect");
    style.Colors[ImGuiCol_Tab]                       = aulColor2imVec4("Grouping");
    style.Colors[ImGuiCol_TabSelected]               = aulColor2imVec4("GroupingSelect");
    style.Colors[ImGuiCol_TabSelectedOverline]       = aulColor2imVec4("BorderFocus");
    style.Colors[ImGuiCol_TabDimmed]                 = aulColor2imVec4("GroupingHover");
    style.Colors[ImGuiCol_TabDimmedSelected]         = aulColor2imVec4("GroupingSelect");
    style.Colors[ImGuiCol_TabDimmedSelectedOverline] = aulColor2imVec4("GroupingSelect");
    // テキストリンク・選択
    style.Colors[ImGuiCol_TextLink]       = aulColor2imVec4("BorderFocus");
    style.Colors[ImGuiCol_TextSelectedBg] = aulColor2imVec4("TextSelect");
    // ドラッグ&ドロップ時の枠線
    style.Colors[ImGuiCol_DragDropTarget] = aulColor2imVec4("BorderFocus");
}

}  // namespace ui
