#pragma once

#include "NarakuRelicCatalog.h"
#include "imgui.h"
#include <Windows.h>

namespace RelicCatalogEditor
{
    inline bool& IsOpen()
    {
        static bool open = false;
        return open;
    }

    // リポジトリ内ではビルド時のコピー元を編集する。単体配布版では実行先のAssetsを使う。
    inline std::wstring CatalogPath()
    {
        wchar_t buffer[32768]{};
        const DWORD length = GetCurrentDirectoryW(_countof(buffer), buffer);

        if (length == 0 || length >= _countof(buffer)) return NarakuRelics::AssetPath;
        std::wstring directory(buffer, length);

        while (directory.size() > 3)
        {
            if (GetFileAttributesW((directory + L"\\DX22_Project.sln").c_str()) != INVALID_FILE_ATTRIBUTES)
                return directory + L"/" + NarakuRelics::AssetPath;
            const auto separator = directory.find_last_of(L"\\/");

            if (separator == std::wstring::npos) break;
            directory.resize(separator);
        }

        return NarakuRelics::AssetPath;
    }

    inline bool Save(const std::wstring& path, const NarakuRelics::Catalog& catalog)
    {
        if (!NarakuRelics::Validate(catalog)) return false;
        const auto temporary = path + L".tmp";
        std::ofstream stream(temporary.c_str(), std::ios::trunc);

        for (const auto& entry : catalog)
        {
            stream << entry.id << ' ' << entry.weight << ' ' << entry.value << ' '
                << static_cast<int>(entry.use) << ' ' << entry.materialCount << ' ' << entry.fee;
            for (const int weight : entry.depthWeights) stream << ' ' << weight;
            stream << '\n';
        }

        stream.close();
        return stream && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != FALSE;
    }

    inline void Draw()
    {
        if (!IsOpen()) return;
        static const auto path = CatalogPath();
        static auto catalog = NarakuRelics::Defaults();
        static bool loaded = NarakuRelics::Read(path, catalog);
        static const char* status = nullptr;
        ImGui::SetNextWindowSize(ImVec2(530, 500), ImGuiCond_FirstUseEver);

        if (ImGui::Begin(u8"旧器設定", &IsOpen()))
        {
            if (!loaded) ImGui::TextWrapped(u8"設定を読み込めなかったため、初期値を表示しています。");
            if (ImGui::Button(u8"再読込"))
            {
                loaded = NarakuRelics::Read(path, catalog);
                status = loaded ? u8"読み込みました。" : u8"読み込めませんでした。";
            }

            ImGui::SameLine();
            const bool valid = NarakuRelics::Validate(catalog);
            ImGui::BeginDisabled(!valid);

            if (ImGui::Button(u8"保存"))
            {
                const bool saved = Save(path, catalog);

                if (saved) loaded = true;
                status = saved ? u8"保存しました。Gameを再ビルド・再起動すると反映されます。" : u8"保存に失敗しました。";
            }

            ImGui::EndDisabled();

            if (status) ImGui::TextWrapped("%s", status);
            if (!valid) ImGui::TextWrapped(u8"数値が範囲外か、出現重みの合計が0の層があります。");
            static int selected = 0;

            if (ImGui::BeginCombo(u8"旧器", catalog[selected].name))
            {
                for (int i = 0; i < static_cast<int>(catalog.size()); ++i)
                    if (ImGui::Selectable(catalog[i].name, i == selected)) selected = i;
                ImGui::EndCombo();
            }

            auto& entry = catalog[selected];
            ImGui::Text("%s / %s", entry.id, entry.highGrade ? u8"換金用 (高)" : u8"換金用 (低)");
            ImGui::SliderInt(u8"重量", &entry.weight, 1, 100, "%d", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderInt(u8"売値 (G)", &entry.value, 0, 100000, "%d", ImGuiSliderFlags_AlwaysClamp);
            static const char* uses[] = {u8"換金専用", u8"武具強化遺物", u8"装備強化遺物", u8"精神力回復遺物"};
            int use = static_cast<int>(entry.use);

            if (ImGui::Combo(u8"加工先", &use, uses, IM_ARRAYSIZE(uses)))
                entry.use = static_cast<NarakuRelics::Use>(use);
            if (entry.use != NarakuRelics::Use::Sell)
            {
                ImGui::SliderInt(u8"必要数", &entry.materialCount, 1, 99, "%d", ImGuiSliderFlags_AlwaysClamp);
                ImGui::SliderInt(u8"加工費 (G)", &entry.fee, 0, 100000, "%d", ImGuiSliderFlags_AlwaysClamp);
            }

            ImGui::TextUnformatted(u8"各層の換金分類内での相対的な出現重み。0は出現なし。");

            for (int depth = 0; depth < 5; ++depth)
            {
                char label[32];
                std::snprintf(label, sizeof(label), u8"第%d層", depth + 1);
                ImGui::SliderInt(label, &entry.depthWeights[depth], 0, 100, "%d", ImGuiSliderFlags_AlwaysClamp);
            }
        }

        ImGui::End();
    }
}
