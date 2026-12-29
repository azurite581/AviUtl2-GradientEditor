#include "ui/menu_bar.h"

#include <string>
#include <vector>

#include "codecs/grd_codec.h"
#include "gradient/grd_converter.h"
#include "imgui.h"
#include "platform/file_dialog.h"
#include "utils/str_conv.h"

namespace ui {
namespace {

bool importGrdFiles(const UiContext& ctx, gradient::PresetStore& preset_store)
{
    auto dialog_result = platform::openGrdFiles(ctx.host_hwnd);
    if (dialog_result.result == platform::FileDialogResult::Error) {
        if (ctx.logger) {
            ctx.logger->error(L"{}", std::get<std::wstring>(dialog_result.value));
        }
        return false;
    }
    if (dialog_result.result != platform::FileDialogResult::Okay) {
        return false;
    }

    bool imported     = false;
    const auto& paths = std::get<std::vector<std::filesystem::path>>(dialog_result.value);
    for (const auto& path : paths) {
        auto grd_data = grd::parseGRD(path);
        if (!grd_data) {
            if (ctx.logger) ctx.logger->error("{}", grd_data.error());
            continue;
        }

        auto [presets, messages] = gradient::grdToPresets(grd_data.value());
        if (ctx.logger) {
            for (const auto& msg : messages) {
                ctx.logger->log("{}", msg);
            }
        }

        const std::string file_name = str_conv::wideCharToMultiByte(path.stem().wstring());
        if (auto res = preset_store.addCategory(file_name); !res && ctx.logger) {
            ctx.logger->error("{}", res.error());
        }
        for (const auto& preset : presets) {
            if (auto res = preset_store.addPreset(preset, preset.name, file_name); !res && ctx.logger) {
                ctx.logger->error("{}", res.error());
            }
        }
        imported = true;
    }
    return imported;
}

void exportPresetsToGrd(const UiContext& ctx, const std::vector<gradient::GradientPreset>& presets, bool use_filename_as_preset_name)
{
    auto dialog_result = platform::saveGrdFile(ctx.host_hwnd);
    if (dialog_result.result == platform::FileDialogResult::Error) {
        if (ctx.logger) {
            ctx.logger->error(L"{}", std::get<std::wstring>(dialog_result.value));
        }
        return;
    }
    if (dialog_result.result != platform::FileDialogResult::Okay) {
        return;
    }

    const auto& path = std::get<std::filesystem::path>(dialog_result.value);
    auto export_list = presets;
    if (use_filename_as_preset_name && !export_list.empty()) {
        export_list[0].name = str_conv::wideCharToMultiByte(path.stem().wstring());
    }

    const auto grd_data = gradient::presetsToGrd(export_list);
    if (!grd_data) {
        if (ctx.logger) ctx.logger->error("{}", grd_data.error());
        return;
    }

    if (const auto write_res = grd::writeGRD(grd_data.value(), path); !write_res) {
        if (ctx.logger) ctx.logger->error("{}", write_res.error());
        return;
    }

    if (ctx.logger) {
        ctx.logger->log("Successfully exported GRD file: {}", path.string());
    }
}

}  // namespace

MenuBarActions renderMainMenuBar(
    const UiContext& ctx,
    gradient::PresetStore& preset_store,
    const gradient::Gradient& current_gradient,
    WindowVisibility& visibility)
{
    MenuBarActions actions{};
    const auto& cfg = *ctx.config;

    if (!ImGui::BeginMenuBar()) {
        return actions;
    }

    if (ImGui::BeginMenu(cfg.tr(L"ファイル").c_str())) {
        if (ImGui::MenuItem(cfg.tr(L"GRD ファイルを読み込む").c_str(), nullptr)) {
            actions.categories_added = importGrdFiles(ctx, preset_store);
        }

        if (ImGui::BeginMenu(cfg.tr(L"GRD ファイルを出力").c_str())) {
            if (ImGui::MenuItem(cfg.tr(L"現在のグラデーション").c_str(), nullptr)) {
                auto preset = gradient::PresetStore::gradientToPreset(current_gradient);
                exportPresetsToGrd(ctx, {std::move(preset)}, true);
            }

            if (ImGui::BeginMenu(cfg.tr(L"カテゴリー").c_str())) {
                const auto categories = preset_store.getUniqueCategories();
                for (const auto& category : categories) {
                    if (ImGui::MenuItem(category.c_str(), nullptr)) {
                        exportPresetsToGrd(ctx, preset_store.getPresetsInCategory(category), false);
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::EndMenu();
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu(cfg.tr(L"表示").c_str())) {
        ImGui::MenuItem(cfg.tr(L"プリセット").c_str(), nullptr, &visibility.preset_window);
        ImGui::MenuItem(cfg.tr(L"履歴").c_str(), nullptr, &visibility.history_window);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu(cfg.tr(L"設定").c_str())) {
        if (ImGui::MenuItem(cfg.tr(L"UI の設定").c_str(), nullptr)) {
            actions.open_ui_settings = true;
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu(cfg.tr(L"その他").c_str())) {
        if (ImGui::MenuItem(cfg.tr(L"情報").c_str(), nullptr)) {
            actions.open_about = true;
        }
        ImGui::EndMenu();
    }

    ImGui::EndMenuBar();
    return actions;
}

}  // namespace ui
