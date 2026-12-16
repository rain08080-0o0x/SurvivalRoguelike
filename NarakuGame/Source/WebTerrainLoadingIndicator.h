#pragma once

#include "imgui.h"

inline void DrawWebTerrainLoadingIndicator(bool failed = false)
{
    // viewport は GetMainViewport から取得した viewport。GetForegroundDrawList に渡すときに使う。
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    // draw は GetForegroundDrawList から取得した draw。後続の計算や参照に使う。
    ImDrawList* draw = ImGui::GetForegroundDrawList(viewport);
    // label は labelを保持し、CalcTextSize に渡すときに使う。
    const char* label = failed ? u8"地形を読み込めません  [Esc]" : u8"読み込み中";
    // size は CalcTextSize から取得した サイズ。AddRectFilled に渡すときに使う。
    const ImVec2 size = ImGui::CalcTextSize(label);
    // text は テキストを保持し、AddRectFilled に渡すときに使う。
    const ImVec2 text{viewport->WorkPos.x + viewport->WorkSize.x - size.x - 26.0f,
        viewport->WorkPos.y + viewport->WorkSize.y - size.y - 24.0f};
    draw->AddRectFilled({text.x - 37.0f, text.y - 6.0f}, {text.x + size.x + 10.0f, text.y + size.y + 6.0f},
        IM_COL32(16, 19, 23, 205), 7.0f);
    draw->AddText(text, IM_COL32(247, 243, 234, 255), label);
    // center は 中心を保持し、AddCircle に渡すときに使う。
    const ImVec2 center{text.x - 20.0f, text.y + size.y * 0.5f};
    draw->AddCircle(center, 8.0f, IM_COL32(255, 255, 255, 65), 24, 2.0f);

    if (!failed)
    {
        // angle は 角度を保持し、PathArcTo に渡すときに使う。
        const float angle = static_cast<float>(ImGui::GetTime()) * 5.0f;
        draw->PathArcTo(center, 8.0f, angle, angle + 4.1f, 24);
        draw->PathStroke(IM_COL32(247, 243, 234, 255), ImDrawFlags_None, 2.0f);
    }
}
