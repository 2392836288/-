#include "WhizKid.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <deque>
#include <filesystem>
#include <vector>
#include <imgui_internal.h>
#include <opencv2/imgproc.hpp>

namespace fs = std::filesystem;

namespace {
static float easeOutCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}

static float easeInCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * t;
}

static float easeInOutCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    if (t < 0.5f) return 4.0f * t * t * t;
    const float u = -2.0f * t + 2.0f;
    return 1.0f - (u * u * u) * 0.5f;
}

static float spexStaggerAlpha(float pageAlpha, int order, float step = 0.07f) {
    const float delay = std::clamp(static_cast<float>(order) * step, 0.0f, 0.6f);
    const float t = std::clamp((pageAlpha - delay) / std::max(0.0001f, 1.0f - delay), 0.0f, 1.0f);
    return easeOutCubic(t);
}

static float spexStaggerOffset(float pageAlpha, int order, float step = 0.07f, float maxOffset = 5.0f) {
    const float a = spexStaggerAlpha(pageAlpha, order, step);
    return (1.0f - a) * maxOffset;
}

void applySpexLikeStyle() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 12.0f;
    s.ChildRounding = 8.0f;
    s.FrameRounding = 5.0f;
    s.GrabRounding = 10.0f;
    s.TabRounding = 4.0f;
    s.WindowBorderSize = 0.0f;
    s.ChildBorderSize = 0.0f;
    s.FrameBorderSize = 0.0f;
    s.WindowPadding = ImVec2(0, 0);
    s.ItemSpacing = ImVec2(8, 8);
    s.Colors[ImGuiCol_WindowBg] = ImVec4(0.03f, 0.03f, 0.03f, 0.98f);
    s.Colors[ImGuiCol_ChildBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.45f);
    s.Colors[ImGuiCol_FrameBg] = ImVec4(0.08f, 0.08f, 0.10f, 0.95f);
    s.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.11f, 0.10f, 0.15f, 0.95f);
    s.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.14f, 0.12f, 0.20f, 0.95f);
    s.Colors[ImGuiCol_TitleBg] = ImVec4(0.04f, 0.04f, 0.06f, 1.00f);
    s.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.05f, 0.05f, 0.08f, 1.00f);
    s.Colors[ImGuiCol_Button] = ImVec4(0.16f, 0.12f, 0.28f, 1.00f);
    s.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.22f, 0.17f, 0.38f, 1.00f);
    s.Colors[ImGuiCol_ButtonActive] = ImVec4(0.27f, 0.20f, 0.46f, 1.00f);
    s.Colors[ImGuiCol_Header] = ImVec4(0.10f, 0.09f, 0.15f, 0.95f);
    s.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.17f, 0.14f, 0.27f, 0.95f);
    s.Colors[ImGuiCol_HeaderActive] = ImVec4(0.23f, 0.18f, 0.34f, 0.95f);
    s.Colors[ImGuiCol_CheckMark] = ImVec4(0.58f, 0.44f, 1.00f, 1.00f);
    s.Colors[ImGuiCol_SliderGrab] = ImVec4(0.58f, 0.44f, 1.00f, 1.00f);
    s.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.66f, 0.52f, 1.00f, 1.00f);
    s.GrabMinSize = 14.0f;
}

bool spexNavButton(const char* label, bool selected, float selectedT, const ImVec2& size) {
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 10.0f));
    const float t = std::clamp(selectedT, 0.0f, 1.0f);
    const ImVec4 baseCol(0.00f, 0.00f, 0.00f, 0.00f);
    const ImVec4 selCol(0.05f, 0.05f, 0.06f, 1.0f);
    const ImVec4 btnCol(
        baseCol.x + (selCol.x - baseCol.x) * t,
        baseCol.y + (selCol.y - baseCol.y) * t,
        baseCol.z + (selCol.z - baseCol.z) * t,
        baseCol.w + (selCol.w - baseCol.w) * t
    );
    ImGui::PushStyleColor(ImGuiCol_Button, btnCol);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.06f, 0.06f, 0.07f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.06f, 0.06f, 0.07f, 1.0f));
    bool hit = ImGui::Button(label, size);
    if (t > 0.001f) {
        const ImVec2 p0 = ImGui::GetItemRectMin();
        const ImVec2 p1 = ImGui::GetItemRectMax();
        // subtle left accent, like SpeX
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p0.x + 6.0f, p0.y + 10.0f),
            ImVec2(p0.x + 8.0f, p1.y - 10.0f),
            ImGui::GetColorU32(ImVec4(0.47f, 0.41f, 0.91f, t)), 2.0f);
    }
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(2);
    return hit;
}

void spexSectionTitle(const char* title) {
    ImGui::TextColored(ImVec4(0.90f, 0.90f, 0.95f, 1.0f), "%s", title);
    ImGui::Separator();
}

void spexHelpTip(const char* text) {
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort) && text && text[0] != '\0') {
        ImGui::SetTooltip("%s", text);
    }
}

void spexBrandHeader(const char* titleA, const char* titleB, const char* subtitle) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    // 更贴近 SpeX：不做“卡片框”，而是自然的顶栏 + 发光斑
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + 92.0f), ImGui::GetColorU32(ImVec4(0.02f, 0.02f, 0.02f, 0.98f)), 0.0f);
    dl->AddRectFilledMultiColor(
        p,
        ImVec2(p.x + w, p.y + 92.0f),
        ImGui::GetColorU32(ImVec4(0.12f, 0.10f, 0.22f, 0.45f)),
        ImGui::GetColorU32(ImVec4(0.03f, 0.03f, 0.03f, 0.00f)),
        ImGui::GetColorU32(ImVec4(0.03f, 0.03f, 0.03f, 0.00f)),
        ImGui::GetColorU32(ImVec4(0.12f, 0.10f, 0.22f, 0.15f))
    );
    // glow blobs
    dl->AddCircleFilled(ImVec2(p.x + 42.0f, p.y + 30.0f), 78.0f, ImGui::GetColorU32(ImVec4(0.45f, 0.32f, 0.95f, 0.16f)), 48);
    dl->AddCircleFilled(ImVec2(p.x + w - 16.0f, p.y + 88.0f), 62.0f, ImGui::GetColorU32(ImVec4(0.45f, 0.32f, 0.95f, 0.07f)), 48);
    // title layout similar to SpeX: compact, left aligned
    dl->AddText(nullptr, 32.0f, ImVec2(p.x + 18.0f, p.y + 18.0f), ImGui::GetColorU32(ImVec4(0.62f, 0.48f, 1.0f, 1.0f)), titleA);
    dl->AddText(nullptr, 32.0f, ImVec2(p.x + 18.0f + 62.0f, p.y + 18.0f), ImGui::GetColorU32(ImVec4(0.95f, 0.95f, 0.98f, 1.0f)), titleB);
    dl->AddText(nullptr, 14.0f, ImVec2(p.x + 18.0f, p.y + 56.0f), ImGui::GetColorU32(ImVec4(0.70f, 0.70f, 0.74f, 0.70f)), subtitle);
    dl->AddRectFilledMultiColor(
        ImVec2(p.x, p.y + 88.0f),
        ImVec2(p.x + w, p.y + 92.0f),
        ImGui::GetColorU32(ImVec4(0.62f, 0.48f, 1.0f, 0.65f)),
        ImGui::GetColorU32(ImVec4(0.62f, 0.48f, 1.0f, 0.10f)),
        ImGui::GetColorU32(ImVec4(0.62f, 0.48f, 1.0f, 0.10f)),
        ImGui::GetColorU32(ImVec4(0.62f, 0.48f, 1.0f, 0.65f))
    );
    ImGui::Dummy(ImVec2(0.0f, 98.0f));
}

void spexDrawNavGlyph(int glyphType, const ImVec2& c, ImU32 col) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    constexpr float kPi = 3.1415926535f;
    switch (glyphType) {
    case 0: // crosshair
        dl->AddCircle(c, 5.5f, col, 24, 1.8f);
        dl->AddLine(ImVec2(c.x - 9.0f, c.y), ImVec2(c.x - 4.5f, c.y), col, 1.8f);
        dl->AddLine(ImVec2(c.x + 4.5f, c.y), ImVec2(c.x + 9.0f, c.y), col, 1.8f);
        dl->AddLine(ImVec2(c.x, c.y - 9.0f), ImVec2(c.x, c.y - 4.5f), col, 1.8f);
        dl->AddLine(ImVec2(c.x, c.y + 4.5f), ImVec2(c.x, c.y + 9.0f), col, 1.8f);
        break;
    case 1: // legit target
        dl->AddCircle(c, 7.0f, col, 24, 1.5f);
        dl->AddCircle(c, 3.0f, col, 24, 1.5f);
        break;
    case 2: // eye
        dl->AddBezierCubic(ImVec2(c.x - 9.5f, c.y), ImVec2(c.x - 4.5f, c.y - 6.5f), ImVec2(c.x + 4.5f, c.y - 6.5f), ImVec2(c.x + 9.5f, c.y), col, 1.7f);
        dl->AddBezierCubic(ImVec2(c.x - 9.5f, c.y), ImVec2(c.x - 4.5f, c.y + 6.5f), ImVec2(c.x + 4.5f, c.y + 6.5f), ImVec2(c.x + 9.5f, c.y), col, 1.7f);
        dl->AddCircleFilled(c, 2.2f, col, 12);
        break;
    case 3: // gear
        dl->AddCircle(c, 5.2f, col, 24, 1.7f);
        for (int i = 0; i < 6; ++i) {
            float a = (kPi * 2.0f) * (static_cast<float>(i) / 6.0f);
            ImVec2 p0(c.x + std::cos(a) * 6.0f, c.y + std::sin(a) * 6.0f);
            ImVec2 p1(c.x + std::cos(a) * 9.0f, c.y + std::sin(a) * 9.0f);
            dl->AddLine(p0, p1, col, 1.6f);
        }
        break;
    case 5: // 压枪：向下偏移示意
        dl->AddTriangleFilled(ImVec2(c.x - 3.0f, c.y - 5.0f), ImVec2(c.x + 3.0f, c.y - 5.0f), ImVec2(c.x, c.y + 6.0f), col);
        break;
    case 6: // 设备：显示器示意
        dl->AddRect(ImVec2(c.x - 7.0f, c.y - 5.5f), ImVec2(c.x + 7.0f, c.y + 4.5f), col, 2.0f, 0, 1.6f);
        dl->AddLine(ImVec2(c.x - 5.0f, c.y + 4.5f), ImVec2(c.x + 5.0f, c.y + 4.5f), col, 1.5f);
        dl->AddLine(ImVec2(c.x, c.y + 4.5f), ImVec2(c.x, c.y + 8.0f), col, 1.5f);
        break;
    case 7: // 宏：闪电
        dl->AddLine(ImVec2(c.x - 4.0f, c.y - 7.0f), ImVec2(c.x + 2.0f, c.y - 1.0f), col, 2.0f);
        dl->AddLine(ImVec2(c.x + 2.0f, c.y - 1.0f), ImVec2(c.x - 2.0f, c.y + 2.0f), col, 2.0f);
        dl->AddLine(ImVec2(c.x - 2.0f, c.y + 2.0f), ImVec2(c.x + 5.0f, c.y + 8.0f), col, 2.0f);
        break;
    case 8: // 扳机：准星 + 靶心
        dl->AddCircle(c, 6.5f, col, 20, 1.6f);
        dl->AddCircleFilled(c, 2.2f, col, 10);
        break;
    case 9: // 配置：三横线（列表/设置）
        for (int i = 0; i < 3; ++i) {
            const float y = c.y - 4.0f + static_cast<float>(i) * 4.0f;
            dl->AddLine(ImVec2(c.x - 7.5f, y), ImVec2(c.x + 7.5f, y), col, 1.5f);
        }
        break;
    default: // folder
        dl->AddRect(ImVec2(c.x - 8.5f, c.y - 4.2f), ImVec2(c.x + 8.5f, c.y + 6.5f), col, 2.0f, 0, 1.7f);
        dl->AddRectFilled(ImVec2(c.x - 6.8f, c.y - 7.5f), ImVec2(c.x - 1.0f, c.y - 4.2f), col, 1.0f);
        break;
    }
}

bool spexNavIconButton(int glyphType, const char* label, bool selected, float selectedT, const ImVec2& size) {
    const ImVec2 basePos = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    bool hit = spexNavButton("##navbtn", selected, selectedT, size);
    const ImVec2 p0 = ImGui::GetItemRectMin();
    const ImVec2 p1 = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 iconC = ImVec2(p0.x + 18.0f, (p0.y + p1.y) * 0.5f);
    const float t = std::clamp(selectedT, 0.0f, 1.0f);
    const ImVec4 iconOff(0.70f, 0.70f, 0.74f, 0.55f);
    const ImVec4 iconOn(0.74f, 0.66f, 1.0f, 1.0f);
    const ImVec4 iconMix(
        iconOff.x + (iconOn.x - iconOff.x) * t,
        iconOff.y + (iconOn.y - iconOff.y) * t,
        iconOff.z + (iconOn.z - iconOff.z) * t,
        iconOff.w + (iconOn.w - iconOff.w) * t
    );
    ImU32 iconCol = ImGui::GetColorU32(iconMix);
    spexDrawNavGlyph(glyphType, iconC, iconCol);
    const ImVec4 txtOff(0.72f, 0.72f, 0.76f, 0.75f);
    const ImVec4 txtOn(0.92f, 0.92f, 0.96f, 1.0f);
    const ImVec4 txtMix(
        txtOff.x + (txtOn.x - txtOff.x) * t,
        txtOff.y + (txtOn.y - txtOff.y) * t,
        txtOff.z + (txtOn.z - txtOff.z) * t,
        txtOff.w + (txtOn.w - txtOff.w) * t
    );
    dl->AddText(ImVec2(p0.x + 36.0f, p0.y + 7.0f), ImGui::GetColorU32(txtMix), label);
    ImGui::SetCursorScreenPos(ImVec2(basePos.x, basePos.y + size.y));
    ImGui::PopID();
    return hit;
}

bool spexToggle(const char* id, bool* v) {
    const float h = 13.0f;
    const float w = 24.0f;
    const float frameH = ImGui::GetFrameHeight();
    const float yOff = std::max(0.0f, (frameH - h) * 0.5f);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + yOff);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float r = h * 0.5f;
    ImGui::InvisibleButton(id, ImVec2(w, h));
    if (ImGui::IsItemClicked()) *v = !*v;
    const float t = *v ? 1.0f : 0.0f;
    const ImU32 bg = ImGui::GetColorU32(*v ? ImVec4(0.47f, 0.41f, 0.91f, 1.0f) : ImVec4(0.11f, 0.11f, 0.12f, 1.0f));
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), bg, r);
    const ImVec2 kc(p.x + r + t * (w - 2.0f * r), p.y + r);
    dl->AddCircleFilled(kc, r - 2.0f, ImGui::GetColorU32(ImVec4(0.92f, 0.92f, 0.95f, 1.0f)), 20);
    dl->AddCircle(kc, r - 2.0f, ImGui::GetColorU32(ImVec4(0.78f, 0.78f, 0.82f, 0.9f)), 20, 1.0f);
    return true;
}

static float spexFloatStepFromFormat(const char* format) {
    if (!format) return 0.001f;
    if (std::strstr(format, "%.0")) return 1.0f;
    if (std::strstr(format, "%.1")) return 0.1f;
    if (std::strstr(format, "%.2")) return 0.01f;
    return 0.001f;
}

static bool spexSliderScalar(const char* id, ImGuiDataType data_type, void* p_data, const void* p_min, const void* p_max, const char* format) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const float fullW = ImGui::GetContentRegionAvail().x;
    const float btnW = ImGui::GetFrameHeight();
    const float gap = 4.0f;
    // 与宏参数一致：输入框紧凑、不抢满整行；顺序为 [数值][−][+]
    const float kInputMax = 112.0f;
    const float rowRemain = std::max(0.0f, fullW - 2.0f * btnW - 2.0f * gap);
    const float inputW = std::min(kInputMax, rowRemain);
    bool changed = false;
    const float stepF = spexFloatStepFromFormat(format);

    ImGui::PushID(id);

    ImGui::SetNextItemWidth(inputW);
    if (ImGui::InputScalar("##v", data_type, p_data, nullptr, nullptr, format, ImGuiInputTextFlags_AutoSelectAll)) changed = true;
    if (data_type == ImGuiDataType_Float) {
        float& v = *static_cast<float*>(p_data);
        v = std::clamp(v, *static_cast<const float*>(p_min), *static_cast<const float*>(p_max));
    } else if (data_type == ImGuiDataType_S32) {
        int& v = *static_cast<int*>(p_data);
        v = std::clamp(v, *static_cast<const int*>(p_min), *static_cast<const int*>(p_max));
    }
    ImGui::SameLine(0.0f, gap);
    ImGui::PushButtonRepeat(true);
    if (ImGui::ButtonEx("-", ImVec2(btnW, 0.0f), 0)) {
        changed = true;
        if (data_type == ImGuiDataType_Float) {
            float& v = *static_cast<float*>(p_data);
            float mn = *static_cast<const float*>(p_min);
            v = std::max(mn, v - stepF);
        } else {
            int& v = *static_cast<int*>(p_data);
            int mn = *static_cast<const int*>(p_min);
            v = std::max(mn, v - 1);
        }
    }
    ImGui::SameLine(0.0f, gap);
    if (ImGui::ButtonEx("+", ImVec2(btnW, 0.0f), 0)) {
        changed = true;
        if (data_type == ImGuiDataType_Float) {
            float& v = *static_cast<float*>(p_data);
            float mx = *static_cast<const float*>(p_max);
            v = std::min(mx, v + stepF);
        } else {
            int& v = *static_cast<int*>(p_data);
            int mx = *static_cast<const int*>(p_max);
            v = std::min(mx, v + 1);
        }
    }
    ImGui::PopButtonRepeat();
    ImGui::PopID();

    return changed;
}

static bool spexSliderFloat(const char* id, float* v, float v_min, float v_max, const char* format = "%.3f") {
    return spexSliderScalar(id, ImGuiDataType_Float, v, &v_min, &v_max, format);
}

static bool spexSliderInt(const char* id, int* v, int v_min, int v_max, const char* format = "%d") {
    return spexSliderScalar(id, ImGuiDataType_S32, v, &v_min, &v_max, format);
}

static bool spexCombo(const char* id, int* current_item, const char* const items[], int items_count) {
    if (items_count <= 0 || !current_item) return false;
    *current_item = std::clamp(*current_item, 0, items_count - 1);
    bool changed = false;
    ImGui::PushID(id);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 5.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 4.0f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.08f, 0.08f, 0.10f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.11f, 0.10f, 0.15f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.14f, 0.12f, 0.20f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.12f, 0.22f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.16f, 0.31f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.25f, 0.20f, 0.38f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.05f, 0.05f, 0.07f, 0.99f));
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.27f, 0.21f, 0.50f, 0.72f));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.34f, 0.26f, 0.61f, 0.82f));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0.38f, 0.30f, 0.67f, 0.90f));
    if (ImGui::BeginCombo("##combo", items[*current_item], ImGuiComboFlags_NoArrowButton)) {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 6.0f));
        for (int i = 0; i < items_count; ++i) {
            const bool selected = (i == *current_item);
            if (ImGui::Selectable(items[i], selected)) {
                *current_item = i;
                changed = true;
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::PopStyleVar();
        ImGui::EndCombo();
    }
    const ImRect bb(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float arrowW = 28.0f;
    const ImU32 arrowBg = ImGui::GetColorU32(ImVec4(0.15f, 0.12f, 0.23f, 1.0f));
    dl->AddRectFilled(ImVec2(bb.Max.x - arrowW, bb.Min.y), bb.Max, arrowBg, 3.0f, ImDrawFlags_RoundCornersRight);
    const ImVec2 ac(bb.Max.x - arrowW * 0.5f, (bb.Min.y + bb.Max.y) * 0.5f + 0.5f);
    const ImU32 acCol = ImGui::GetColorU32(ImVec4(0.86f, 0.83f, 0.95f, 0.95f));
    dl->AddTriangleFilled(ImVec2(ac.x - 4.0f, ac.y - 2.0f), ImVec2(ac.x + 4.0f, ac.y - 2.0f), ImVec2(ac.x, ac.y + 2.5f), acCol);
    ImGui::PopStyleColor(10);
    ImGui::PopStyleVar(3);
    ImGui::PopID();
    return changed;
}

bool spexCardBegin(const char* id, float minHeight = 0.0f) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.07f, 0.07f, 0.09f, 0.85f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8.0f);
    bool ok = ImGui::BeginChild(id, ImVec2(0.0f, minHeight), true);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    if (ok) {
        const ImVec2 p = ImGui::GetWindowPos();
        const ImVec2 s = ImGui::GetWindowSize();
        const bool hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
        ImGui::GetWindowDrawList()->AddRect(
            p,
            ImVec2(p.x + s.x, p.y + s.y),
            ImGui::GetColorU32(hovered ? ImVec4(0.62f, 0.48f, 1.0f, 0.55f) : ImVec4(0.30f, 0.30f, 0.38f, 0.25f)),
            8.0f,
            0,
            hovered ? 1.4f : 1.0f
        );
    }
    return ok;
}

void spexCardHeader(const char* title) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilledMultiColor(
        p,
        ImVec2(p.x + w, p.y + 4.0f),
        ImGui::GetColorU32(ImVec4(0.62f, 0.48f, 1.0f, 0.85f)),
        ImGui::GetColorU32(ImVec4(0.62f, 0.48f, 1.0f, 0.05f)),
        ImGui::GetColorU32(ImVec4(0.62f, 0.48f, 1.0f, 0.05f)),
        ImGui::GetColorU32(ImVec4(0.62f, 0.48f, 1.0f, 0.85f))
    );
    ImGui::Dummy(ImVec2(0.0f, 6.0f));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 12.0f);
    ImGui::TextColored(ImVec4(0.70f, 0.58f, 1.0f, 1.0f), "%s", title);
    ImGui::Separator();
}

void spexBadge(const char* text, const ImVec4& bg, const ImVec4& fg, float minWidth = 0.0f) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const ImVec2 ts = ImGui::CalcTextSize(text);
    const float w = std::max(ts.x + 14.0f, minWidth);
    const ImVec2 sz(w, ts.y + 8.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + sz.x, p.y + sz.y), ImGui::GetColorU32(bg), 6.0f);
    dl->AddRect(p, ImVec2(p.x + sz.x, p.y + sz.y),
        ImGui::GetColorU32(ImVec4(std::min(bg.x + 0.08f, 1.0f), std::min(bg.y + 0.08f, 1.0f), std::min(bg.z + 0.08f, 1.0f), 0.9f)), 6.0f);
    dl->AddText(ImVec2(p.x + (sz.x - ts.x) * 0.5f, p.y + 4.0f), ImGui::GetColorU32(fg), text);
    ImGui::Dummy(sz);
}

void spexBeginControlSkin() {
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 5.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 8.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.10f, 0.10f, 0.13f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.15f, 0.13f, 0.22f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.20f, 0.16f, 0.31f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.17f, 0.13f, 0.29f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f, 0.19f, 0.41f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.30f, 0.23f, 0.50f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.13f, 0.11f, 0.19f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.20f, 0.16f, 0.31f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0.24f, 0.19f, 0.38f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.06f, 0.06f, 0.08f, 0.98f));
}

void spexEndControlSkin() {
    ImGui::PopStyleColor(10);
    ImGui::PopStyleVar(3);
}

void spexFormInsetBegin(float padX = 12.0f, float rightReserve = 200.0f) {
    ImGui::PushItemWidth(-rightReserve);
}

void spexFormInsetEnd() {
    ImGui::PopItemWidth();
}

bool spexBeginFormTable(const char* id, float labelW = 140.0f) {
    ImGuiTableFlags flags = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_PadOuterX | ImGuiTableFlags_NoSavedSettings;
    if (!ImGui::BeginTable(id, 2, flags)) return false;
    ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, labelW);
    ImGui::TableSetupColumn("widget", ImGuiTableColumnFlags_WidthStretch, 0.0f);
    return true;
}

void spexEndFormTable() {
    ImGui::EndTable();
}

static void spexFormRow(const char* label, const std::function<void()>& drawWidget) {
    auto lookupTip = [](const char* key) -> const char* {
        if (!key) return "";
        if (std::strcmp(key, "启用自瞄") == 0) return "总开关：关闭后不执行自瞄控制。";
        if (std::strcmp(key, "显示FOV") == 0) return "显示当前自瞄有效范围圆。";
        if (std::strcmp(key, "自瞄范围(%)") == 0 || std::strcmp(key, "基础范围(%)") == 0) return "百分比越大，允许吸附的范围越大。";
        if (std::strcmp(key, "最小范围(%)") == 0) return "动态范围收缩后的下限。";
        if (std::strcmp(key, "收缩时长(ms)") == 0 || std::strcmp(key, "恢复时长(ms)") == 0) return "动态范围变化速度，越小变化越快。";
        if (std::strcmp(key, "自瞄按键1") == 0 || std::strcmp(key, "自瞄按键2") == 0 || std::strcmp(key, "自瞄按键3") == 0 ||
            std::strcmp(key, "自瞄按键4") == 0 || std::strcmp(key, "自瞄按键5") == 0) return "按住任一已设置按键即可触发自瞄。";
        if (std::strcmp(key, "统一参数") == 0) return "开启后所有按键共用同一套参数；关闭后可独立配置。";
        if (std::strcmp(key, "瞄准延迟(ms)") == 0) return "按下自瞄键后等待多久才开始移动。";
        if (std::strcmp(key, "动态延迟(±1~10ms)") == 0) return "在基础延迟上增加轻微随机抖动，减少固定节奏。";

        if (std::strcmp(key, "启用PID") == 0) return "开启后使用 PID 调整移动量，提升稳定性。";
        if (std::strcmp(key, "PID算法") == 0)
            return "选择控制器算法：Whiz内置 / 复杂模式 / 动态阈值 / 微分预测 / 锁死PID / 自适应控制器 / 积分分离PID。"
                   "「复杂模式」下 X/Y 可独立调参，各参数含义请悬停对应行标签查看。";
        if (std::strcmp(key, "扳机缩放(%)") == 0) return "基于目标框大小的触发判定框缩放比例。";
        if (std::strcmp(key, "开火阈值(框宽×%/100)") == 0)
            return "准星到瞄准点距离 ≤ 目标框宽×(此值/100) 时进入可开火判定；数值越大越容易触发。";
        if (std::strcmp(key, "启用自动背闪") == 0) return "检测到指定类别后执行一次背闪移动。建议配合冷却时间防止连触发。";
        if (std::strcmp(key, "闪光弹类别ID") == 0) return "要监控的类别ID。设为 -1 表示禁用自动背闪触发。";
        if (std::strcmp(key, "触发最小置信") == 0) return "仅当检测置信度 >= 此值时才触发背闪。";
        if (std::strcmp(key, "背闪移动像素") == 0) return "触发后注入一次水平鼠标移动。正值向右，负值向左。";
        if (std::strcmp(key, "方向模式") == 0) return "自动：根据闪光弹相对屏幕中心方向反向移动；固定左/右：始终按固定方向背闪。";
        if (std::strcmp(key, "回移延迟(ms)") == 0) return "背闪后延迟回移，0表示不回移。";
        if (std::strcmp(key, "背闪冷却(ms)") == 0) return "两次自动背闪之间的最短间隔。";
        if (std::strcmp(key, "X-自瞄初速度(KPmin)") == 0 || std::strcmp(key, "Y-自瞄初速度(KPmin)") == 0) return "最小比例增益。";
        if (std::strcmp(key, "X-自瞄末速度(KPmax)") == 0 || std::strcmp(key, "Y-自瞄末速度(KPmax)") == 0) return "最大比例增益。";
        if (std::strcmp(key, "X-追踪增益(KI)") == 0 || std::strcmp(key, "Y-追踪增益(KI)") == 0) return "积分项，消除稳态误差。";
        if (std::strcmp(key, "X-过冲抑制(KD)") == 0 || std::strcmp(key, "Y-过冲抑制(KD)") == 0) return "微分项，抑制震荡。";
        if (std::strcmp(key, "X-追踪增益上限(IMAX)") == 0 || std::strcmp(key, "Y-追踪增益上限(IMAX)") == 0)
            return "KI累积的上限，防止积分饱和。";
        if (std::strcmp(key, "X-变化曲线(P)") == 0 || std::strcmp(key, "Y-变化曲线(P)") == 0) return "距离-速度的映射曲线指数。";
        if (std::strcmp(key, "X-动态时间(ms)") == 0 || std::strcmp(key, "Y-动态时间(ms)") == 0) return "时间动态模式的过渡时长。";
        if (std::strcmp(key, "X-时间动态") == 0 || std::strcmp(key, "Y-时间动态") == 0)
            return "勾选=按时间变化速度，不勾=按距离变化速度。";
        if (std::strcmp(key, "自适应强度") == 0) return "误差大时提升响应，误差小时减小抖动。";
        if (std::strcmp(key, "速度补偿") == 0) return "根据误差变化速度附加补偿。";
        if (std::strcmp(key, "动态阈值-自动参数") == 0) return "开启后自动计算可自动项参数；参数保留显示但置灰。";
        if (std::strcmp(key, "动态阈值-X/Y独立") == 0) return "关闭=Y轴跟随共享参数；开启=可分别调X/Y，适合横向与纵向手感差异明显的场景。";
        if (std::strcmp(key, "动态阈值-KP") == 0) return "动态阈值控制器比例系数。";
        if (std::strcmp(key, "动态阈值-KI") == 0) return "动态阈值控制器积分系数。";
        if (std::strcmp(key, "动态阈值-KD") == 0) return "动态阈值控制器微分系数。";
        if (std::strcmp(key, "动态阈值-平滑") == 0) return "动态阈值输出平滑因子。";
        if (std::strcmp(key, "动态阈值-速度倍率") == 0) return "动态阈值速度输出倍率。";
        if (std::strcmp(key, "动态阈值-达标阈值") == 0) return "进入达标状态的误差阈值。";
        if (std::strcmp(key, "动态阈值-最小系数") == 0) return "目标较小时动态阈值系数。";
        if (std::strcmp(key, "动态阈值-最大系数") == 0) return "目标较大时动态阈值系数。";
        if (std::strcmp(key, "动态阈值-过渡锐度") == 0) return "动态阈值sigmoid过渡锐度。";
        if (std::strcmp(key, "动态阈值-过渡中点") == 0) return "动态阈值sigmoid过渡中点。";
        if (std::strcmp(key, "动态阈值-最少稳定帧") == 0) return "模糊区进入稳定态所需最少帧数。";
        if (std::strcmp(key, "动态阈值-误差容限") == 0) return "判断误差稳定时的容限。";

        if (std::strcmp(key, "微分预测-自动参数") == 0) return "开启后自动计算可自动项参数；参数保留显示但置灰。";
        if (std::strcmp(key, "微分预测-KP") == 0) return "微分预测控制器比例系数。";
        if (std::strcmp(key, "微分预测-KI") == 0) return "微分预测控制器积分系数。";
        if (std::strcmp(key, "微分预测-KD") == 0) return "微分预测控制器微分系数。";
        if (std::strcmp(key, "微分预测-X权重") == 0) return "X轴预测位移融合权重。";
        if (std::strcmp(key, "微分预测-Y权重") == 0) return "Y轴预测位移融合权重。";
        if (std::strcmp(key, "微分预测-初始缩放") == 0) return "锁定初期P值缩放比例。";
        if (std::strcmp(key, "微分预测-爬升时间") == 0) return "P值从初始到满值的过渡时间。";
        if (std::strcmp(key, "微分预测-输出上限") == 0) return "微分预测输出最大限幅。";
        if (std::strcmp(key, "微分预测-I上限") == 0) return "积分项最大限幅。";
        if (std::strcmp(key, "微分预测-D上限") == 0) return "微分项限幅，建议 20~120。值小更稳，值大响应更快但易抖。";
        if (std::strcmp(key, "微分预测-速度平滑") == 0) return "速度EMA平滑系数。";
        if (std::strcmp(key, "微分预测-加速度平滑") == 0) return "加速度EMA平滑系数。";
        if (std::strcmp(key, "微分预测-最大速度") == 0) return "速度估计裁剪上限。";
        if (std::strcmp(key, "微分预测-最大加速度") == 0) return "加速度估计裁剪上限。";
        if (std::strcmp(key, "参数按键") == 0 || std::strcmp(key, "适用自瞄键") == 0)
            return "关闭「统一扳机参数」时，为右键/中键/侧键分别保存扳机数值与开关；自动扳机是否允许取决于当前自瞄激活槽对应的那颗物理键的配置。";
        if (std::strcmp(key, "统一扳机参数") == 0)
            return "开启后共用一套扳机数值；各槽单独勾选是否允许自动扳机。";
        if (key && strstr(key, "槽位") == key)
            return "与「一般」页自瞄按键1～5 对应；括号内为当前绑定的物理键。仅当该槽为当前自瞄激活槽且勾选时，统一扳机才允许自动开火。";
        if (std::strcmp(key, "启用PID") == 0) return "开启后使用 PID 调整移动量。";

        if (std::strcmp(key, "瞄准范围") == 0) return "固定范围：始终同一圈；动态范围：锁定后可收缩再恢复。";
        if (std::strcmp(key, "最大移动像素") == 0) return "每帧最大输出位移，防止瞬间跳变。";
        if (std::strcmp(key, "目标粘性") == 0) return "越大越不容易在多个目标间来回切换。";
        if (std::strcmp(key, "锁死加速") == 0) return "接近目标中心时附加加速，帮助吸附。";
        if (std::strcmp(key, "锁死距离") == 0) return "锁死加速生效的距离阈值。";
        if (std::strcmp(key, "锁死倍率") == 0) return "锁死加速的强度倍率。";
        if (std::strcmp(key, "吸附锁死开关") == 0) return "仅控制是否执行误差收敛到0（x/y→0）的吸附动作；不影响锁死算法本身启用。";
        if (std::strcmp(key, "锁死力度") == 0) return "吸附强度，越高收敛越快、锁得越紧。";
        if (std::strcmp(key, "X轴速度") == 0 || std::strcmp(key, "Y轴速度") == 0) return "锁死算法输出限速。";
        if (std::strcmp(key, "锁死范围") == 0) return "有效距离阈值：仅当准心到瞄准点误差距离 <= 该值时进入锁定区。";
        if (std::strcmp(key, "锁死抖动开关") == 0) return "接近中心时抑制微抖。";
        if (std::strcmp(key, "防抖") == 0) return "小误差区间内不输出，降低微抖。";
        if (std::strcmp(key, "防抖阈值") == 0) return "防抖生效的误差阈值。";
        if (std::strcmp(key, "亚像素累积") == 0) return "累积小数位移，长期更精准平滑。";
        if (std::strcmp(key, "跟踪启用") == 0) return "启用目标跟踪，优先保持当前锁定目标。";
        if (std::strcmp(key, "目标切换冷却(ms)") == 0) return "切换到新目标后，至少等待该时长才允许再次切换，降低近身多目标跳锁。";
        if (std::strcmp(key, "切换领先阈值(%)") == 0) return "新目标评分至少高出当前锁定目标该比例才允许切换；0=关闭该限制。当前锁定目标消失时不受此阈值限制。";
        if (std::strcmp(key, "单一目标模式") == 0) return "开启后优先维持当前目标，只有在领先阈值和切换冷却都满足时才切到新目标；关闭则维持正常动态竞争。";
        if (std::strcmp(key, "最大丢失(帧)") == 0) return "目标短暂丢失时可容忍的帧数。";
        if (std::strcmp(key, "保持锁定(帧)") == 0) return "优先保留上次锁定目标的额外帧数。";
        if (std::strcmp(key, "最小 IoU") == 0) return "关联匹配重叠阈值，越高要求越严格。";
        if (std::strcmp(key, "最大归一距离") == 0) return "关联匹配的最大中心距离限制。";
        if (std::strcmp(key, "跟踪方案") == 0)
            return "两种跟踪二选一，同时只运行一种；切换后会自动清空上一套轨迹状态。「默认追踪」为插件内置多目标跟踪；「新追踪」为接入的另一套关联算法，可调下方进阶参数。";
        if (std::strcmp(key, "确认稳定所需帧数") == 0)
            return "轨迹需连续与检测匹配达到该帧数，才视为稳定目标并参与锁定。数值越大越不易误跟，但起步慢。";
        if (std::strcmp(key, "未匹配删除延迟(帧)") == 0)
            return "连续多少帧未匹配到检测则删除该轨迹。越大越“粘”，但可能拖影更久。";
        if (std::strcmp(key, "水平速度噪声") == 0)
            return "跟踪器内部对目标水平速度变化的信任程度：越大越跟检测、越小越平滑。";
        if (std::strcmp(key, "垂直速度噪声") == 0)
            return "跟踪器内部对目标垂直速度变化的信任程度：越大越跟检测、越小越平滑。";
        if (std::strcmp(key, "框宽变化噪声") == 0)
            return "框宽度随时间变化的过程噪声：越大框缩放越快跟随检测。";
        if (std::strcmp(key, "框高变化噪声") == 0)
            return "框高度随时间变化的过程噪声：越大框缩放越快跟随检测。";
        if (std::strcmp(key, "检测量测噪声") == 0)
            return "把检测框当作量测时的噪声尺度：越大越信任每帧检测位置，越小轨迹越平滑。";
        if (std::strcmp(key, "X-P") == 0) return "自适应控制器 X 轴比例系数，越大响应越快。";
        if (std::strcmp(key, "X-I") == 0) return "自适应控制器 X 轴积分系数，用于消除长期静差。";
        if (std::strcmp(key, "X-D") == 0) return "自适应控制器 X 轴微分系数，用于抑制过冲。";
        if (std::strcmp(key, "Y-P") == 0) return "自适应控制器 Y 轴比例系数，越大响应越快。";
        if (std::strcmp(key, "Y-I") == 0) return "自适应控制器 Y 轴积分系数，用于消除长期静差。";
        if (std::strcmp(key, "Y-D") == 0) return "自适应控制器 Y 轴微分系数，用于抑制过冲。";
        if (std::strcmp(key, "自适应-X积分上限") == 0) return "自适应控制器 X 轴积分累积上限，防止积分饱和导致拖尾。";
        if (std::strcmp(key, "自适应-Y积分上限") == 0) return "自适应控制器 Y 轴积分累积上限，防止积分饱和导致拖尾。";
        if (std::strcmp(key, "动态P") == 0) return "按误差大小动态调整 P，远处更快、近处更稳。";
        if (std::strcmp(key, "动态P强度") == 0) return "动态 P 调整强度，越大增益变化越明显。";
        if (std::strcmp(key, "启用Y轴速度归零") == 0) return "长时间小误差时将 Y 轴速度收敛为 0，减少上下漂。";
        if (std::strcmp(key, "Y轴归零延迟(秒)") == 0) return "触发 Y 轴归零前的等待时间。";

        if (std::strcmp(key, "启用准心找色") == 0) return "在屏幕中心附近按颜色寻找准心。";
        if (std::strcmp(key, "X描范围") == 0) return "矩形扫描区域的 X 半宽。";
        if (std::strcmp(key, "Y轴上") == 0) return "矩形扫描区域向上的搜索范围。";
        if (std::strcmp(key, "Y轴下") == 0) return "矩形扫描区域向下的搜索范围。";
        if (std::strcmp(key, "最少匹配像素") == 0) return "命中颜色像素不足则视为未找到。";
        if (std::strcmp(key, "准心找色开镜判断") == 0) return "仅在开镜按键按下时执行找色。";
        if (std::strcmp(key, "用于瞄准中心") == 0) return "开启后：找色命中点将替代屏幕中心作为瞄准参考点。关闭后仅用于找色门控。";
        if (std::strcmp(key, "显示找色扫描范围") == 0) return "在画面上显示找色扫描范围。";
        if (std::strcmp(key, "显示找色命中点") == 0) return "找到准心时显示命中标记。";
        if (std::strcmp(key, "手搓动作需找色命中") == 0) return "开启后手搓下自瞄/扳机/压枪需找色命中；关闭后不等待找色也可生效（找色仍持续运行）。";
        if (std::strcmp(key, "XY轴参数同步") == 0) return "开启后 Y 轴参数自动跟随 X 轴，无需重复调参。";
        if (std::strcmp(key, "X-KP") == 0 || std::strcmp(key, "Y-KP") == 0) return "比例项系数：响应当前误差，越大跟随越快。";
        if (std::strcmp(key, "X-KI") == 0 || std::strcmp(key, "Y-KI") == 0) return "积分项系数：累积历史误差，减小长期静差。";
        if (std::strcmp(key, "X-KD") == 0 || std::strcmp(key, "Y-KD") == 0) return "微分项系数：抑制过冲与震荡，提升稳定性。";
        if (std::strcmp(key, "X-预测") == 0 || std::strcmp(key, "Y-预测") == 0) return "predict=预测系数，越高预测越大，受限幅影响。";
        if (std::strcmp(key, "X-速率") == 0 || std::strcmp(key, "Y-速率") == 0) return "rate=平滑(0~1)，越高越不平滑；不想平滑可设为1。";
        if (std::strcmp(key, "X-比例限幅") == 0 || std::strcmp(key, "Y-比例限幅") == 0) return "kp_Limit：越高限幅强度越大，推荐 9900。";
        if (std::strcmp(key, "X-积分限幅") == 0 || std::strcmp(key, "Y-积分限幅") == 0) return "ki_Limit：越高限幅强度越大，推荐 9900。";
        if (std::strcmp(key, "X-微分限幅") == 0 || std::strcmp(key, "Y-微分限幅") == 0) return "kd_Limit：越高限幅强度越大，推荐与比例限幅一致。";
        if (std::strcmp(key, "X-整体限幅") == 0 || std::strcmp(key, "Y-整体限幅") == 0) return "整体 Limit：若已配置分项限幅，建议保持 0，避免叠加过度。";
        if (std::strcmp(key, "X-预测速率") == 0 || std::strcmp(key, "Y-预测速率") == 0) return "ki_rate：越低预测响应越慢但更稳，推荐 0.05。";
        if (std::strcmp(key, "X-积分+预测死区") == 0 || std::strcmp(key, "Y-积分+预测死区") == 0) return "ki_deadband：死区内积分+预测输出为 0。";

        if (std::strcmp(key, "设备类型") == 0) return "选择输出方式：本机/串口/网络设备。";
        if (std::strcmp(key, "压枪启用") == 0) return "开启后在开火时追加压枪补偿。";
        if (std::strcmp(key, "弹道压枪(使用 Firearm 文件)") == 0) return "使用武器弹道文件；关闭则用简易压枪。";
        if (std::strcmp(key, "压枪总长度(px)") == 0) return "每轮累计位移上限；达到后按延迟进入下一轮压枪。";
        if (std::strcmp(key, "压枪延迟(ms)") == 0) return "开火后延迟多久开始压枪。";
        if (std::strcmp(key, "压枪力度(px/帧)") == 0) return "每帧压枪位移。";
        if (std::strcmp(key, "压枪目标判断") == 0) return "仅在有有效锁定目标时压枪。";
        if (std::strcmp(key, "屏蔽Y轴") == 0) return "开火时可屏蔽 Y 轴自瞄移动。";
        if (std::strcmp(key, "Y轴屏蔽延迟(ms)") == 0) return "按下开火后延迟多久开始屏蔽 Y。";
        if (std::strcmp(key, "X轴偏移(px)") == 0) return "额外X方向偏移，微调弹道中心。";

        if (std::strcmp(key, "扳机启用") == 0) return "命中触发区域时自动点射。";
        if (std::strcmp(key, "开火延迟(ms)") == 0) return "进入触发区后等待多久按下左键。";
        if (std::strcmp(key, "开火模式") == 0) return "按住=目标在范围内持续按住左键；速点=按开火间隔交替按下/松开。";
        if (std::strcmp(key, "按下时长(ms)") == 0) return "每次左键按下持续时间。";
        if (std::strcmp(key, "开火间隔(ms)") == 0) return "两次触发开火之间的间隔。";
        if (std::strcmp(key, "丢目标自动收枪") == 0) return "目标离开范围或丢失时，是否立即松开左键。";
        if (std::strcmp(key, "扳机范围(%)") == 0) return "以目标框宽度为基准的圆形判定半径缩放。";
        if (std::strcmp(key, "触发缩放(%)") == 0) return "触发判定框相对自瞄范围的缩放。";

        if (std::strcmp(key, "统一鼠标死区参数") == 0) return "跟随“自瞄页-统一参数”开关：开=全局共用，关=按键独立。";
        if (std::strcmp(key, "参数按键") == 0)
            return "关闭统一参数时：在此选择要为哪个自瞄键编辑死区；各键可存不同范围/时间。";
        if (std::strcmp(key, "启用鼠标死区") == 0)
            return "命中死区后：在盒子上屏蔽物理鼠标 X/Y，自瞄注入的移动仍下发。需 Net/MAKCU/DHZ；SendInput 无硬件屏蔽。";
        if (std::strcmp(key, "死区模式") == 0)
            return "范围：以检测框几何中心为心，内层矩形宽高各为原框×死区范围%/100，准星落在内矩形内即屏蔽物理鼠。时间：过瞄准延迟后起算，满延迟即屏蔽。";
        if (std::strcmp(key, "死区范围(%)") == 0)
            return "与「死区范围(缩小%)」相同：内矩形相对检测框同心缩放；50≈宽高各缩为一半；100=与框同大。";
        if (std::strcmp(key, "死区范围(缩小%)") == 0)
            return "内矩形宽高=检测框宽高×本值/100，与框几何中心对齐；准星在内即屏蔽。与自瞄/扳机竖直瞄准点（类别页三档锁定范围中点）无关。";
        if (std::strcmp(key, "延迟时间(ms)") == 0)
            return "时间模式：自瞄开始起算，满该毫秒即屏蔽物理鼠；0=当帧即屏蔽。";

        if (std::strcmp(key, "启用轨迹人性化") == 0) return "开启后在原始移动上叠加轻微拟人偏移。";
        if (std::strcmp(key, "X轴偏移") == 0 || std::strcmp(key, "Y轴偏移") == 0) return "拟人偏移量，建议小幅调整避免影响命中。";

        if (std::strcmp(key, "启用爆闪") == 0 || std::strcmp(key, "启用急停") == 0 || std::strcmp(key, "启用自动开镜") == 0) return "宏类功能总开关。";

        if (std::strcmp(key, "X/Y独立参数") == 0) return "关闭=Y跟随X；开启=可单独设置Y轴控制参数。";
        if (std::strcmp(key, "低维卡尔曼") == 0) return "PID前滤波与速度估计，降低噪声抖动。";
        if (std::strcmp(key, "延迟补偿") == 0) return "根据速度前推误差，减轻延迟造成的拖尾。";
        if (std::strcmp(key, "额外延迟(ms)") == 0) return "额外链路延迟估计值（设备/传输）。";
        if (std::strcmp(key, "积分分离死区") == 0) return "误差小时不再累积积分，减少抖动。";
        if (std::strcmp(key, "积分衰减") == 0) return "积分每帧衰减比例。";

        if (std::strcmp(key, "分离PID-X Kp") == 0)
            return "积分分离 PID：X 轴比例系数，主项 Kp·e；e 为当前轴瞄准误差（多为像素级）。";
        if (std::strcmp(key, "分离PID-X Ki") == 0)
            return "X 轴积分系数；|积分| 大于「积分项死区」时 Ki·积分 才参与，用于减小静差。";
        if (std::strcmp(key, "分离PID-X Kd") == 0)
            return "X 轴微分系数，抑制过冲与震荡；项为 Kd·(e−e_prev)。";
        if (std::strcmp(key, "分离PID-Y Kp") == 0)
            return "Y 轴比例系数，含义同 X；可单独调横纵手感。";
        if (std::strcmp(key, "分离PID-Y Ki") == 0) return "Y 轴积分系数，含义同 X。";
        if (std::strcmp(key, "分离PID-Y Kd") == 0) return "Y 轴微分系数，含义同 X。";
        if (std::strcmp(key, "输出限幅") == 0)
            return "PID 合成输出的绝对值上限（|输出|≤此值）；过大易甩枪，过小跟不住。";
        if (std::strcmp(key, "积分限幅") == 0)
            return "积分累加器的绝对值上限，防止积分饱和拖尾。";
        if (std::strcmp(key, "误差死区") == 0)
            return "|e| 小于此值时视为 0，减轻微小抖动（门控逻辑仍会参考误差变化）。";
        if (std::strcmp(key, "积分项死区") == 0)
            return "|积分| 不超过此值时不叠加 Ki·积分 项，避免小误差下积分爬行。";
        if (std::strcmp(key, "积分门控阈值") == 0)
            return "自适应积分门控：|e| 与该阈值比较，用于调节 integral_gain 增减。";
        if (std::strcmp(key, "积分门控速率") == 0)
            return "门控状态下 integral_gain 调整快慢；过大易抖，过小响应慢。";

        if (std::strncmp(key, "P_", 2) == 0 || std::strncmp(key, "I_", 2) == 0 || std::strncmp(key, "D_", 2) == 0) return "PID 三项参数：P响应、I消除静差、D抑制过冲。";
        if (std::strcmp(key, "锁定范围最小值") == 0) return "目标框内可锁定区域的最小比例(0=顶部,1=底部)。";
        if (std::strcmp(key, "锁定范围最大值") == 0) return "目标框内可锁定区域的最大比例(0=顶部,1=底部)。";
        if (std::strcmp(key, "头部冻结时长(ms)") == 0)
            return "优先目标短暂丢失时的保持时长；0=不启用。多人同屏时自动用离头最近的滞后全身框配对，避免跟错身体。";
        if (std::strcmp(key, "类别ID") == 0) return "填写模型类别ID；-1表示该层禁用。";
        if (std::strcmp(key, "最小置信度") == 0) return "该层检测置信度阈值；0表示不过滤，不是禁用。";
        return "";
    };

    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    const char* tip = lookupTip(label);
    if (tip[0] != '\0') spexHelpTip(tip);
    ImGui::TableSetColumnIndex(1);
    ImGui::AlignTextToFramePadding();
    drawWidget();
}

void spexContentPadBegin(float padX = 12.0f) {
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + padX);
    ImGui::BeginGroup();
    const float wrapX = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    ImGui::PushTextWrapPos(wrapX);
}

void spexContentPadEnd() {
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();
}
}

static void whizPadRecoilTriplets(std::vector<int>& x, std::vector<int>& y, std::vector<int>& ms) {
    const size_t n = std::max({x.size(), y.size(), ms.size()});
    x.resize(n, 0);
    y.resize(n, 0);
    ms.resize(n, 0);
}

static const char* whizRecoilDirLabel(int dx, int dy) {
    if (dx == 0 && dy == 0) return "-";
    if (dx == 0) return dy < 0 ? "上" : "下";
    if (dy == 0) return dx < 0 ? "左" : "右";
    if (dx < 0 && dy < 0) return "左上";
    if (dx > 0 && dy < 0) return "右上";
    if (dx < 0 && dy > 0) return "左下";
    return "右下";
}

static std::vector<std::string> whizListJsonInFirearmDir(const std::string& dir) {
    std::vector<std::string> out;
    try {
        if (!fs::exists(dir)) return out;
        for (const auto& e : fs::directory_iterator(dir)) {
            if (!e.is_regular_file()) continue;
            if (e.path().extension() == ".json") out.push_back(e.path().filename().string());
        }
        std::sort(out.begin(), out.end());
    } catch (...) {}
    return out;
}

static void whizDrawRecoilCurveTable(const char* tableId, std::vector<int>& x, std::vector<int>& y, std::vector<int>& ms, int& sel,
    bool showToolbar = true) {
    whizPadRecoilTriplets(x, y, ms);
    const size_t n = x.size();
    ImGui::PushID(tableId);
    if (showToolbar) {
        if (ImGui::Button("添加步骤")) {
            x.push_back(0);
            y.push_back(0);
            ms.push_back(0);
            sel = static_cast<int>(x.size()) - 1;
        }
        ImGui::SameLine();
        if (ImGui::Button("删除选中步骤") && sel >= 0 && sel < static_cast<int>(n)) {
            x.erase(x.begin() + sel);
            y.erase(y.begin() + sel);
            ms.erase(ms.begin() + sel);
            sel = -1;
        }
        ImGui::SameLine();
        if (ImGui::Button("清空全部")) {
            x.clear();
            y.clear();
            ms.clear();
            sel = -1;
        }
        ImGui::Spacing();
    }
    const float availH = ImGui::GetContentRegionAvail().y - 4.0f;
    const float tableH = std::max(200.0f, std::min(420.0f, availH));
    ImGui::BeginChild("recoil_tbl_scroll", ImVec2(0, tableH), true, ImGuiWindowFlags_AlwaysVerticalScrollbar);
    if (ImGui::BeginTable("tbl", 6, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY)) {
        ImGui::TableSetupColumn("序号", ImGuiTableColumnFlags_WidthFixed, 44.0f);
        ImGui::TableSetupColumn("选中", ImGuiTableColumnFlags_WidthFixed, 52.0f);
        ImGui::TableSetupColumn("水平", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("垂直", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("延迟", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("方向预览", ImGuiTableColumnFlags_WidthFixed, 88.0f);
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < n; ++i) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::Text("%d", static_cast<int>(i) + 1);
            ImGui::TableSetColumnIndex(1);
            ImGui::PushID(static_cast<int>(i));
            bool checked = (sel == static_cast<int>(i));
            if (ImGui::Checkbox("##sel", &checked)) {
                if (checked) sel = static_cast<int>(i);
                else if (sel == static_cast<int>(i)) sel = -1;
            }
            ImGui::TableSetColumnIndex(2);
            int vx = x[i];
            if (ImGui::InputInt("##x", &vx, 1, 10)) x[i] = vx;
            ImGui::TableSetColumnIndex(3);
            int vy = y[i];
            if (ImGui::InputInt("##y", &vy, 1, 10)) y[i] = vy;
            ImGui::TableSetColumnIndex(4);
            int vm = ms[i];
            if (ImGui::InputInt("##ms", &vm, 1, 10)) ms[i] = std::max(0, vm);
            ImGui::TableSetColumnIndex(5);
            ImGui::TextUnformatted(whizRecoilDirLabel(x[i], y[i]));
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
    ImGui::PopID();
}

static ImVec4 hsvToRgbUi(float h, float s255, float v255, float alpha = 1.0f) {
    const float s = std::clamp(s255 / 255.0f, 0.0f, 1.0f);
    const float v = std::clamp(v255 / 255.0f, 0.0f, 1.0f);
    const float hh = std::fmod((h < 0.0f ? h + 360.0f : h), 360.0f);
    const float c = v * s;
    const float x = c * (1.0f - std::fabs(std::fmod(hh / 60.0f, 2.0f) - 1.0f));
    const float m = v - c;
    float r1 = 0.0f, g1 = 0.0f, b1 = 0.0f;
    if (hh < 60.0f) { r1 = c; g1 = x; b1 = 0.0f; }
    else if (hh < 120.0f) { r1 = x; g1 = c; b1 = 0.0f; }
    else if (hh < 180.0f) { r1 = 0.0f; g1 = c; b1 = x; }
    else if (hh < 240.0f) { r1 = 0.0f; g1 = x; b1 = c; }
    else if (hh < 300.0f) { r1 = x; g1 = 0.0f; b1 = c; }
    else { r1 = c; g1 = 0.0f; b1 = x; }
    return ImVec4(r1 + m, g1 + m, b1 + m, alpha);
}

void WhizKidPlugin::drawGeneralUI() {
    if (!canAccessCoreUi()) return;
    std::lock_guard<std::mutex> lk(m_cfgMutex);
    spexContentPadBegin();
    static const char* aimButtons[] = {"无", "左键", "右键", "中键", "侧键1", "侧键2", "Shift"};
    static const char* multiKeyPriorityModes[] = {"最后按下优先", "最先按下优先", "列表顺序优先"};
    if (spexBeginFormTable("tbl_general")) {
        spexFormRow("启用自瞄", [&]() { spexToggle("##aimEnabled", &m_cfg.aimEnabled); });
        spexFormRow("显示FOV", [&]() { spexToggle("##showFov", &m_cfg.showFov); });
        spexFormRow("固定范围", [&]() {
            bool fixed = !m_cfg.dynamicRangeEnabled;
            spexToggle("##fixedRange", &fixed);
            m_cfg.dynamicRangeEnabled = !fixed;
        });
        spexFormRow("动态范围", [&]() {
            bool dyn = m_cfg.dynamicRangeEnabled;
            spexToggle("##dynRangeEn", &dyn);
            m_cfg.dynamicRangeEnabled = dyn;
        });
        if (!m_cfg.dynamicRangeEnabled) {
            spexFormRow("自瞄范围(%)", [&]() { spexSliderInt("##aimRange", &m_cfg.aimRangePercent, 10, 100); });
        } else {
            spexFormRow("动态最大X(%)", [&]() { spexSliderInt("##drMaxX", &m_cfg.dynamicRangeMaxXPercent, 10, 100); });
            spexFormRow("动态最大Y(%)", [&]() { spexSliderInt("##drMaxY", &m_cfg.dynamicRangeMaxYPercent, 10, 100); });
            spexFormRow("动态最小X(%)", [&]() { spexSliderInt("##drMinX", &m_cfg.dynamicRangeMinXPercent, 1, 100); });
            spexFormRow("动态最小Y(%)", [&]() { spexSliderInt("##drMinY", &m_cfg.dynamicRangeMinYPercent, 1, 100); });
            spexFormRow("恢复延迟(ms)", [&]() { spexSliderInt("##drRec", &m_cfg.dynamicRangeRecoverDelayMs, 0, 5000); });
            spexFormRow("动态范围提示", [&]() { ImGui::TextDisabled("锁定后收缩到最小范围；丢失目标后按恢复延迟回到最大范围（0=立即恢复）。"); });
        }
        spexFormRow("自瞄按键1", [&]() { spexCombo("aimBtn1", &m_cfg.aimButton, aimButtons, IM_ARRAYSIZE(aimButtons)); });
        spexFormRow("自瞄按键2", [&]() { spexCombo("aimBtn2", &m_cfg.aimButton2, aimButtons, IM_ARRAYSIZE(aimButtons)); });
        spexFormRow("自瞄按键3", [&]() { spexCombo("aimBtn3", &m_cfg.aimButton3, aimButtons, IM_ARRAYSIZE(aimButtons)); });
        spexFormRow("自瞄按键4", [&]() { spexCombo("aimBtn4", &m_cfg.aimButton4, aimButtons, IM_ARRAYSIZE(aimButtons)); });
        spexFormRow("自瞄按键5", [&]() { spexCombo("aimBtn5", &m_cfg.aimButton5, aimButtons, IM_ARRAYSIZE(aimButtons)); });
        spexFormRow("多键优先级", [&]() { spexCombo("aimMultiKeyPriority", &m_cfg.aimMultiKeyPriorityMode, multiKeyPriorityModes, IM_ARRAYSIZE(multiKeyPriorityModes)); });
        spexFormRow("统一参数", [&]() { spexToggle("##unified", &m_cfg.useUnifiedParams); });
        spexFormRow("瞄准延迟(ms)", [&]() { spexSliderInt("##aimDelay", &m_cfg.aimDelayMs, 0, 500); });
        spexFormRow("动态延迟(±1~10ms)", [&]() { spexToggle("##dynDelay", &m_cfg.dynamicDelayEnabled); });
        spexEndFormTable();
    }
    m_cfg.aimButton = std::clamp(m_cfg.aimButton, 0, 6);
    m_cfg.aimButton2 = std::clamp(m_cfg.aimButton2, 0, 6);
    m_cfg.aimButton3 = std::clamp(m_cfg.aimButton3, 0, 6);
    m_cfg.aimButton4 = std::clamp(m_cfg.aimButton4, 0, 6);
    m_cfg.aimButton5 = std::clamp(m_cfg.aimButton5, 0, 6);
    m_cfg.aimMultiKeyPriorityMode = std::clamp(m_cfg.aimMultiKeyPriorityMode, 0, 2);
    m_cfg.aimRangePercent = std::clamp(m_cfg.aimRangePercent, 10, 100);
    m_cfg.dynamicRangeMaxXPercent = std::clamp(m_cfg.dynamicRangeMaxXPercent, 10, 100);
    m_cfg.dynamicRangeMaxYPercent = std::clamp(m_cfg.dynamicRangeMaxYPercent, 10, 100);
    m_cfg.dynamicRangeMinXPercent = std::clamp(m_cfg.dynamicRangeMinXPercent, 1, m_cfg.dynamicRangeMaxXPercent);
    m_cfg.dynamicRangeMinYPercent = std::clamp(m_cfg.dynamicRangeMinYPercent, 1, m_cfg.dynamicRangeMaxYPercent);
    m_cfg.dynamicRangeRecoverDelayMs = std::clamp(m_cfg.dynamicRangeRecoverDelayMs, 0, 5000);
    m_cfg.aimDelayMs = std::clamp(m_cfg.aimDelayMs, 0, 500);
    spexContentPadEnd();
}

void WhizKidPlugin::drawPidUI() {
    if (!canAccessCoreUi()) return;
    std::lock_guard<std::mutex> lk(m_cfgMutex);
    spexContentPadBegin();
    static const char* kPidAlgNames[] = { "Whiz内置", "复杂模式", "动态阈值", "微分预测", "锁死PID", "自适应控制器", "积分分离PID" };
    if (!m_cfg.useUnifiedParams) ImGui::TextDisabled("统一参数已关闭：请到“按键独立参数”页编辑");
    if (!m_cfg.useUnifiedParams) ImGui::BeginDisabled(true);
    if (spexBeginFormTable("tbl_pid")) {
        spexFormRow("启用PID", [&]() { spexToggle("##pidEn", &m_cfg.pidEnabled); });
        spexFormRow("PID算法", [&]() {
            int alg = std::clamp(m_cfg.pidAlgorithm, 0, 6);
            spexCombo("pidAlg", &alg, kPidAlgNames, IM_ARRAYSIZE(kPidAlgNames));
            m_cfg.pidAlgorithm = alg;
        });
        if (m_cfg.pidAlgorithm == 0) {
            spexFormRow("P_X", [&]() { spexSliderFloat("##pX", &m_cfg.pX, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("I_X", [&]() { spexSliderFloat("##iX", &m_cfg.iX, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("D_X", [&]() { spexSliderFloat("##dX", &m_cfg.dX, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("P_Y", [&]() { spexSliderFloat("##pY", &m_cfg.pY, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("I_Y", [&]() { spexSliderFloat("##iY", &m_cfg.iY, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("D_Y", [&]() { spexSliderFloat("##dY", &m_cfg.dY, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("自适应强度", [&]() { spexSliderFloat("##adp", &m_cfg.adaptiveStrength, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("速度补偿", [&]() { spexSliderFloat("##vel", &m_cfg.velocityGain, 0.0f, 1.0f, "%.5f"); });
        } else if (m_cfg.pidAlgorithm == 1) {
            auto& x = m_cfg.complexPid.axisX;
            auto& y = m_cfg.complexPid.axisY;
            spexFormRow("X-自瞄初速度(KPmin)", [&]() { spexSliderFloat("##cxKpMin", &x.kpMin, 0.0f, 3.0f, "%.5f"); });
            spexFormRow("X-自瞄末速度(KPmax)", [&]() { spexSliderFloat("##cxKpMax", &x.kpMax, 0.0f, 3.0f, "%.5f"); });
            spexFormRow("X-追踪增益(KI)", [&]() { spexSliderFloat("##cxKi", &x.ki, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("X-过冲抑制(KD)", [&]() { spexSliderFloat("##cxKd", &x.kd, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("X-追踪增益上限(IMAX)", [&]() { spexSliderFloat("##cxIMax", &x.iMax, 0.0f, 100.0f, "%.5f"); });
            spexFormRow("X-变化曲线(P)", [&]() { spexSliderFloat("##cxCurve", &x.curveP, 0.0f, 5.0f, "%.5f"); });
            spexFormRow("X-动态时间(ms)", [&]() { spexSliderInt("##cxDynMs", &x.dynamicTimeMs, 0, 2000); });
            spexFormRow("X-时间动态", [&]() { spexToggle("##cxTimeDyn", &x.timeDynamic); });

            spexFormRow("Y-自瞄初速度(KPmin)", [&]() { spexSliderFloat("##cyKpMin", &y.kpMin, 0.0f, 3.0f, "%.5f"); });
            spexFormRow("Y-自瞄末速度(KPmax)", [&]() { spexSliderFloat("##cyKpMax", &y.kpMax, 0.0f, 3.0f, "%.5f"); });
            spexFormRow("Y-追踪增益(KI)", [&]() { spexSliderFloat("##cyKi", &y.ki, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("Y-过冲抑制(KD)", [&]() { spexSliderFloat("##cyKd", &y.kd, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("Y-追踪增益上限(IMAX)", [&]() { spexSliderFloat("##cyIMax", &y.iMax, 0.0f, 100.0f, "%.5f"); });
            spexFormRow("Y-变化曲线(P)", [&]() { spexSliderFloat("##cyCurve", &y.curveP, 0.0f, 5.0f, "%.5f"); });
            spexFormRow("Y-动态时间(ms)", [&]() { spexSliderInt("##cyDynMs", &y.dynamicTimeMs, 0, 2000); });
            spexFormRow("Y-时间动态", [&]() { spexToggle("##cyTimeDyn", &y.timeDynamic); });
        } else if (m_cfg.pidAlgorithm == 2) {
            auto& d = m_cfg.dynamicThresholdPid;
            spexFormRow("动态阈值-自动参数", [&]() { spexToggle("##dtAuto", &d.autoParams); });
            spexFormRow("动态阈值-X/Y独立", [&]() { spexToggle("##dtXYInd", &d.xyIndependent); });
            ImGui::BeginDisabled(d.autoParams);
            if (!d.xyIndependent) {
                spexFormRow("动态阈值-KP", [&]() { spexSliderFloat("##dtKp", &d.kp, 0.00f, 3.00f, "%.5f"); });
                spexFormRow("动态阈值-KI", [&]() { spexSliderFloat("##dtKi", &d.ki, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-KD", [&]() { spexSliderFloat("##dtKd", &d.kd, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-平滑", [&]() { spexSliderFloat("##dtSm", &d.smooth, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-速度倍率", [&]() { spexSliderFloat("##dtSp", &d.speedScale, 0.00f, 5.00f, "%.5f"); });
                spexFormRow("动态阈值-达标阈值", [&]() { spexSliderFloat("##dtHit", &d.hitThreshold, 0.00f, 100.00f, "%.5f"); });
                spexFormRow("动态阈值-最小系数", [&]() { spexSliderFloat("##dtMinF", &d.minFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-最大系数", [&]() { spexSliderFloat("##dtMaxF", &d.maxFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-过渡锐度", [&]() { spexSliderFloat("##dtSharp", &d.transitionSharpness, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-过渡中点", [&]() { spexSliderFloat("##dtMid", &d.transitionMidpoint, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-最少稳定帧", [&]() { spexSliderFloat("##dtStable", &d.minStableFrames, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-误差容限", [&]() { spexSliderFloat("##dtTol", &d.errorTolerance, 0.00f, 50.00f, "%.5f"); });
            } else {
                spexFormRow("动态阈值-X-KP", [&]() { spexSliderFloat("##dtXKp", &d.xKp, 0.00f, 3.00f, "%.5f"); });
                spexFormRow("动态阈值-X-KI", [&]() { spexSliderFloat("##dtXKi", &d.xKi, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-X-KD", [&]() { spexSliderFloat("##dtXKd", &d.xKd, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-X-速度倍率", [&]() { spexSliderFloat("##dtXSp", &d.xSpeedScale, 0.00f, 5.00f, "%.5f"); });
                spexFormRow("动态阈值-X-达标阈值", [&]() { spexSliderFloat("##dtXHit", &d.xHitThreshold, 0.00f, 100.00f, "%.5f"); });
                spexFormRow("动态阈值-X-最小系数", [&]() { spexSliderFloat("##dtXMinF", &d.xMinFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-X-最大系数", [&]() { spexSliderFloat("##dtXMaxF", &d.xMaxFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-X-过渡锐度", [&]() { spexSliderFloat("##dtXSharp", &d.xTransitionSharpness, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-X-过渡中点", [&]() { spexSliderFloat("##dtXMid", &d.xTransitionMidpoint, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-X-最少稳定帧", [&]() { spexSliderFloat("##dtXStable", &d.xMinStableFrames, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-X-误差容限", [&]() { spexSliderFloat("##dtXTol", &d.xErrorTolerance, 0.00f, 50.00f, "%.5f"); });

                spexFormRow("动态阈值-Y-KP", [&]() { spexSliderFloat("##dtYKp", &d.yKp, 0.00f, 3.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-KI", [&]() { spexSliderFloat("##dtYKi", &d.yKi, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-KD", [&]() { spexSliderFloat("##dtYKd", &d.yKd, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-速度倍率", [&]() { spexSliderFloat("##dtYSp", &d.ySpeedScale, 0.00f, 5.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-达标阈值", [&]() { spexSliderFloat("##dtYHit", &d.yHitThreshold, 0.00f, 100.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-最小系数", [&]() { spexSliderFloat("##dtYMinF", &d.yMinFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-最大系数", [&]() { spexSliderFloat("##dtYMaxF", &d.yMaxFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-过渡锐度", [&]() { spexSliderFloat("##dtYSharp", &d.yTransitionSharpness, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-过渡中点", [&]() { spexSliderFloat("##dtYMid", &d.yTransitionMidpoint, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-最少稳定帧", [&]() { spexSliderFloat("##dtYStable", &d.yMinStableFrames, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-误差容限", [&]() { spexSliderFloat("##dtYTol", &d.yErrorTolerance, 0.00f, 50.00f, "%.5f"); });
            }
            ImGui::EndDisabled();
        } else if (m_cfg.pidAlgorithm == 3) {
            auto& d = m_cfg.diffPredictPid;
            spexFormRow("微分预测-自动参数", [&]() { spexToggle("##dpAuto", &d.autoParams); });
            ImGui::BeginDisabled(d.autoParams);
            spexFormRow("微分预测-KP", [&]() { spexSliderFloat("##dpKp", &d.kp, 0.00f, 2.00f, "%.5f"); });
            spexFormRow("微分预测-KI", [&]() { spexSliderFloat("##dpKi", &d.ki, 0.00f, 1.00f, "%.5f"); });
            spexFormRow("微分预测-KD", [&]() { spexSliderFloat("##dpKd", &d.kd, 0.00f, 1.00f, "%.5f"); });
            spexFormRow("微分预测-X权重", [&]() { spexSliderFloat("##dpWx", &d.predWeightX, 0.00f, 2.00f, "%.5f"); });
            spexFormRow("微分预测-Y权重", [&]() { spexSliderFloat("##dpWy", &d.predWeightY, 0.00f, 2.00f, "%.5f"); });
            spexFormRow("微分预测-初始缩放", [&]() { spexSliderFloat("##dpInit", &d.initScale, 0.00f, 1.00f, "%.5f"); });
            spexFormRow("微分预测-爬升时间", [&]() { spexSliderFloat("##dpRamp", &d.rampTime, 0.00f, 2.00f, "%.5f"); });
            spexFormRow("微分预测-输出上限", [&]() { spexSliderFloat("##dpOut", &d.outputMax, 1.00f, 500.00f, "%.5f"); });
            spexFormRow("微分预测-I上限", [&]() { spexSliderFloat("##dpIMax", &d.iMax, 0.00f, 500.00f, "%.5f"); });
            spexFormRow("微分预测-D上限", [&]() { spexSliderFloat("##dpDMax", &d.dMax, 0.00f, 500.00f, "%.5f"); });
            spexFormRow("微分预测-速度平滑", [&]() { spexSliderFloat("##dpAV", &d.alphaVel, 0.00f, 1.00f, "%.5f"); });
            spexFormRow("微分预测-加速度平滑", [&]() { spexSliderFloat("##dpAA", &d.alphaAcc, 0.00f, 1.00f, "%.5f"); });
            spexFormRow("微分预测-最大速度", [&]() { spexSliderFloat("##dpMV", &d.maxVel, 100.00f, 10000.00f, "%.5f"); });
            spexFormRow("微分预测-最大加速度", [&]() { spexSliderFloat("##dpMA", &d.maxAcc, 100.00f, 20000.00f, "%.5f"); });
            ImGui::EndDisabled();
        } else if (m_cfg.pidAlgorithm == 4) {
            auto& lp = m_cfg.lockPid;
            spexFormRow("XY轴参数同步", [&]() { spexToggle("##lpSyncXY", &lp.syncXY); });
            auto syncIf = [&](float& y, float x) { if (lp.syncXY) y = x; };
            spexFormRow("X-KP", [&]() { spexSliderFloat("##lpXKp", &lp.axisX.kp, 0.0f, 5.0f, "%.6f"); syncIf(lp.axisY.kp, lp.axisX.kp); });
            spexFormRow("X-KI", [&]() { spexSliderFloat("##lpXKi", &lp.axisX.ki, 0.0f, 5.0f, "%.6f"); syncIf(lp.axisY.ki, lp.axisX.ki); });
            spexFormRow("X-KD", [&]() { spexSliderFloat("##lpXKd", &lp.axisX.kd, 0.0f, 5.0f, "%.6f"); syncIf(lp.axisY.kd, lp.axisX.kd); });
            spexFormRow("X-预测", [&]() { spexSliderFloat("##lpXPred", &lp.axisX.predict, 0.0f, 5.0f, "%.6f"); syncIf(lp.axisY.predict, lp.axisX.predict); });
            spexFormRow("X-速率", [&]() { spexSliderFloat("##lpXRate", &lp.axisX.rate, 0.0f, 1.0f, "%.6f"); syncIf(lp.axisY.rate, lp.axisX.rate); });

            if (!lp.syncXY) {
                spexFormRow("Y-KP", [&]() { spexSliderFloat("##lpYKp", &lp.axisY.kp, 0.0f, 5.0f, "%.6f"); });
                spexFormRow("Y-KI", [&]() { spexSliderFloat("##lpYKi", &lp.axisY.ki, 0.0f, 5.0f, "%.6f"); });
                spexFormRow("Y-KD", [&]() { spexSliderFloat("##lpYKd", &lp.axisY.kd, 0.0f, 5.0f, "%.6f"); });
                spexFormRow("Y-预测", [&]() { spexSliderFloat("##lpYPred", &lp.axisY.predict, 0.0f, 5.0f, "%.6f"); });
                spexFormRow("Y-速率", [&]() { spexSliderFloat("##lpYRate", &lp.axisY.rate, 0.0f, 1.0f, "%.6f"); });
            } else {
                spexFormRow("Y-KP", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.axisY.kp); });
                spexFormRow("Y-KI", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.axisY.ki); });
                spexFormRow("Y-KD", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.axisY.kd); });
                spexFormRow("Y-预测", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.axisY.predict); });
                spexFormRow("Y-速率", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.axisY.rate); });
            }

            spexFormRow("X-比例限幅", [&]() { spexSliderInt("##lpXKpLim", &lp.baseX.kpLimit, 0, 20000); if (lp.syncXY) lp.baseY.kpLimit = lp.baseX.kpLimit; });
            spexFormRow("X-积分限幅", [&]() { spexSliderInt("##lpXKiLim", &lp.baseX.kiLimit, 0, 20000); if (lp.syncXY) lp.baseY.kiLimit = lp.baseX.kiLimit; });
            spexFormRow("X-微分限幅", [&]() { spexSliderInt("##lpXKdLim", &lp.baseX.kdLimit, 0, 20000); if (lp.syncXY) lp.baseY.kdLimit = lp.baseX.kdLimit; });
            spexFormRow("X-整体限幅", [&]() { spexSliderInt("##lpXLim", &lp.baseX.limit, 0, 20000); if (lp.syncXY) lp.baseY.limit = lp.baseX.limit; });
            spexFormRow("X-预测速率", [&]() { spexSliderFloat("##lpXKiRate", &lp.baseX.kiRate, 0.0f, 1.0f, "%.6f"); if (lp.syncXY) lp.baseY.kiRate = lp.baseX.kiRate; });
            spexFormRow("X-积分+预测死区", [&]() { spexSliderFloat("##lpXDead", &lp.baseX.kiDeadband, 0.0f, 200.0f, "%.6f"); if (lp.syncXY) lp.baseY.kiDeadband = lp.baseX.kiDeadband; });

            if (!lp.syncXY) {
                spexFormRow("Y-比例限幅", [&]() { spexSliderInt("##lpYKpLim", &lp.baseY.kpLimit, 0, 20000); });
                spexFormRow("Y-积分限幅", [&]() { spexSliderInt("##lpYKiLim", &lp.baseY.kiLimit, 0, 20000); });
                spexFormRow("Y-微分限幅", [&]() { spexSliderInt("##lpYKdLim", &lp.baseY.kdLimit, 0, 20000); });
                spexFormRow("Y-整体限幅", [&]() { spexSliderInt("##lpYLim", &lp.baseY.limit, 0, 20000); });
                spexFormRow("Y-预测速率", [&]() { spexSliderFloat("##lpYKiRate", &lp.baseY.kiRate, 0.0f, 1.0f, "%.6f"); });
                spexFormRow("Y-积分+预测死区", [&]() { spexSliderFloat("##lpYDead", &lp.baseY.kiDeadband, 0.0f, 200.0f, "%.6f"); });
            } else {
                spexFormRow("Y-比例限幅", [&]() { ImGui::Text(" %d (同步X轴)", lp.baseY.kpLimit); });
                spexFormRow("Y-积分限幅", [&]() { ImGui::Text(" %d (同步X轴)", lp.baseY.kiLimit); });
                spexFormRow("Y-微分限幅", [&]() { ImGui::Text(" %d (同步X轴)", lp.baseY.kdLimit); });
                spexFormRow("Y-整体限幅", [&]() { ImGui::Text(" %d (同步X轴)", lp.baseY.limit); });
                spexFormRow("Y-预测速率", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.baseY.kiRate); });
                spexFormRow("Y-积分+预测死区", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.baseY.kiDeadband); });
            }
        } else if (m_cfg.pidAlgorithm == 5) {
            auto& a = m_cfg.axiomPid;
            spexFormRow("X-P", [&]() { spexSliderFloat("##axKpX", &a.kpX, 0.0f, 3.0f, "%.5f"); });
            spexFormRow("X-I", [&]() { spexSliderFloat("##axKiX", &a.kiX, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("X-D", [&]() { spexSliderFloat("##axKdX", &a.kdX, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("Y-P", [&]() { spexSliderFloat("##axKpY", &a.kpY, 0.0f, 3.0f, "%.5f"); });
            spexFormRow("Y-I", [&]() { spexSliderFloat("##axKiY", &a.kiY, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("Y-D", [&]() { spexSliderFloat("##axKdY", &a.kdY, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("自适应-X积分上限", [&]() { spexSliderFloat("##axICX", &a.integralClampX, 0.0f, 5000.0f, "%.1f"); });
            spexFormRow("自适应-Y积分上限", [&]() { spexSliderFloat("##axICY", &a.integralClampY, 0.0f, 5000.0f, "%.1f"); });
            spexFormRow("动态P", [&]() { spexToggle("##axDynKp", &a.dynamicKpEnabled); });
            ImGui::BeginDisabled(!a.dynamicKpEnabled);
            spexFormRow("动态P强度", [&]() { spexSliderFloat("##axDynKpS", &a.dynamicKpStrength, 0.0f, 1.0f, "%.2f"); });
            ImGui::EndDisabled();
            spexFormRow("启用Y轴速度归零", [&]() { spexToggle("##axYZEn", &a.yAxisZeroEnabled); });
            ImGui::BeginDisabled(!a.yAxisZeroEnabled);
            spexFormRow("Y轴归零延迟(秒)", [&]() { spexSliderFloat("##axYZDelay", &a.yAxisZeroDelaySec, 0.0f, 2.0f, "%.2f"); });
            ImGui::EndDisabled();
        } else if (m_cfg.pidAlgorithm == 6) {
            auto& o = m_cfg.openSourcePid;
            spexFormRow("分离PID-X Kp", [&]() { spexSliderFloat("##opKpX", &o.kpX, 0.0f, 2.0f, "%.5f"); });
            spexFormRow("分离PID-X Ki", [&]() { spexSliderFloat("##opKiX", &o.kiX, 0.0f, 0.5f, "%.5f"); });
            spexFormRow("分离PID-X Kd", [&]() { spexSliderFloat("##opKdX", &o.kdX, 0.0f, 2.0f, "%.5f"); });
            spexFormRow("分离PID-Y Kp", [&]() { spexSliderFloat("##opKpY", &o.kpY, 0.0f, 2.0f, "%.5f"); });
            spexFormRow("分离PID-Y Ki", [&]() { spexSliderFloat("##opKiY", &o.kiY, 0.0f, 0.5f, "%.5f"); });
            spexFormRow("分离PID-Y Kd", [&]() { spexSliderFloat("##opKdY", &o.kdY, 0.0f, 2.0f, "%.5f"); });
            spexFormRow("输出限幅", [&]() { spexSliderFloat("##opOutLim", &o.outputLimit, 1.0f, 500.0f, "%.1f"); });
            spexFormRow("积分限幅", [&]() { spexSliderFloat("##opIntLim", &o.integralLimit, 1.0f, 2000.0f, "%.1f"); });
            spexFormRow("误差死区", [&]() { spexSliderFloat("##opDead", &o.deadZone, 0.0f, 32.0f, "%.2f"); });
            spexFormRow("积分项死区", [&]() { spexSliderFloat("##opIntDead", &o.integralDeadzone, 0.0f, 200.0f, "%.2f"); });
            spexFormRow("积分门控阈值", [&]() { spexSliderFloat("##opIgTh", &o.integralGainThreshold, 1.0f, 200.0f, "%.1f"); });
            spexFormRow("积分门控速率", [&]() { spexSliderFloat("##opIgRt", &o.integralGainRate, 0.001f, 0.2f, "%.4f"); });
        }
        spexEndFormTable();
    }
    m_cfg.pidAlgorithm = std::clamp(m_cfg.pidAlgorithm, 0, 6);
    m_cfg.complexPid.axisX.kpMax = std::max(m_cfg.complexPid.axisX.kpMin, m_cfg.complexPid.axisX.kpMax);
    m_cfg.complexPid.axisY.kpMax = std::max(m_cfg.complexPid.axisY.kpMin, m_cfg.complexPid.axisY.kpMax);
    if (!m_cfg.useUnifiedParams) ImGui::EndDisabled();
    spexContentPadEnd();
}

void WhizKidPlugin::drawButtonParamsUI() {
    if (!canAccessCoreUi()) return;
    std::lock_guard<std::mutex> lk(m_cfgMutex);
    spexContentPadBegin();
    static const char* kPidAlgNames[] = { "Whiz内置", "复杂模式", "动态阈值", "微分预测", "锁死PID", "自适应控制器", "积分分离PID" };
    if (m_cfg.manualModeEnabled) {
        ImGui::TextDisabled("手搓模式已开启：按键独立参数已锁定（统一使用全局参数）。");
        ImGui::BeginDisabled(true);
    }
    if (m_cfg.useUnifiedParams) ImGui::TextDisabled("当前参数来源：全局");
    else ImGui::TextDisabled("当前参数来源：按键独立（以当前页参数按键为准）");
    ImGui::Separator();
    spexFormInsetBegin();
    if (m_cfg.useUnifiedParams) {
        ImGui::TextDisabled("当前为统一参数模式，关闭后可编辑按键独立参数。");
        spexFormInsetEnd();
        spexContentPadEnd();
        if (m_cfg.manualModeEnabled) ImGui::EndDisabled();
        return;
    }
    static const int keys[] = {1, 2, 3, 4, 5, 6};
    static const char* names[] = {"左键", "右键", "中键", "侧键1", "侧键2", "Shift"};
    static int sel = 0;
    m_buttonParamsSelectedKey = std::clamp(m_buttonParamsSelectedKey, 1, 6);
    for (int i = 0; i < static_cast<int>(IM_ARRAYSIZE(keys)); ++i) {
        if (keys[i] == m_buttonParamsSelectedKey) {
            sel = i;
            break;
        }
    }
    if (spexBeginFormTable("tbl_btnparams")) {
        spexFormRow("参数按键", [&]() { spexCombo("bpKey", &sel, names, IM_ARRAYSIZE(names)); });
        sel = std::clamp(sel, 0, static_cast<int>(IM_ARRAYSIZE(keys)) - 1);
        const int key = keys[sel];
        m_buttonParamsSelectedKey = key;
        auto& p = m_cfg.buttonParams[key];
        spexFormRow("启用PID", [&]() { spexToggle("##bpPidEn", &p.pidEnabled); });
        spexFormRow("PID算法", [&]() {
            int alg = std::clamp(p.pidAlgorithm, 0, 6);
            spexCombo("bpPidAlg", &alg, kPidAlgNames, IM_ARRAYSIZE(kPidAlgNames));
            p.pidAlgorithm = alg;
        });
        if (p.pidAlgorithm == 0) {
            spexFormRow("P_X", [&]() { spexSliderFloat("##bpPX", &p.pX, 0.0f, 1.0f); });
            spexFormRow("I_X", [&]() { spexSliderFloat("##bpIX", &p.iX, 0.0f, 1.0f); });
            spexFormRow("D_X", [&]() { spexSliderFloat("##bpDX", &p.dX, 0.0f, 1.0f); });
            spexFormRow("P_Y", [&]() { spexSliderFloat("##bpPY", &p.pY, 0.0f, 1.0f); });
            spexFormRow("I_Y", [&]() { spexSliderFloat("##bpIY", &p.iY, 0.0f, 1.0f); });
            spexFormRow("D_Y", [&]() { spexSliderFloat("##bpDY", &p.dY, 0.0f, 1.0f); });
            spexFormRow("自适应强度", [&]() { spexSliderFloat("##bpAdp", &p.adaptiveStrength, 0.0f, 1.0f); });
            spexFormRow("速度补偿", [&]() { spexSliderFloat("##bpVel", &p.velocityGain, 0.0f, 1.0f); });
        } else if (p.pidAlgorithm == 1) {
            spexFormRow("X-自瞄初速度(KPmin)", [&]() { spexSliderFloat("##bpCxKpMin", &p.complexPid.axisX.kpMin, 0.0f, 3.0f); });
            spexFormRow("X-自瞄末速度(KPmax)", [&]() { spexSliderFloat("##bpCxKpMax", &p.complexPid.axisX.kpMax, 0.0f, 3.0f); });
            spexFormRow("X-追踪增益(KI)", [&]() { spexSliderFloat("##bpCxKi", &p.complexPid.axisX.ki, 0.0f, 1.0f); });
            spexFormRow("X-过冲抑制(KD)", [&]() { spexSliderFloat("##bpCxKd", &p.complexPid.axisX.kd, 0.0f, 1.0f); });
            spexFormRow("X-追踪增益上限(IMAX)", [&]() { spexSliderFloat("##bpCxIMax", &p.complexPid.axisX.iMax, 0.0f, 100.0f); });
            spexFormRow("X-变化曲线(P)", [&]() { spexSliderFloat("##bpCxP", &p.complexPid.axisX.curveP, 0.0f, 5.0f); });
            spexFormRow("X-动态时间(ms)", [&]() { spexSliderInt("##bpCxT", &p.complexPid.axisX.dynamicTimeMs, 0, 2000); });
            spexFormRow("X-时间动态", [&]() { spexToggle("##bpCxTd", &p.complexPid.axisX.timeDynamic); });

            spexFormRow("Y-自瞄初速度(KPmin)", [&]() { spexSliderFloat("##bpCyKpMin", &p.complexPid.axisY.kpMin, 0.0f, 3.0f); });
            spexFormRow("Y-自瞄末速度(KPmax)", [&]() { spexSliderFloat("##bpCyKpMax", &p.complexPid.axisY.kpMax, 0.0f, 3.0f); });
            spexFormRow("Y-追踪增益(KI)", [&]() { spexSliderFloat("##bpCyKi", &p.complexPid.axisY.ki, 0.0f, 1.0f); });
            spexFormRow("Y-过冲抑制(KD)", [&]() { spexSliderFloat("##bpCyKd", &p.complexPid.axisY.kd, 0.0f, 1.0f); });
            spexFormRow("Y-追踪增益上限(IMAX)", [&]() { spexSliderFloat("##bpCyIMax", &p.complexPid.axisY.iMax, 0.0f, 100.0f); });
            spexFormRow("Y-变化曲线(P)", [&]() { spexSliderFloat("##bpCyP", &p.complexPid.axisY.curveP, 0.0f, 5.0f); });
            spexFormRow("Y-动态时间(ms)", [&]() { spexSliderInt("##bpCyT", &p.complexPid.axisY.dynamicTimeMs, 0, 2000); });
            spexFormRow("Y-时间动态", [&]() { spexToggle("##bpCyTd", &p.complexPid.axisY.timeDynamic); });
        } else if (p.pidAlgorithm == 2) {
            auto& d = p.dynamicThresholdPid;
            spexFormRow("动态阈值-自动参数", [&]() { spexToggle("##bpDtAuto", &d.autoParams); });
            spexFormRow("动态阈值-X/Y独立", [&]() { spexToggle("##bpDtXYInd", &d.xyIndependent); });
            ImGui::BeginDisabled(d.autoParams);
            if (!d.xyIndependent) {
                spexFormRow("动态阈值-KP", [&]() { spexSliderFloat("##bpDtKp", &d.kp, 0.00f, 3.00f, "%.5f"); });
                spexFormRow("动态阈值-KI", [&]() { spexSliderFloat("##bpDtKi", &d.ki, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-KD", [&]() { spexSliderFloat("##bpDtKd", &d.kd, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-平滑", [&]() { spexSliderFloat("##bpDtSm", &d.smooth, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-速度倍率", [&]() { spexSliderFloat("##bpDtSp", &d.speedScale, 0.00f, 5.00f, "%.5f"); });
                spexFormRow("动态阈值-达标阈值", [&]() { spexSliderFloat("##bpDtHit", &d.hitThreshold, 0.00f, 100.00f, "%.5f"); });
                spexFormRow("动态阈值-最小系数", [&]() { spexSliderFloat("##bpDtMinF", &d.minFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-最大系数", [&]() { spexSliderFloat("##bpDtMaxF", &d.maxFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-过渡锐度", [&]() { spexSliderFloat("##bpDtSharp", &d.transitionSharpness, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-过渡中点", [&]() { spexSliderFloat("##bpDtMid", &d.transitionMidpoint, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-最少稳定帧", [&]() { spexSliderFloat("##bpDtStable", &d.minStableFrames, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-误差容限", [&]() { spexSliderFloat("##bpDtTol", &d.errorTolerance, 0.00f, 50.00f, "%.5f"); });
            } else {
                spexFormRow("动态阈值-X-KP", [&]() { spexSliderFloat("##bpDtXKp", &d.xKp, 0.00f, 3.00f, "%.5f"); });
                spexFormRow("动态阈值-X-KI", [&]() { spexSliderFloat("##bpDtXKi", &d.xKi, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-X-KD", [&]() { spexSliderFloat("##bpDtXKd", &d.xKd, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-X-速度倍率", [&]() { spexSliderFloat("##bpDtXSp", &d.xSpeedScale, 0.00f, 5.00f, "%.5f"); });
                spexFormRow("动态阈值-X-达标阈值", [&]() { spexSliderFloat("##bpDtXHit", &d.xHitThreshold, 0.00f, 100.00f, "%.5f"); });
                spexFormRow("动态阈值-X-最小系数", [&]() { spexSliderFloat("##bpDtXMinF", &d.xMinFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-X-最大系数", [&]() { spexSliderFloat("##bpDtXMaxF", &d.xMaxFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-X-过渡锐度", [&]() { spexSliderFloat("##bpDtXSharp", &d.xTransitionSharpness, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-X-过渡中点", [&]() { spexSliderFloat("##bpDtXMid", &d.xTransitionMidpoint, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-X-最少稳定帧", [&]() { spexSliderFloat("##bpDtXStable", &d.xMinStableFrames, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-X-误差容限", [&]() { spexSliderFloat("##bpDtXTol", &d.xErrorTolerance, 0.00f, 50.00f, "%.5f"); });

                spexFormRow("动态阈值-Y-KP", [&]() { spexSliderFloat("##bpDtYKp", &d.yKp, 0.00f, 3.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-KI", [&]() { spexSliderFloat("##bpDtYKi", &d.yKi, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-KD", [&]() { spexSliderFloat("##bpDtYKd", &d.yKd, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-速度倍率", [&]() { spexSliderFloat("##bpDtYSp", &d.ySpeedScale, 0.00f, 5.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-达标阈值", [&]() { spexSliderFloat("##bpDtYHit", &d.yHitThreshold, 0.00f, 100.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-最小系数", [&]() { spexSliderFloat("##bpDtYMinF", &d.yMinFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-最大系数", [&]() { spexSliderFloat("##bpDtYMaxF", &d.yMaxFactor, 0.00f, 10.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-过渡锐度", [&]() { spexSliderFloat("##bpDtYSharp", &d.yTransitionSharpness, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-过渡中点", [&]() { spexSliderFloat("##bpDtYMid", &d.yTransitionMidpoint, 0.00f, 1.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-最少稳定帧", [&]() { spexSliderFloat("##bpDtYStable", &d.yMinStableFrames, 0.00f, 20.00f, "%.5f"); });
                spexFormRow("动态阈值-Y-误差容限", [&]() { spexSliderFloat("##bpDtYTol", &d.yErrorTolerance, 0.00f, 50.00f, "%.5f"); });
            }
            ImGui::EndDisabled();
        } else if (p.pidAlgorithm == 3) {
            auto& d = p.diffPredictPid;
            spexFormRow("微分预测-自动参数", [&]() { spexToggle("##bpDpAuto", &d.autoParams); });
            ImGui::BeginDisabled(d.autoParams);
            spexFormRow("微分预测-KP", [&]() { spexSliderFloat("##bpDpKp", &d.kp, 0.00f, 2.00f, "%.5f"); });
            spexFormRow("微分预测-KI", [&]() { spexSliderFloat("##bpDpKi", &d.ki, 0.00f, 1.00f, "%.5f"); });
            spexFormRow("微分预测-KD", [&]() { spexSliderFloat("##bpDpKd", &d.kd, 0.00f, 1.00f, "%.5f"); });
            spexFormRow("微分预测-X权重", [&]() { spexSliderFloat("##bpDpWx", &d.predWeightX, 0.00f, 2.00f, "%.5f"); });
            spexFormRow("微分预测-Y权重", [&]() { spexSliderFloat("##bpDpWy", &d.predWeightY, 0.00f, 2.00f, "%.5f"); });
            spexFormRow("微分预测-初始缩放", [&]() { spexSliderFloat("##bpDpInit", &d.initScale, 0.00f, 1.00f, "%.5f"); });
            spexFormRow("微分预测-爬升时间", [&]() { spexSliderFloat("##bpDpRamp", &d.rampTime, 0.00f, 2.00f, "%.5f"); });
            spexFormRow("微分预测-输出上限", [&]() { spexSliderFloat("##bpDpOut", &d.outputMax, 1.00f, 500.00f, "%.5f"); });
            spexFormRow("微分预测-I上限", [&]() { spexSliderFloat("##bpDpIMax", &d.iMax, 0.00f, 500.00f, "%.5f"); });
            spexFormRow("微分预测-D上限", [&]() { spexSliderFloat("##bpDpDMax", &d.dMax, 0.00f, 500.00f, "%.5f"); });
            spexFormRow("微分预测-速度平滑", [&]() { spexSliderFloat("##bpDpAV", &d.alphaVel, 0.00f, 1.00f, "%.5f"); });
            spexFormRow("微分预测-加速度平滑", [&]() { spexSliderFloat("##bpDpAA", &d.alphaAcc, 0.00f, 1.00f, "%.5f"); });
            spexFormRow("微分预测-最大速度", [&]() { spexSliderFloat("##bpDpMV", &d.maxVel, 100.00f, 10000.00f, "%.5f"); });
            spexFormRow("微分预测-最大加速度", [&]() { spexSliderFloat("##bpDpMA", &d.maxAcc, 100.00f, 20000.00f, "%.5f"); });
            ImGui::EndDisabled();
        } else if (p.pidAlgorithm == 4) {
            auto& lp = p.lockPid;
            spexFormRow("XY轴参数同步", [&]() { spexToggle("##bpLpSyncXY", &lp.syncXY); });
            auto syncIf = [&](float& y, float x) { if (lp.syncXY) y = x; };
            spexFormRow("X-KP", [&]() { spexSliderFloat("##bpLpXKp", &lp.axisX.kp, 0.0f, 5.0f, "%.6f"); syncIf(lp.axisY.kp, lp.axisX.kp); });
            spexFormRow("X-KI", [&]() { spexSliderFloat("##bpLpXKi", &lp.axisX.ki, 0.0f, 5.0f, "%.6f"); syncIf(lp.axisY.ki, lp.axisX.ki); });
            spexFormRow("X-KD", [&]() { spexSliderFloat("##bpLpXKd", &lp.axisX.kd, 0.0f, 5.0f, "%.6f"); syncIf(lp.axisY.kd, lp.axisX.kd); });
            spexFormRow("X-预测", [&]() { spexSliderFloat("##bpLpXPred", &lp.axisX.predict, 0.0f, 5.0f, "%.6f"); syncIf(lp.axisY.predict, lp.axisX.predict); });
            spexFormRow("X-速率", [&]() { spexSliderFloat("##bpLpXRate", &lp.axisX.rate, 0.0f, 1.0f, "%.6f"); syncIf(lp.axisY.rate, lp.axisX.rate); });

            if (!lp.syncXY) {
                spexFormRow("Y-KP", [&]() { spexSliderFloat("##bpLpYKp", &lp.axisY.kp, 0.0f, 5.0f, "%.6f"); });
                spexFormRow("Y-KI", [&]() { spexSliderFloat("##bpLpYKi", &lp.axisY.ki, 0.0f, 5.0f, "%.6f"); });
                spexFormRow("Y-KD", [&]() { spexSliderFloat("##bpLpYKd", &lp.axisY.kd, 0.0f, 5.0f, "%.6f"); });
                spexFormRow("Y-预测", [&]() { spexSliderFloat("##bpLpYPred", &lp.axisY.predict, 0.0f, 5.0f, "%.6f"); });
                spexFormRow("Y-速率", [&]() { spexSliderFloat("##bpLpYRate", &lp.axisY.rate, 0.0f, 1.0f, "%.6f"); });
            } else {
                spexFormRow("Y-KP", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.axisY.kp); });
                spexFormRow("Y-KI", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.axisY.ki); });
                spexFormRow("Y-KD", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.axisY.kd); });
                spexFormRow("Y-预测", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.axisY.predict); });
                spexFormRow("Y-速率", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.axisY.rate); });
            }

            spexFormRow("X-比例限幅", [&]() { spexSliderInt("##bpLpXKpLim", &lp.baseX.kpLimit, 0, 20000); if (lp.syncXY) lp.baseY.kpLimit = lp.baseX.kpLimit; });
            spexFormRow("X-积分限幅", [&]() { spexSliderInt("##bpLpXKiLim", &lp.baseX.kiLimit, 0, 20000); if (lp.syncXY) lp.baseY.kiLimit = lp.baseX.kiLimit; });
            spexFormRow("X-微分限幅", [&]() { spexSliderInt("##bpLpXKdLim", &lp.baseX.kdLimit, 0, 20000); if (lp.syncXY) lp.baseY.kdLimit = lp.baseX.kdLimit; });
            spexFormRow("X-整体限幅", [&]() { spexSliderInt("##bpLpXLim", &lp.baseX.limit, 0, 20000); if (lp.syncXY) lp.baseY.limit = lp.baseX.limit; });
            spexFormRow("X-预测速率", [&]() { spexSliderFloat("##bpLpXKiRate", &lp.baseX.kiRate, 0.0f, 1.0f, "%.6f"); if (lp.syncXY) lp.baseY.kiRate = lp.baseX.kiRate; });
            spexFormRow("X-积分+预测死区", [&]() { spexSliderFloat("##bpLpXDead", &lp.baseX.kiDeadband, 0.0f, 200.0f, "%.6f"); if (lp.syncXY) lp.baseY.kiDeadband = lp.baseX.kiDeadband; });

            if (!lp.syncXY) {
                spexFormRow("Y-比例限幅", [&]() { spexSliderInt("##bpLpYKpLim", &lp.baseY.kpLimit, 0, 20000); });
                spexFormRow("Y-积分限幅", [&]() { spexSliderInt("##bpLpYKiLim", &lp.baseY.kiLimit, 0, 20000); });
                spexFormRow("Y-微分限幅", [&]() { spexSliderInt("##bpLpYKdLim", &lp.baseY.kdLimit, 0, 20000); });
                spexFormRow("Y-整体限幅", [&]() { spexSliderInt("##bpLpYLim", &lp.baseY.limit, 0, 20000); });
                spexFormRow("Y-预测速率", [&]() { spexSliderFloat("##bpLpYKiRate", &lp.baseY.kiRate, 0.0f, 1.0f, "%.6f"); });
                spexFormRow("Y-积分+预测死区", [&]() { spexSliderFloat("##bpLpYDead", &lp.baseY.kiDeadband, 0.0f, 200.0f, "%.6f"); });
            } else {
                spexFormRow("Y-比例限幅", [&]() { ImGui::Text(" %d (同步X轴)", lp.baseY.kpLimit); });
                spexFormRow("Y-积分限幅", [&]() { ImGui::Text(" %d (同步X轴)", lp.baseY.kiLimit); });
                spexFormRow("Y-微分限幅", [&]() { ImGui::Text(" %d (同步X轴)", lp.baseY.kdLimit); });
                spexFormRow("Y-整体限幅", [&]() { ImGui::Text(" %d (同步X轴)", lp.baseY.limit); });
                spexFormRow("Y-预测速率", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.baseY.kiRate); });
                spexFormRow("Y-积分+预测死区", [&]() { ImGui::Text(" %.6f (同步X轴)", lp.baseY.kiDeadband); });
            }
        } else if (p.pidAlgorithm == 5) {
            auto& a = p.axiomPid;
            spexFormRow("X-P", [&]() { spexSliderFloat("##bpAxKpX", &a.kpX, 0.0f, 3.0f, "%.5f"); });
            spexFormRow("X-I", [&]() { spexSliderFloat("##bpAxKiX", &a.kiX, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("X-D", [&]() { spexSliderFloat("##bpAxKdX", &a.kdX, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("Y-P", [&]() { spexSliderFloat("##bpAxKpY", &a.kpY, 0.0f, 3.0f, "%.5f"); });
            spexFormRow("Y-I", [&]() { spexSliderFloat("##bpAxKiY", &a.kiY, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("Y-D", [&]() { spexSliderFloat("##bpAxKdY", &a.kdY, 0.0f, 1.0f, "%.5f"); });
            spexFormRow("自适应-X积分上限", [&]() { spexSliderFloat("##bpAxICX", &a.integralClampX, 0.0f, 5000.0f, "%.1f"); });
            spexFormRow("自适应-Y积分上限", [&]() { spexSliderFloat("##bpAxICY", &a.integralClampY, 0.0f, 5000.0f, "%.1f"); });
            spexFormRow("动态P", [&]() { spexToggle("##bpAxDynKp", &a.dynamicKpEnabled); });
            ImGui::BeginDisabled(!a.dynamicKpEnabled);
            spexFormRow("动态P强度", [&]() { spexSliderFloat("##bpAxDynKpS", &a.dynamicKpStrength, 0.0f, 1.0f, "%.2f"); });
            ImGui::EndDisabled();
            spexFormRow("启用Y轴速度归零", [&]() { spexToggle("##bpAxYZEn", &a.yAxisZeroEnabled); });
            ImGui::BeginDisabled(!a.yAxisZeroEnabled);
            spexFormRow("Y轴归零延迟(秒)", [&]() { spexSliderFloat("##bpAxYZDelay", &a.yAxisZeroDelaySec, 0.0f, 2.0f, "%.2f"); });
            ImGui::EndDisabled();
        } else if (p.pidAlgorithm == 6) {
            auto& o = p.openSourcePid;
            spexFormRow("分离PID-X Kp", [&]() { spexSliderFloat("##bpOpKpX", &o.kpX, 0.0f, 2.0f, "%.5f"); });
            spexFormRow("分离PID-X Ki", [&]() { spexSliderFloat("##bpOpKiX", &o.kiX, 0.0f, 0.5f, "%.5f"); });
            spexFormRow("分离PID-X Kd", [&]() { spexSliderFloat("##bpOpKdX", &o.kdX, 0.0f, 2.0f, "%.5f"); });
            spexFormRow("分离PID-Y Kp", [&]() { spexSliderFloat("##bpOpKpY", &o.kpY, 0.0f, 2.0f, "%.5f"); });
            spexFormRow("分离PID-Y Ki", [&]() { spexSliderFloat("##bpOpKiY", &o.kiY, 0.0f, 0.5f, "%.5f"); });
            spexFormRow("分离PID-Y Kd", [&]() { spexSliderFloat("##bpOpKdY", &o.kdY, 0.0f, 2.0f, "%.5f"); });
            spexFormRow("输出限幅", [&]() { spexSliderFloat("##bpOpOutLim", &o.outputLimit, 1.0f, 500.0f, "%.1f"); });
            spexFormRow("积分限幅", [&]() { spexSliderFloat("##bpOpIntLim", &o.integralLimit, 1.0f, 2000.0f, "%.1f"); });
            spexFormRow("误差死区", [&]() { spexSliderFloat("##bpOpDead", &o.deadZone, 0.0f, 32.0f, "%.2f"); });
            spexFormRow("积分项死区", [&]() { spexSliderFloat("##bpOpIntDead", &o.integralDeadzone, 0.0f, 200.0f, "%.2f"); });
            spexFormRow("积分门控阈值", [&]() { spexSliderFloat("##bpOpIgTh", &o.integralGainThreshold, 1.0f, 200.0f, "%.1f"); });
            spexFormRow("积分门控速率", [&]() { spexSliderFloat("##bpOpIgRt", &o.integralGainRate, 0.001f, 0.2f, "%.4f"); });
        }
        spexFormRow("固定范围", [&]() {
            bool fixed = !p.dynamicRangeEnabled;
            spexToggle("##bpFixedRange", &fixed);
            p.dynamicRangeEnabled = !fixed;
        });
        spexFormRow("动态范围", [&]() {
            bool dyn = p.dynamicRangeEnabled;
            spexToggle("##bpDynRange", &dyn);
            p.dynamicRangeEnabled = dyn;
        });
        if (!p.dynamicRangeEnabled) {
            spexFormRow("自瞄范围(%)", [&]() { spexSliderInt("##bpRng", &p.aimRangePercent, 10, 100); });
        } else {
            spexFormRow("动态最大X(%)", [&]() { spexSliderInt("##bpDrMaxX", &p.dynamicRangeMaxXPercent, 10, 100); });
            spexFormRow("动态最大Y(%)", [&]() { spexSliderInt("##bpDrMaxY", &p.dynamicRangeMaxYPercent, 10, 100); });
            spexFormRow("动态最小X(%)", [&]() { spexSliderInt("##bpDrMinX", &p.dynamicRangeMinXPercent, 1, 100); });
            spexFormRow("动态最小Y(%)", [&]() { spexSliderInt("##bpDrMinY", &p.dynamicRangeMinYPercent, 1, 100); });
            spexFormRow("恢复延迟(ms)", [&]() { spexSliderInt("##bpDrRec", &p.dynamicRangeRecoverDelayMs, 0, 5000); });
            spexFormRow("动态范围提示", [&]() { ImGui::TextDisabled("锁定后收缩到最小范围；丢失目标后按恢复延迟回到最大范围（0=立即恢复）。"); });
        }
        spexFormRow("最大移动像素", [&]() { spexSliderInt("##bpMax", &p.maxPixels, 1, 500); });
        spexFormRow("目标粘性", [&]() { spexSliderInt("##bpStick", &p.targetStickiness, 0, 100); });
        spexFormRow("锁死加速", [&]() { spexToggle("##bpLockEn", &p.lockOnEnabled); });
        spexFormRow("锁死距离", [&]() { spexSliderInt("##bpLockDist", &p.lockOnDistance, 1, 100); });
        spexFormRow("锁死倍率", [&]() { spexSliderFloat("##bpLockMul", &p.lockOnMultiplier, 1.0f, 10.0f, "%.3f"); });
        spexFormRow("防抖", [&]() { spexToggle("##bpDebEn", &p.debounceEnabled); });
        spexFormRow("防抖阈值", [&]() { spexSliderInt("##bpDeb", &p.debounceSize, 0, 50); });
        spexFormRow("亚像素累积", [&]() { spexToggle("##bpSub", &p.subPixelEnabled); });
        spexFormRow("跟踪启用", [&]() { spexToggle("##bpTrackEn", &p.trackEnabled); });
        if (p.trackEnabled) {
            spexFormRow("跟踪方案", [&]() {
                const char* items[] = {"默认追踪", "新追踪"};
                int b = std::clamp(p.trackBackend, 0, 1);
                if (ImGui::Combo("##bpTrkBack", &b, items, IM_ARRAYSIZE(items)))
                    p.trackBackend = b;
            });
            spexFormRow("目标切换冷却(ms)", [&]() { spexSliderInt("##bpSwCd", &p.targetSwitchCooldownMs, 0, 500); });
            spexFormRow("切换领先阈值(%)", [&]() { spexSliderInt("##bpSwLead", &p.targetSwitchLeadPercent, 0, 100); });
            spexFormRow("单一目标模式", [&]() { spexToggle("##bpPrefNear", &p.preferNearestCrosshair); });
            if (p.trackBackend == 0) {
                spexFormRow("最大丢失(帧)", [&]() { spexSliderInt("##bpMiss", &p.maxMissFrames, 0, 60); });
                spexFormRow("保持锁定(帧)", [&]() { spexSliderInt("##bpKeep", &p.keepLockedMiss, 0, 60); });
                spexFormRow("最小 IoU", [&]() { spexSliderFloat("##bpIou", &p.minIou, 0.0f, 1.0f); });
                spexFormRow("最大归一距离", [&]() { spexSliderFloat("##bpNd", &p.maxNormDist, 0.0f, 1.0f); });
            } else {
                spexFormRow("确认稳定所需帧数", [&]() { spexSliderInt("##bpRefGen", &p.refGenerate, 1, 30); });
                spexFormRow("未匹配删除延迟(帧)", [&]() { spexSliderInt("##bpRefTerm", &p.refTerminate, 1, 60); });
                spexFormRow("水平速度噪声", [&]() { spexSliderFloat("##bpRefVx", &p.refVxNoise, 0.01f, 50.0f, "%.3f"); });
                spexFormRow("垂直速度噪声", [&]() { spexSliderFloat("##bpRefVy", &p.refVyNoise, 0.01f, 50.0f, "%.3f"); });
                spexFormRow("框宽变化噪声", [&]() { spexSliderFloat("##bpRefW", &p.refWNoise, 1e-4f, 1.0f, "%.4f"); });
                spexFormRow("框高变化噪声", [&]() { spexSliderFloat("##bpRefH", &p.refHNoise, 1e-4f, 1.0f, "%.4f"); });
                spexFormRow("检测量测噪声", [&]() { spexSliderFloat("##bpRefR", &p.refRStd, 0.1f, 50.0f, "%.3f"); });
            }
        }
        spexEndFormTable();
    }
    spexFormInsetEnd();
    spexContentPadEnd();
    if (m_cfg.manualModeEnabled) ImGui::EndDisabled();
}

void WhizKidPlugin::drawTargetUI() {
    if (!canAccessCoreUi()) return;
    std::lock_guard<std::mutex> lk(m_cfgMutex);
    spexContentPadBegin();
    if (!m_cfg.useUnifiedParams) ImGui::TextDisabled("统一参数已关闭：请到“按键独立参数”页编辑");
    ImGui::TextDisabled("注：自瞄范围请在基础设置页调整。跟踪可在按键独立参数中覆盖。");
    ImGui::Separator();
    if (!m_cfg.useUnifiedParams) ImGui::BeginDisabled(true);
    if (spexBeginFormTable("tbl_target")) {
        spexFormRow("最大移动像素", [&]() { spexSliderInt("##maxPix", &m_cfg.maxPixels, 1, 500); });
        spexFormRow("目标粘性", [&]() { spexSliderInt("##stick", &m_cfg.targetStickiness, 0, 100); });
        spexFormRow("锁死加速", [&]() { spexToggle("##lockEn", &m_cfg.lockOnEnabled); });
        spexFormRow("锁死距离", [&]() { spexSliderInt("##lockDist", &m_cfg.lockOnDistance, 1, 100); });
        spexFormRow("锁死倍率", [&]() { spexSliderFloat("##lockMul", &m_cfg.lockOnMultiplier, 1.0f, 10.0f, "%.3f"); });
        spexFormRow("防抖", [&]() { spexToggle("##debEn", &m_cfg.debounceEnabled); });
        spexFormRow("防抖阈值", [&]() { spexSliderInt("##deb", &m_cfg.debounceSize, 0, 50); });
        spexFormRow("亚像素累积", [&]() { spexToggle("##subpix", &m_cfg.subPixelEnabled); });
        spexFormRow("跟踪启用", [&]() { spexToggle("##plbTrkEnInline", &m_cfg.plbTrack.enabled); });
        if (m_cfg.plbTrack.enabled) {
            spexFormRow("跟踪方案", [&]() {
                const char* items[] = {"默认追踪", "新追踪"};
                int b = std::clamp(m_cfg.plbTrack.trackBackend, 0, 1);
                if (ImGui::Combo("##plbBackInline", &b, items, IM_ARRAYSIZE(items)))
                    m_cfg.plbTrack.trackBackend = b;
            });
            spexFormRow("目标切换冷却(ms)", [&]() { spexSliderInt("##plbSwCdInline", &m_cfg.plbTrack.targetSwitchCooldownMs, 0, 500); });
            spexFormRow("切换领先阈值(%)", [&]() { spexSliderInt("##plbSwLeadInline", &m_cfg.plbTrack.targetSwitchLeadPercent, 0, 100); });
            spexFormRow("单一目标模式", [&]() { spexToggle("##plbPrefNearInline", &m_cfg.plbTrack.preferNearestCrosshair); });
            if (m_cfg.plbTrack.trackBackend == 0) {
                spexFormRow("最大丢失(帧)", [&]() { spexSliderInt("##plbMissInline", &m_cfg.plbTrack.maxMissFrames, 0, 60); });
                spexFormRow("保持锁定(帧)", [&]() { spexSliderInt("##plbKeepInline", &m_cfg.plbTrack.keepLockedMiss, 0, 60); });
                spexFormRow("最小 IoU", [&]() { spexSliderFloat("##plbIouInline", &m_cfg.plbTrack.minIou, 0.0f, 1.0f); });
                spexFormRow("最大归一距离", [&]() { spexSliderFloat("##plbNdInline", &m_cfg.plbTrack.maxNormDist, 0.0f, 1.0f); });
            } else {
                spexFormRow("确认稳定所需帧数", [&]() { spexSliderInt("##plbRefGenI", &m_cfg.plbTrack.refGenerate, 1, 30); });
                spexFormRow("未匹配删除延迟(帧)", [&]() { spexSliderInt("##plbRefTermI", &m_cfg.plbTrack.refTerminate, 1, 60); });
                spexFormRow("水平速度噪声", [&]() { spexSliderFloat("##plbRefVxI", &m_cfg.plbTrack.refVxNoise, 0.01f, 50.0f, "%.3f"); });
                spexFormRow("垂直速度噪声", [&]() { spexSliderFloat("##plbRefVyI", &m_cfg.plbTrack.refVyNoise, 0.01f, 50.0f, "%.3f"); });
                spexFormRow("框宽变化噪声", [&]() { spexSliderFloat("##plbRefWI", &m_cfg.plbTrack.refWNoise, 1e-4f, 1.0f, "%.4f"); });
                spexFormRow("框高变化噪声", [&]() { spexSliderFloat("##plbRefHI", &m_cfg.plbTrack.refHNoise, 1e-4f, 1.0f, "%.4f"); });
                spexFormRow("检测量测噪声", [&]() { spexSliderFloat("##plbRefRI", &m_cfg.plbTrack.refRStd, 0.1f, 50.0f, "%.3f"); });
            }
        }
        spexEndFormTable();
    }
    if (!m_cfg.useUnifiedParams) ImGui::EndDisabled();
    spexContentPadEnd();
}

void WhizKidPlugin::drawPlanktonUI() {
    if (spexBeginFormTable("tbl_plankton")) {
        spexFormRow("跟踪启用", [&]() { spexToggle("##plbTrkEn", &m_cfg.plbTrack.enabled); });
        if (m_cfg.plbTrack.enabled) {
            spexFormRow("跟踪方案", [&]() {
                const char* items[] = {"默认追踪", "新追踪"};
                int b = std::clamp(m_cfg.plbTrack.trackBackend, 0, 1);
                if (ImGui::Combo("##plbBack", &b, items, IM_ARRAYSIZE(items)))
                    m_cfg.plbTrack.trackBackend = b;
            });
            spexFormRow("目标切换冷却(ms)", [&]() { spexSliderInt("##plbSwCd", &m_cfg.plbTrack.targetSwitchCooldownMs, 0, 500); });
            spexFormRow("切换领先阈值(%)", [&]() { spexSliderInt("##plbSwLead", &m_cfg.plbTrack.targetSwitchLeadPercent, 0, 100); });
            spexFormRow("单一目标模式", [&]() { spexToggle("##plbPrefNear", &m_cfg.plbTrack.preferNearestCrosshair); });
            if (m_cfg.plbTrack.trackBackend == 0) {
                spexFormRow("最大丢失(帧)", [&]() { spexSliderInt("##plbMiss", &m_cfg.plbTrack.maxMissFrames, 0, 60); });
                spexFormRow("保持锁定(帧)", [&]() { spexSliderInt("##plbKeep", &m_cfg.plbTrack.keepLockedMiss, 0, 60); });
                spexFormRow("最小 IoU", [&]() { spexSliderFloat("##plbIou", &m_cfg.plbTrack.minIou, 0.0f, 1.0f); });
                spexFormRow("最大归一距离", [&]() { spexSliderFloat("##plbNd", &m_cfg.plbTrack.maxNormDist, 0.0f, 1.0f); });
            } else {
                spexFormRow("确认稳定所需帧数", [&]() { spexSliderInt("##plbRefGen", &m_cfg.plbTrack.refGenerate, 1, 30); });
                spexFormRow("未匹配删除延迟(帧)", [&]() { spexSliderInt("##plbRefTerm", &m_cfg.plbTrack.refTerminate, 1, 60); });
                spexFormRow("水平速度噪声", [&]() { spexSliderFloat("##plbRefVx", &m_cfg.plbTrack.refVxNoise, 0.01f, 50.0f, "%.3f"); });
                spexFormRow("垂直速度噪声", [&]() { spexSliderFloat("##plbRefVy", &m_cfg.plbTrack.refVyNoise, 0.01f, 50.0f, "%.3f"); });
                spexFormRow("框宽变化噪声", [&]() { spexSliderFloat("##plbRefW", &m_cfg.plbTrack.refWNoise, 1e-4f, 1.0f, "%.4f"); });
                spexFormRow("框高变化噪声", [&]() { spexSliderFloat("##plbRefH", &m_cfg.plbTrack.refHNoise, 1e-4f, 1.0f, "%.4f"); });
                spexFormRow("检测量测噪声", [&]() { spexSliderFloat("##plbRefR", &m_cfg.plbTrack.refRStd, 0.1f, 50.0f, "%.3f"); });
            }
        }
        spexEndFormTable();
    }
}

void WhizKidPlugin::drawRecoilUI() {
    if (!canAccessCoreUi()) return;
    static const char* keyNames[] = {"左键", "右键", "中键", "侧键1", "侧键2", "Shift"};
    static const int keyVals[] = {1, 2, 3, 4, 5, 6};
    static int recoilSel = 0;
    recoilSel = std::clamp(recoilSel, 0, 5);

    const std::string firearmDir = m_pluginDir + "\\Firearm";
    try {
        fs::create_directories(firearmDir);
    } catch (...) {}

    static std::vector<std::string> recoilFiles;
    static bool needRescan = true;
    static char newWeaponBuf[160] = {};
    static bool editorOpen = false;
    static int selEditorNo = -1;

    spexContentPadBegin();
    spexFormInsetBegin();

    ImGui::TextDisabled("总配置保存在 config 目录、扩展名为 .ini；武器弹道仅使用 Firearm 目录下的 .json，二者互不混列。");
    ImGui::Spacing();

    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);

        if (spexBeginFormTable("tbl_recoil_mode")) {
            spexFormRow("统一压枪参数", [&]() { spexToggle("##recoilUnified", &m_cfg.useUnifiedRecoilParams); });
            if (!m_cfg.useUnifiedRecoilParams) {
                spexFormRow("参数按键", [&]() { spexCombo("recoilKey", &recoilSel, keyNames, IM_ARRAYSIZE(keyNames)); });
            }
            spexEndFormTable();
        }

        WhizRecoilParams* recoilCfg = nullptr;
        if (!m_cfg.useUnifiedRecoilParams) {
            recoilCfg = &m_cfg.recoilByButton[keyVals[recoilSel]];
        }

        if (spexBeginFormTable("tbl_recoil_en")) {
            spexFormRow("压枪启用", [&]() {
                if (recoilCfg) spexToggle("##plbRecEnBtn", &recoilCfg->plbRecoil.enabled);
                else spexToggle("##plbRecEn", &m_cfg.plbRecoil.enabled);
            });
            spexFormRow("弹道压枪(使用 Firearm 文件)", [&]() {
                if (recoilCfg) spexToggle("##ballisticFileBtn", &recoilCfg->ballisticRecoilUseFile);
                else spexToggle("##ballisticFile", &m_cfg.ballisticRecoilUseFile);
            });
            spexEndFormTable();
        }

        if (spexBeginFormTable("tbl_simple_recoil")) {
            spexFormRow("压枪总长度(px)", [&]() {
                if (recoilCfg) spexSliderInt("##srtBtn", &recoilCfg->simpleRecoilTotalPx, 0, 5000);
                else spexSliderInt("##srt", &m_cfg.simpleRecoilTotalPx, 0, 5000);
            });
            spexFormRow("压枪延迟(ms)", [&]() {
                if (recoilCfg) spexSliderInt("##srdBtn", &recoilCfg->simpleRecoilStartDelayMs, 0, 500);
                else spexSliderInt("##srd", &m_cfg.simpleRecoilStartDelayMs, 0, 500);
            });
            spexFormRow("压枪力度(px/帧)", [&]() {
                if (recoilCfg) spexSliderInt("##srsBtn", &recoilCfg->simpleRecoilStepPx, 1, 50);
                else spexSliderInt("##srs", &m_cfg.simpleRecoilStepPx, 1, 50);
            });
            spexFormRow("压枪目标判断", [&]() {
                if (recoilCfg) spexToggle("##srlBtn", &recoilCfg->simpleRecoilOnlyWhenLocked);
                else spexToggle("##srl", &m_cfg.simpleRecoilOnlyWhenLocked);
            });
            spexFormRow("屏蔽Y轴", [&]() {
                if (recoilCfg) spexToggle("##blkYBtn", &recoilCfg->blockYWhileFiring);
                else spexToggle("##blkY", &m_cfg.blockYWhileFiring);
            });
            spexFormRow("Y轴屏蔽延迟(ms)", [&]() {
                if (recoilCfg) spexSliderInt("##blkYdBtn", &recoilCfg->blockYDelayMs, 0, 2000);
                else spexSliderInt("##blkYd", &m_cfg.blockYDelayMs, 0, 2000);
            });
            spexFormRow("X轴偏移(px)", [&]() {
                if (recoilCfg) spexSliderInt("##xoffBtn", &recoilCfg->aimXOffsetPx, -200, 200);
                else spexSliderInt("##xoff", &m_cfg.aimXOffsetPx, -200, 200);
            });
            spexEndFormTable();
        }

        if (needRescan) {
            recoilFiles = whizListJsonInFirearmDir(firearmDir);
            needRescan = false;
        }

        std::string& weaponFileRef = recoilCfg ? recoilCfg->plbRecoilWeaponFile : m_cfg.plbRecoilWeaponFile;
        WhizPlbRecoilConfig& recoilCurveRef = recoilCfg ? recoilCfg->plbRecoil : m_cfg.plbRecoil;

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("当前武器");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(std::max(120.0f, ImGui::GetContentRegionAvail().x - 120.0f));
        const char* comboPreview = weaponFileRef.empty() ? "(简易压枪)" : weaponFileRef.c_str();
        if (ImGui::BeginCombo("##weaponJson", comboPreview)) {
            const bool selSimple = weaponFileRef.empty();
            if (ImGui::Selectable("(简易压枪)", selSimple)) {
                weaponFileRef.clear();
            }
            if (selSimple) ImGui::SetItemDefaultFocus();
            for (int i = 0; i < static_cast<int>(recoilFiles.size()); ++i) {
                const bool isSel = (recoilFiles[static_cast<size_t>(i)] == weaponFileRef);
                if (ImGui::Selectable(recoilFiles[static_cast<size_t>(i)].c_str(), isSel)) {
                    weaponFileRef = recoilFiles[static_cast<size_t>(i)];
                    if (recoilCfg) {
                        m_cfg.plbRecoilWeaponFile = recoilCfg->plbRecoilWeaponFile;
                        m_cfg.plbRecoil = recoilCfg->plbRecoil;
                        loadActivePlbRecoilWeaponFile();
                        recoilCfg->plbRecoil = m_cfg.plbRecoil;
                    } else {
                        loadActivePlbRecoilWeaponFile();
                    }
                }
                if (isSel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("刷新文件", ImVec2(100.0f, 0.0f))) needRescan = true;

        ImGui::SetNextItemWidth(std::max(120.0f, ImGui::GetContentRegionAvail().x - 110.0f));
        ImGui::InputText("##newWeapon", newWeaponBuf, sizeof(newWeaponBuf));
        ImGui::SameLine();
        if (ImGui::Button("添加文件", ImVec2(100.0f, 0.0f))) {
            if (newWeaponBuf[0] != '\0') {
                std::string fn = newWeaponBuf;
                if (fn.find(".json") == std::string::npos) fn += ".json";
                weaponFileRef = fn;
                if (recoilCfg) {
                    m_cfg.plbRecoilWeaponFile = recoilCfg->plbRecoilWeaponFile;
                    m_cfg.plbRecoil = recoilCfg->plbRecoil;
                    saveActivePlbRecoilWeaponFile();
                } else {
                    saveActivePlbRecoilWeaponFile();
                }
                needRescan = true;
                newWeaponBuf[0] = '\0';
            }
        }

        const bool canEdit = !weaponFileRef.empty();
        if (!canEdit) ImGui::BeginDisabled();
        if (ImGui::Button("打开弹道编辑器", ImVec2(-1.0f, 0.0f))) editorOpen = true;
        if (!canEdit) ImGui::EndDisabled();
        if (!canEdit) ImGui::TextDisabled("选择 Firearm 下的 .json 后可编辑弹道曲线。");

        ImGui::Separator();
        ImGui::TextDisabled("修改后可在「配置」页保存总配置；编辑器内可单独保存当前武器 JSON。");

        if (editorOpen) {
            ImGui::SetNextWindowSize(ImVec2(820.0f, 720.0f), ImGuiCond_FirstUseEver);
            if (ImGui::Begin("弹道编辑器", &editorOpen, ImGuiWindowFlags_None)) {
                ImGui::Text("正在编辑：%s", weaponFileRef.empty() ? "（未选择文件）" : weaponFileRef.c_str());
                ImGui::Spacing();
                if (ImGui::Button("保存到文件")) {
                    if (recoilCfg) {
                        m_cfg.plbRecoilWeaponFile = recoilCfg->plbRecoilWeaponFile;
                        m_cfg.plbRecoil = recoilCfg->plbRecoil;
                        saveActivePlbRecoilWeaponFile();
                    } else {
                        saveActivePlbRecoilWeaponFile();
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("从文件加载")) {
                    if (recoilCfg) {
                        m_cfg.plbRecoilWeaponFile = recoilCfg->plbRecoilWeaponFile;
                        m_cfg.plbRecoil = recoilCfg->plbRecoil;
                        loadActivePlbRecoilWeaponFile();
                        recoilCfg->plbRecoil = m_cfg.plbRecoil;
                    } else {
                        loadActivePlbRecoilWeaponFile();
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("导出 JSON 到剪贴板")) {
                    if (recoilCfg) {
                        m_cfg.plbRecoilWeaponFile = recoilCfg->plbRecoilWeaponFile;
                        m_cfg.plbRecoil = recoilCfg->plbRecoil;
                    }
                    const std::string s = exportPlbRecoilToJsonString();
                    if (!s.empty()) ImGui::SetClipboardText(s.c_str());
                }
                ImGui::SameLine();
                if (ImGui::Button("从剪贴板导入 JSON")) {
                    const char* clip = ImGui::GetClipboardText();
                    if (clip && clip[0]) {
                        if (recoilCfg) {
                            m_cfg.plbRecoilWeaponFile = recoilCfg->plbRecoilWeaponFile;
                            m_cfg.plbRecoil = recoilCfg->plbRecoil;
                            importPlbRecoilFromJsonString(clip);
                            recoilCfg->plbRecoil = m_cfg.plbRecoil;
                        } else {
                            importPlbRecoilFromJsonString(clip);
                        }
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("关闭编辑窗口")) editorOpen = false;

                ImGui::Spacing();
                ImGui::Separator();
                whizDrawRecoilCurveTable("curve", recoilCurveRef.recoilX, recoilCurveRef.recoilY, recoilCurveRef.recoilMs, selEditorNo, true);
            }
            ImGui::End();
        }
    }

    spexFormInsetEnd();
    spexContentPadEnd();
}

void WhizKidPlugin::drawTriggerUI() {
    if (!canAccessCoreUi()) return;
    spexContentPadBegin();
    spexFormInsetBegin();
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        if (m_cfg.manualModeEnabled) m_cfg.useUnifiedTriggerParams = true;
        static bool s_prevUseUnifiedTrigger = false;
        if (s_prevUseUnifiedTrigger && !m_cfg.useUnifiedTriggerParams) {
            for (int tid : {1, 2, 3, 4, 5, 6})
                m_cfg.triggerByButton[tid] = m_cfg.trigger;
        }
        s_prevUseUnifiedTrigger = m_cfg.useUnifiedTriggerParams;
        ImGui::TextWrapped(
            "扳机自动开火支持当前全部设备类型；命中触发区后由设备注入左键点射（与常见 kmbox 习惯一致）。\n"
            "自动扳机许可取决于「当前自瞄激活槽位」及该槽是否开启自动扳机；关闭「统一扳机参数」时按物理键（右键/中键/侧键）分别调开关与参数。");

        static const char* namesSplit[] = {"右键", "中键", "侧键1", "侧键2"};
        static const int keysSplit[] = {2, 3, 4, 5};
        static int sel = 0;
        sel = std::clamp(sel, 0, IM_ARRAYSIZE(namesSplit) - 1);

        if (spexBeginFormTable("tbl_trigger_global")) {
            spexFormRow("统一扳机参数", [&]() {
                if (!m_cfg.manualModeEnabled) {
                    spexToggle("##trUnified", &m_cfg.useUnifiedTriggerParams);
                    return;
                }
                bool on = true;
                ImGui::BeginDisabled(true);
                spexToggle("##trUnified", &on);
                ImGui::EndDisabled();
                ImGui::SameLine();
                ImGui::TextDisabled("手搓模式下强制全局扳机参数");
            });
            if (m_cfg.useUnifiedTriggerParams) {
                ImGui::TextColored(ImVec4(0.75f, 0.82f, 0.95f, 1.0f),
                    "开启时：下方数值为全局；每行对应「一般」页自瞄按键槽，括号内随绑定键更新。");
                static const char* aimBtnNames[] = {"无", "左键", "右键", "中键", "侧键1", "侧键2", "Shift"};
                const int aimIds[5] = {
                    m_cfg.aimButton, m_cfg.aimButton2, m_cfg.aimButton3, m_cfg.aimButton4, m_cfg.aimButton5};
                for (int si = 0; si < 5; ++si) {
                    const int kid = std::clamp(aimIds[si], 0, 6);
                    char rowLabel[48];
                    snprintf(rowLabel, sizeof(rowLabel), "槽位%d（%s）", si + 1, aimBtnNames[kid]);
                    spexFormRow(rowLabel, [&, si]() {
                        ImGui::PushID(si);
                        spexToggle("##trUnSlot", &m_cfg.triggerUnifiedSlotEnabled[si]);
                        ImGui::PopID();
                    });
                }
            }
            if (!m_cfg.useUnifiedTriggerParams) {
                spexFormRow("适用自瞄键", [&]() { spexCombo("trKey", &sel, namesSplit, IM_ARRAYSIZE(namesSplit)); });
            }
            spexEndFormTable();
        }

        WhizTriggerConfig* tr = &m_cfg.trigger;
        if (!m_cfg.useUnifiedTriggerParams) {
            const int k = keysSplit[sel];
            tr = &m_cfg.triggerByButton[k];
        }

        if (spexBeginFormTable("tbl_trigger")) {
            spexFormRow("扳机开关", [&]() { spexToggle("##trEn", &tr->enabled); });
            spexFormRow("范围可视化(准星圆)", [&]() { spexToggle("##trRangeVis", &tr->showRange); });
            spexFormRow("开火延迟(ms)", [&]() { spexSliderInt("##trFd", &tr->fireDelayMs, 0, 500); });
            spexFormRow("开火模式", [&]() {
                static const char* modeNames[] = {"速点", "按住"};
                int mode = tr->holdMode ? 1 : 0;
                if (spexCombo("##trMode", &mode, modeNames, IM_ARRAYSIZE(modeNames))) tr->holdMode = (mode == 1);
            });
            spexFormRow("开火间隔(ms)", [&]() {
                if (tr->holdMode) ImGui::BeginDisabled();
                spexSliderInt("##trFi", &tr->fireIntervalMs, 0, 10000);
                if (tr->holdMode) ImGui::EndDisabled();
            });
            spexFormRow("丢目标自动收枪", [&]() { spexToggle("##trAutoStop", &tr->autoStopOnLost); });
            spexFormRow("开火阈值(框宽×%/100)", [&]() { spexSliderInt("##trSc", &tr->triggerScalePercent, 10, 200); });
            spexFormRow("动态延迟(±1~10ms)", [&]() { spexToggle("##trDd", &tr->dynamicDelayEnabled); });
            spexEndFormTable();
        }
    }
    spexFormInsetEnd();
    spexContentPadEnd();
}

void WhizKidPlugin::drawMacroUI() {
    if (!canAccessCoreUi()) return;
    static const char* keyNames[] = {"左键", "右键", "中键", "侧键1", "侧键2", "Shift"};
    static const int keyVals[] = {1, 2, 3, 4, 5, 6};
    static int macroSel = 0;
    macroSel = std::clamp(macroSel, 0, 5);

    spexContentPadBegin();
    spexFormInsetBegin();
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        if (m_cfg.manualModeEnabled) m_cfg.useUnifiedMacroParams = true;
        if (spexBeginFormTable("tbl_macro_mode")) {
            spexFormRow("统一宏参数", [&]() {
                if (!m_cfg.manualModeEnabled) {
                    spexToggle("##macroUnified", &m_cfg.useUnifiedMacroParams);
                    return;
                }
                bool on = true;
                ImGui::BeginDisabled(true);
                spexToggle("##macroUnified", &on);
                ImGui::EndDisabled();
                ImGui::SameLine();
                ImGui::TextDisabled("手搓模式下强制全局宏参数");
            });
            if (!m_cfg.useUnifiedMacroParams) {
                spexFormRow("参数按键", [&]() { spexCombo("macroKey", &macroSel, keyNames, IM_ARRAYSIZE(keyNames)); });
            }
            spexEndFormTable();
        }
        WhizMacroConfig* macroCfg = &m_cfg.macro;
        if (!m_cfg.useUnifiedMacroParams) macroCfg = &m_cfg.macroByButton[keyVals[macroSel]];
        ImGui::TextWrapped("宏按键模拟支持当前全部设备类型。\n(不同设备固件命令实现可能有差异，如异常可反馈设备型号)");

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("自动爆闪");
        ImGui::SameLine(0.0f, 8.0f);
        spexToggle("##mFl", &macroCfg->flashEnabled);
        ImGui::SameLine(0.0f, 20.0f);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("自动急停");
        ImGui::SameLine(0.0f, 8.0f);
        spexToggle("##mSt", &macroCfg->stopEnabled);
        ImGui::SameLine(0.0f, 20.0f);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("自动开镜");
        ImGui::SameLine(0.0f, 8.0f);
        spexToggle("##mAds", &macroCfg->adsEnabled);
        ImGui::Spacing();

        if (macroCfg->flashEnabled) {
            ImGui::Separator();
            ImGui::TextUnformatted("自动爆闪参数");
            auto rowInputIntPct = [](const char* id, int* v, int lo, int hi, const char* rightLabel, const char* tip) {
                ImGui::PushID(id);
                ImGui::SetNextItemWidth(72.0f);
                int tmp = *v;
                if (ImGui::InputInt("##v", &tmp, 0, 0)) *v = std::clamp(tmp, lo, hi);
                ImGui::SameLine(0.0f, 4.0f);
                const float bh = ImGui::GetFrameHeight();
                ImGui::PushButtonRepeat(true);
                if (ImGui::ButtonEx("-", ImVec2(bh, 0.0f), 0)) *v = std::clamp(*v - 1, lo, hi);
                ImGui::SameLine(0.0f, 2.0f);
                if (ImGui::ButtonEx("+", ImVec2(bh, 0.0f), 0)) *v = std::clamp(*v + 1, lo, hi);
                ImGui::PopButtonRepeat();
                ImGui::SameLine(0.0f, 10.0f);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(rightLabel);
                spexHelpTip(tip);
                ImGui::PopID();
            };
            rowInputIntPct("fh", &macroCfg->flashHeightPx, 1, 4000, "框高阈值(px)", "目标框高度达到该阈值时才触发自动爆闪。");
            rowInputIntPct("fv", &macroCfg->flashVk, 1, 255, "爆闪键位VK", "发送的爆闪按键虚拟键值（VK）。");
            ImGui::Spacing();
            ImGui::TextDisabled("常用键位：鼠标侧键1=0x05 鼠标侧键2=0x06 F=0x46 G=0x47");
        }

        ImGui::Separator();
        if (spexBeginFormTable("tbl_macro_filter")) {
            spexFormRow("启用目标过滤", [&]() { spexToggle("##mFf", &macroCfg->flashFilterByClass); });
            spexEndFormTable();
        }

        if (macroCfg->flashFilterByClass) {
            ImGui::Spacing();
            ImGui::TextUnformatted("爆闪目标判断");
            ImGui::Spacing();
            ImGui::TextDisabled("请输入目标类别ID，只对这些类别进行提示爆闪（最多8个）");
            ImGui::Spacing();
            if (macroCfg->flashClassIds.size() < 8 && ImGui::Button("添加目标类别"))
                macroCfg->flashClassIds.push_back(0);
            for (size_t i = 0; i < macroCfg->flashClassIds.size(); ++i) {
                ImGui::Spacing();
                ImGui::PushID(static_cast<int>(i));
                ImGui::SetNextItemWidth(72.0f);
                int idv = macroCfg->flashClassIds[i];
                if (ImGui::InputInt("##cid", &idv, 0, 0)) macroCfg->flashClassIds[i] = idv;
                ImGui::SameLine(0.0f, 4.0f);
                const float bh = ImGui::GetFrameHeight();
                ImGui::PushButtonRepeat(true);
                if (ImGui::ButtonEx("-", ImVec2(bh, 0.0f), 0)) macroCfg->flashClassIds[i] -= 1;
                ImGui::SameLine(0.0f, 2.0f);
                if (ImGui::ButtonEx("+", ImVec2(bh, 0.0f), 0)) macroCfg->flashClassIds[i] += 1;
                ImGui::PopButtonRepeat();
                ImGui::SameLine(0.0f, 8.0f);
                if (ImGui::SmallButton("删除")) {
                    macroCfg->flashClassIds.erase(macroCfg->flashClassIds.begin() + static_cast<long long>(i));
                    ImGui::PopID();
                    break;
                }
                ImGui::PopID();
            }
        }
    }
    spexFormInsetEnd();
    spexContentPadEnd();
}

void WhizKidPlugin::drawBackflashUI() {
    if (!canAccessCoreUi()) return;
    static const char* keyNames[] = {"左键", "右键", "中键", "侧键1", "侧键2", "Shift"};
    static const int keyVals[] = {1, 2, 3, 4, 5, 6};
    static int macroSel = 0;
    macroSel = std::clamp(macroSel, 0, 5);

    spexContentPadBegin();
    spexFormInsetBegin();
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        if (spexBeginFormTable("tbl_backflash_mode")) {
            spexFormRow("统一自动背闪参数", [&]() { spexToggle("##bfMacroUnified", &m_cfg.useUnifiedMacroParams); });
            if (!m_cfg.useUnifiedMacroParams) {
                spexFormRow("参数按键", [&]() { spexCombo("bfMacroKey", &macroSel, keyNames, IM_ARRAYSIZE(keyNames)); });
            }
            spexEndFormTable();
        }

        WhizMacroConfig* macroCfg = &m_cfg.macro;
        if (!m_cfg.useUnifiedMacroParams) macroCfg = &m_cfg.macroByButton[keyVals[macroSel]];

        if (spexBeginFormTable("tbl_backflash")) {
            spexFormRow("启用自动背闪", [&]() { spexToggle("##bfEn", &macroCfg->flashDodgeEnabled); });
            spexFormRow("闪光弹类别ID", [&]() { spexSliderInt("##bfClass", &macroCfg->flashGrenadeClass, -1, 200); });
            spexFormRow("触发最小置信", [&]() { spexSliderFloat("##bfConf", &macroCfg->flashDodgeConf, 0.0f, 1.0f); });
            spexFormRow("背闪移动像素", [&]() { spexSliderInt("##bfMove", &macroCfg->flashDodgeMovePixels, -1000, 1000); });
            static const char* bfDirItems[] = {"自动(背向目标)", "固定左", "固定右"};
            spexFormRow("方向模式", [&]() {
                ImGui::SetNextItemWidth(174.0f);
                spexCombo("bfDirMode", &macroCfg->flashDodgeDirectionMode, bfDirItems, IM_ARRAYSIZE(bfDirItems));
            });
            spexFormRow("回移延迟(ms)", [&]() { spexSliderInt("##bfRet", &macroCfg->flashDodgeReturnDelayMs, 0, 1000); });
            spexFormRow("背闪冷却(ms)", [&]() { spexSliderInt("##bfWait", &macroCfg->flashDodgeWaitTime, 0, 5000); });
            spexEndFormTable();
        }
    }
    ImGui::TextDisabled("提示：闪光弹类别ID = -1 时，自动背闪不触发。");
    spexFormInsetEnd();
    spexContentPadEnd();
}

void WhizKidPlugin::drawDeadzoneUI() {
    if (!canAccessCoreUi()) return;
    std::lock_guard<std::mutex> lk(m_cfgMutex);
    static const char* keyNames[] = {"左键", "右键", "中键", "侧键1", "侧键2", "Shift"};
    static const int keyVals[] = {1, 2, 3, 4, 5, 6};
    static int sel = 0;
    sel = std::clamp(sel, 0, 5);

    spexContentPadBegin();

    if (spexBeginFormTable("tbl_deadzone_mode")) {
        spexFormRow("统一鼠标死区参数", [&]() {
            bool unified = m_cfg.useUnifiedParams;
            ImGui::BeginDisabled(true);
            spexToggle("##dzUnified", &unified);
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::TextDisabled("跟随自瞄统一参数开关");
        });
        if (!m_cfg.useUnifiedParams) {
            spexFormRow("参数按键", [&]() { spexCombo("dzKey", &sel, keyNames, IM_ARRAYSIZE(keyNames)); });
        }
        spexEndFormTable();
    }

    WhizMouseDeadzoneConfig* dz = &m_cfg.deadzone;
    if (!m_cfg.useUnifiedParams) dz = &m_cfg.buttonParams[keyVals[sel]].deadzone;

    if (spexBeginFormTable("tbl_deadzone_global")) {
        spexFormRow("启用鼠标死区", [&]() { spexToggle("##dzEnG", &dz->enabled); });
        static const char* dzModeItems[] = {"范围模式", "时间模式"};
        spexFormRow("死区模式", [&]() { spexCombo("dzModeG", &dz->mode, dzModeItems, IM_ARRAYSIZE(dzModeItems)); });
        if (dz->mode == 0) {
            spexFormRow("死区范围(缩小%)", [&]() { spexSliderInt("##dzRangeG", &dz->rangePercent, 10, 200); });
        } else {
            spexFormRow("延迟时间(ms)", [&]() { spexSliderInt("##dzDelayG", &dz->timeDelayMs, 0, 1000); });
        }
        spexEndFormTable();
    }
    dz->mode = std::clamp(dz->mode, 0, 1);
    dz->rangePercent = std::clamp(dz->rangePercent, 10, 200);
    dz->timeDelayMs = std::clamp(dz->timeDelayMs, 0, 1000);

    ImGui::Spacing();
    ImGui::TextDisabled(
        "范围模式：检测框同心缩小矩形（见问号）。时间模式：过瞄准延迟后计时；0ms 当帧生效。松开自瞄/无扳机门控时每帧强制解除轴屏蔽。");
    spexContentPadEnd();
}

void WhizKidPlugin::drawHumanizeUI() {
    if (!canAccessCoreUi()) return;
    std::lock_guard<std::mutex> lk(m_cfgMutex);
    spexContentPadBegin();

    if (spexBeginFormTable("tbl_humanize")) {
        spexFormRow("启用轨迹人性化", [&]() { spexToggle("##hzEn", &m_cfg.humanize.enabled); });
        spexFormRow("X轴偏移", [&]() { spexSliderInt("##hzX", &m_cfg.humanize.xOffset, -30, 30); });
        spexFormRow("Y轴偏移", [&]() { spexSliderInt("##hzY", &m_cfg.humanize.yOffset, -30, 30); });
        spexEndFormTable();
    }

    m_cfg.humanize.xOffset = std::clamp(m_cfg.humanize.xOffset, -30, 30);
    m_cfg.humanize.yOffset = std::clamp(m_cfg.humanize.yOffset, -30, 30);

    ImGui::Spacing();
    ImGui::TextDisabled("已简化为XY两项。其余拟人参数使用稳定默认值。建议：X偏移3~8，Y偏移2~5。");
    spexContentPadEnd();
}

void WhizKidPlugin::drawMembershipUI() {
    spexContentPadBegin();

    ImGui::TextUnformatted("会员中心");
    ImGui::Separator();

    const bool authed = isLicenseAuthorized();
    const ImVec4 okBg(0.13f, 0.34f, 0.18f, 0.95f);
    const ImVec4 okFg(0.80f, 1.0f, 0.85f, 1.0f);
    const ImVec4 badBg(0.32f, 0.14f, 0.14f, 0.95f);
    const ImVec4 badFg(1.0f, 0.82f, 0.82f, 1.0f);
    spexBadge(authed ? "已授权" : "未授权", authed ? okBg : badBg, authed ? okFg : badFg, 96.0f);

    static char cardBuf[128] = {};
    if (m_licenseKeyInput.size() < sizeof(cardBuf)) {
        std::strncpy(cardBuf, m_licenseKeyInput.c_str(), sizeof(cardBuf) - 1);
    }
    ImGui::Spacing();

    if (spexBeginFormTable("tbl_membership", 110.0f)) {
        spexFormRow("卡密", [&]() {
            if (ImGui::InputText("##licenseKey", cardBuf, sizeof(cardBuf), ImGuiInputTextFlags_AutoSelectAll)) {
                m_licenseKeyInput = cardBuf;
            }
        });
        spexFormRow("记住登录(本机)", [&]() {
            const bool prevRemember = m_licenseRememberLocal;
            spexToggle("##licenseRememberLocal", &m_licenseRememberLocal);
            if (prevRemember && !m_licenseRememberLocal) {
                m_licenseKeyInput.clear();
                m_licenseToken.clear();
                std::memset(cardBuf, 0, sizeof(cardBuf));
                saveConfig();
            }
        });
        spexFormRow("状态", [&]() { ImGui::TextUnformatted(m_licenseStatusText.c_str()); });
        spexFormRow("到期", [&]() { ImGui::TextUnformatted(m_licenseExpireText.c_str()); });
        spexFormRow("套餐", [&]() { ImGui::TextUnformatted(m_licensePlanTypeLabel.c_str()); });
        spexEndFormTable();
    }

    if (ImGui::Button("验证并激活", ImVec2(120.0f, 0.0f))) {
        std::string reason;
        if (!activateLicense(m_licenseKeyInput, &reason)) {
            forceLicenseLock(reason.c_str());
        } else if (!validateLicenseCached(&reason)) {
            forceLicenseLock(reason.c_str());
        } else {
            markLicenseVerified(m_licenseToken, m_licenseExpireText);
            updateLicenseHeartbeatStamp();
            m_showStandaloneWindow = true;
            m_uiMinimized = false;
            m_licenseStatusText = "已授权(在线激活成功)";
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("撤销授权", ImVec2(120.0f, 0.0f))) {
        m_licenseToken.clear();
        forceLicenseLock("授权已撤销");
    }
    if (!authed) {
        if (m_licenseStatusText.find("授权校验失败") != std::string::npos ||
            m_licenseStatusText.find("未验证") != std::string::npos) {
            ImGui::Spacing();
            ImGui::TextDisabled("提示：本地登录态可能已过期，点击“验证并激活”可刷新授权状态。");
        }
    }


    spexContentPadEnd();
}

void WhizKidPlugin::drawClassUI() {
    if (!canAccessCoreUi()) return;
    std::lock_guard<std::mutex> lk(m_cfgMutex);
    spexContentPadBegin();
    spexFormInsetBegin();
    static double s_classApplyHintPriUntil = 0.0;
    static double s_classApplyHintLagUntil = 0.0;
    static double s_classApplyHintOthUntil = 0.0;

    auto drawRangePreview = [&](const char* id, ImVec4 tint, float yMin, float yMax) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float w = 26.0f;
        const float h = 120.0f;
        const ImVec2 p2(p.x + w, p.y + h);
        dl->AddRectFilled(p, p2, ImGui::GetColorU32(ImVec4(0.10f, 0.10f, 0.10f, 0.95f)), 4.0f);
        dl->AddRect(p, p2, ImGui::GetColorU32(ImVec4(0.35f, 0.35f, 0.35f, 1.0f)), 4.0f);

        // 与锁定范围语义保持一致：0=顶部(头)，1=底部(脚)
        const float yy0 = p.y + std::clamp(yMin, 0.0f, 1.0f) * h;
        const float yy1 = p.y + std::clamp(yMax, 0.0f, 1.0f) * h;
        dl->AddRectFilled(ImVec2(p.x + 2.0f, yy0), ImVec2(p2.x - 2.0f, yy1), ImGui::GetColorU32(tint), 3.0f);
        ImGui::InvisibleButton(id, ImVec2(w + 4.0f, h));
    };

    if (spexBeginFormTable("tbl_class_tri")) {
        spexFormRow("头部冻结时长(ms)", [&]() { spexSliderInt("##headFreeze", &m_cfg.headFreezeMs, 0, 2000); });
        spexEndFormTable();
    }
    ImGui::TextDisabled(
        "头部冻结：头框消失后，在时长内用「离当前头或上次头点最近的滞后全身框中心」加上「头相对该身的偏移」推算虚拟头点。多人同屏时比旧版「所有全身框取平均」更不容易跟错人。需曾同屏出现过头与身以建立偏移。");

    ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.35f, 1.0f), "锁定范围说明：0=顶部(头), 1=底部(脚)");
    ImGui::Separator();

    auto section = [&](const char* title, ImVec4 tint, int* classId, float* yMin, float* yMax, float* minConf, const char* hint, const char* idPrefix) {
        ImGui::TextColored(tint, "%s", title);
        ImGui::SameLine();
        ImGui::TextDisabled("%s", hint);
        double* applyHintUntil = &s_classApplyHintOthUntil;
        if (std::strcmp(idPrefix, "pri") == 0) applyHintUntil = &s_classApplyHintPriUntil;
        else if (std::strcmp(idPrefix, "lag") == 0) applyHintUntil = &s_classApplyHintLagUntil;

        ImGui::BeginGroup();
        drawRangePreview((std::string("##pv_") + idPrefix).c_str(), ImVec4(tint.x, tint.y, tint.z, 0.50f), *yMin, *yMax);
        ImGui::EndGroup();
        ImGui::SameLine();
        ImGui::BeginGroup();
        if (spexBeginFormTable((std::string("tbl_") + idPrefix).c_str())) {
            spexFormRow("类别ID", [&]() {
                ImGui::InputInt((std::string("##cid_") + idPrefix).c_str(), classId);
                // 输入框失焦后立即提交本次编辑，并给出“已生效”提示，减少“改了没生效”的误解。
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    *applyHintUntil = ImGui::GetTime() + 1.6;
                }
                if (ImGui::GetTime() < *applyHintUntil) {
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.40f, 0.95f, 0.45f, 1.0f), "已生效");
                }
            });
            spexFormRow("锁定范围最小值", [&]() {
                const float prev = *yMin;
                spexSliderFloat((std::string("##ymin_") + idPrefix).c_str(), yMin, 0.0f, 1.0f, "%.2f");
                *yMin = std::clamp(*yMin, 0.0f, 1.0f);
                if (*yMin > *yMax) *yMax = *yMin;
                (void)prev;
            });
            spexFormRow("锁定范围最大值", [&]() {
                const float prev = *yMax;
                spexSliderFloat((std::string("##ymax_") + idPrefix).c_str(), yMax, 0.0f, 1.0f, "%.2f");
                *yMax = std::clamp(*yMax, 0.0f, 1.0f);
                if (*yMax < *yMin) *yMin = *yMax;
                (void)prev;
            });
            spexFormRow("最小置信度", [&]() { spexSliderFloat((std::string("##conf_") + idPrefix).c_str(), minConf, 0.0f, 1.0f, "%.2f"); });
            spexEndFormTable();
        }
        ImGui::EndGroup();
        *yMin = std::clamp(*yMin, 0.0f, 1.0f);
        *yMax = std::clamp(*yMax, 0.0f, 1.0f);
        *minConf = std::clamp(*minConf, 0.0f, 1.0f);
        ImGui::Separator();
    };

    section("优先目标", ImVec4(0.90f, 0.30f, 0.30f, 1.0f), &m_cfg.priorityClassId, &m_cfg.priorityYMin, &m_cfg.priorityYMax, &m_cfg.priorityMinConf, "建议头部", "pri");
    section("滞后目标", ImVec4(0.92f, 0.78f, 0.25f, 1.0f), &m_cfg.lagClassId, &m_cfg.lagYMin, &m_cfg.lagYMax, &m_cfg.lagMinConf, "建议全身", "lag");
    section("其它目标", ImVec4(0.35f, 0.65f, 1.0f, 1.0f), &m_cfg.otherClassId, &m_cfg.otherYMin, &m_cfg.otherYMax, &m_cfg.otherMinConf, "建议道具", "oth");

    spexFormInsetEnd();
    spexContentPadEnd();
}

void WhizKidPlugin::drawModelClassReferenceUI() {
    if (!canAccessCoreUi()) return;
    bool loaded = false;
    std::vector<std::string> labels;
    std::string versionTag;
    std::string cfgModelKey;
    {
        std::lock_guard<std::mutex> slk(m_stateMutex);
        loaded = m_runtimeModelLoaded;
        labels = m_runtimeClassLabels;
        versionTag = m_runtimeModelName;
    }
    {
        std::lock_guard<std::mutex> clk(m_cfgMutex);
        cfgModelKey = m_cfg.currentModelName;
    }

    spexContentPadBegin();
    if (!loaded) {
        ImGui::TextWrapped("模型未加载。请先在主程序中加载推理模型；加载成功后会列出各类别编号（与画面里检测框的类别一致）。");
        spexContentPadEnd();
        return;
    }

    ImGui::TextDisabled("模型：已加载");
    if (!versionTag.empty()) {
        ImGui::TextDisabled("版本：%s", versionTag.c_str());
    }
    ImGui::TextDisabled("配置中的模型名（类别模板用）：%s", cfgModelKey.c_str());
    ImGui::Separator();
    ImGui::TextWrapped("下列为当前模型给出的类别顺序，行首数字即左侧要填的「类别 ID」，仅作对照，不改变检测。");
    ImGui::Spacing();

    if (labels.empty()) {
        ImGui::TextWrapped("当前没有附带类别名称，只显示编号即可。类别编号一般从 0 起依次递增。");
    } else {
        for (int i = 0; i < static_cast<int>(labels.size()); ++i) {
            const char* nm = labels[static_cast<size_t>(i)].empty() ? "(未命名)" : labels[static_cast<size_t>(i)].c_str();
            ImGui::BulletText("%d: %s", i, nm);
        }
    }
    spexContentPadEnd();
}

void WhizKidPlugin::drawCrosshairUI() {
    if (!canAccessCoreUi()) return;
    std::lock_guard<std::mutex> lk(m_cfgMutex);
    bool crosshairFound = false;
    {
        std::lock_guard<std::mutex> slk(m_stateMutex);
        crosshairFound = m_crosshairFound;
    }
    spexContentPadBegin();
    spexFormInsetBegin();
    if (spexBeginFormTable("tbl_crosshair")) {
        if (m_cfg.manualModeEnabled) {
            m_cfg.crosshairFinder.enabled = true;
            m_cfg.crosshairFinder.scopeCheckEnabled = false;
            spexFormRow("启用准心找色", [&]() {
                bool on = true;
                ImGui::BeginDisabled(true);
                spexToggle("##chEn", &on);
                ImGui::EndDisabled();
                ImGui::SameLine();
                ImGui::TextDisabled("手搓模式下强制开启");
            });
        } else {
            spexFormRow("启用准心找色", [&]() { spexToggle("##chEn", &m_cfg.crosshairFinder.enabled); });
        }
        spexFormRow("X描范围", [&]() { spexSliderInt("##chRangeX", &m_cfg.crosshairFinder.scanRangeX, 1, 400); });
        spexFormRow("Y轴上", [&]() { spexSliderInt("##chRangeYUp", &m_cfg.crosshairFinder.scanRangeYUp, 1, 400); });
        spexFormRow("Y轴下", [&]() { spexSliderInt("##chRangeYDown", &m_cfg.crosshairFinder.scanRangeYDown, 1, 400); });
        spexFormRow("最少匹配像素", [&]() { spexSliderInt("##chMin", &m_cfg.crosshairFinder.minMatchPixels, 1, 100); });
        spexFormRow("用于瞄准中心", [&]() { spexToggle("##chUseAsAimCenter", &m_cfg.crosshairFinder.useAsAimCenter); });
        spexFormRow("准心找色开镜判断", [&]() {
            if (!m_cfg.manualModeEnabled) {
                spexToggle("##chScope", &m_cfg.crosshairFinder.scopeCheckEnabled);
                return;
            }
            bool off = false;
            ImGui::BeginDisabled(true);
            spexToggle("##chScope", &off);
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::TextDisabled("手搓模式下固定持续找色");
        });
        spexFormRow("显示找色扫描范围", [&]() { spexToggle("##chScanVis", &m_cfg.showCrosshairScanRange); });
        spexFormRow("显示找色命中点", [&]() { spexToggle("##chHitVis", &m_cfg.showCrosshairHitMarker); });
        spexEndFormTable();
    }
    ImGui::Text("找色状态:");
    ImGui::SameLine();
    spexBadge(crosshairFound ? "已找到准星" : "未找到准星",
        crosshairFound ? ImVec4(0.13f, 0.34f, 0.18f, 0.95f) : ImVec4(0.32f, 0.14f, 0.14f, 0.95f),
        crosshairFound ? ImVec4(0.80f, 1.0f, 0.85f, 1.0f) : ImVec4(1.0f, 0.82f, 0.82f, 1.0f),
        96.0f);
    if (ImGui::Button("吸取屏幕中心颜色")) {
        std::lock_guard<std::mutex> frlk(m_rawMutex);
        if (!m_latestFrameBGRA.empty() && m_rawW > 0 && m_rawH > 0 && m_rawStride > 0) {
            const int x = m_rawW / 2;
            const int y = m_rawH / 2;
            const int sampleRadius = 2; // 5x5 中心窗口

            double sumR = 0.0, sumG = 0.0, sumB = 0.0;
            double sumS = 0.0, sumV = 0.0;
            double hueVecX = 0.0, hueVecY = 0.0;
            int sampleCount = 0;

            cv::Mat bgra(m_rawH, m_rawW, CV_8UC4, m_latestFrameBGRA.data(), m_rawStride);
            cv::Mat bgr, hsv;
            cv::cvtColor(bgra, bgr, cv::COLOR_BGRA2BGR);
            cv::cvtColor(bgr, hsv, cv::COLOR_BGR2HSV);

            for (int py = std::max(0, y - sampleRadius); py <= std::min(m_rawH - 1, y + sampleRadius); ++py) {
                const cv::Vec3b* rowBgr = bgr.ptr<cv::Vec3b>(py);
                const cv::Vec3b* rowHsv = hsv.ptr<cv::Vec3b>(py);
                for (int px = std::max(0, x - sampleRadius); px <= std::min(m_rawW - 1, x + sampleRadius); ++px) {
                    const cv::Vec3b bgrPx = rowBgr[px];
                    const cv::Vec3b hsvPx = rowHsv[px];
                    const double hDeg = static_cast<double>(hsvPx[0]) * 2.0;
                    const double s = static_cast<double>(hsvPx[1]);
                    const double v = static_cast<double>(hsvPx[2]);

                    sumB += static_cast<double>(bgrPx[0]);
                    sumG += static_cast<double>(bgrPx[1]);
                    sumR += static_cast<double>(bgrPx[2]);
                    sumS += s;
                    sumV += v;

                    // Hue 是环形量，使用向量平均；按饱和度加权，降低灰白像素对色相的干扰。
                    const double w = std::max(0.05, s / 255.0);
                    const double rad = hDeg * 3.14159265358979323846 / 180.0;
                    hueVecX += std::cos(rad) * w;
                    hueVecY += std::sin(rad) * w;
                    ++sampleCount;
                }
            }

            if (sampleCount > 0) {
                m_pickedR = static_cast<unsigned char>(std::clamp<int>(static_cast<int>(std::lround(sumR / sampleCount)), 0, 255));
                m_pickedG = static_cast<unsigned char>(std::clamp<int>(static_cast<int>(std::lround(sumG / sampleCount)), 0, 255));
                m_pickedB = static_cast<unsigned char>(std::clamp<int>(static_cast<int>(std::lround(sumB / sampleCount)), 0, 255));
                m_pickedS = static_cast<float>(sumS / sampleCount);
                m_pickedV = static_cast<float>(sumV / sampleCount);

                if (std::fabs(hueVecX) > 1e-6 || std::fabs(hueVecY) > 1e-6) {
                    const double hRad = std::atan2(hueVecY, hueVecX);
                    double hDeg = hRad * 180.0 / 3.14159265358979323846;
                    if (hDeg < 0.0) hDeg += 360.0;
                    m_pickedH = static_cast<float>(hDeg);
                } else {
                    // 极低饱和度时向量可能接近零，回退到中心像素色相。
                    m_pickedH = static_cast<float>(hsv.at<cv::Vec3b>(y, x)[0]) * 2.0f;
                }
                m_hasPickedColor = true;
            }
        }
    }
    ImGui::SameLine();
    if (m_hasPickedColor && ImGui::Button("应用到新色段(微容差)")) {
        WhizCrosshairFinderConfig::Segment s;
        s.name = "色段" + std::to_string(m_cfg.crosshairFinder.segments.size() + 1);
        s.enabled = true;
        // 纯精确值在实战画面中容易因后处理/采样抖动而漏检，默认给一组小容差。
        constexpr float kTolH = 2.0f;
        constexpr float kTolS = 6.0f;
        constexpr float kTolV = 6.0f;
        s.hMin = std::max(0.0f, m_pickedH - kTolH);
        s.hMax = std::min(360.0f, m_pickedH + kTolH);
        s.sMin = std::max(0.0f, m_pickedS - kTolS);
        s.sMax = std::min(255.0f, m_pickedS + kTolS);
        s.vMin = std::max(0.0f, m_pickedV - kTolV);
        s.vMax = std::min(255.0f, m_pickedV + kTolV);
        m_cfg.crosshairFinder.segments.push_back(std::move(s));
    }
    ImGui::SameLine();
    if (m_hasPickedColor && ImGui::Button("应用到新色段(带容差)")) {
        WhizCrosshairFinderConfig::Segment s;
        s.name = "色段" + std::to_string(m_cfg.crosshairFinder.segments.size() + 1);
        s.enabled = true;
        const float tolH = static_cast<float>(std::clamp(m_cfg.crosshairFinder.pickToleranceH, 0, 180));
        const float tolS = static_cast<float>(std::clamp(m_cfg.crosshairFinder.pickToleranceS, 0, 255));
        const float tolV = static_cast<float>(std::clamp(m_cfg.crosshairFinder.pickToleranceV, 0, 255));
        s.hMin = std::max(0.0f, m_pickedH - tolH);
        s.hMax = std::min(360.0f, m_pickedH + tolH);
        s.sMin = std::max(0.0f, m_pickedS - tolS);
        s.sMax = std::min(255.0f, m_pickedS + tolS);
        s.vMin = std::max(0.0f, m_pickedV - tolV);
        s.vMax = std::min(255.0f, m_pickedV + tolV);
        m_cfg.crosshairFinder.segments.push_back(std::move(s));
    }
    if (m_hasPickedColor) {
        ImGui::SameLine();
        ImGui::ColorButton("##pickedColorPreview", hsvToRgbUi(m_pickedH, m_pickedS, m_pickedV, 1.0f),
            ImGuiColorEditFlags_NoTooltip,
            ImVec2(20.0f, 20.0f));
        ImGui::SameLine();
        ImGui::Text("吸色: H%.0f S%.0f V%.0f", m_pickedH, m_pickedS, m_pickedV);
        ImGui::SameLine();
        ImGui::Text("RGB(%u,%u,%u)", static_cast<unsigned>(m_pickedR), static_cast<unsigned>(m_pickedG), static_cast<unsigned>(m_pickedB));
    }
    if (m_hasPickedColor && spexBeginFormTable("tbl_pick_tolerance")) {
        spexFormRow("H容差", [&]() { spexSliderInt("##pickTolH", &m_cfg.crosshairFinder.pickToleranceH, 0, 180); });
        spexFormRow("S容差", [&]() { spexSliderInt("##pickTolS", &m_cfg.crosshairFinder.pickToleranceS, 0, 255); });
        spexFormRow("V容差", [&]() { spexSliderInt("##pickTolV", &m_cfg.crosshairFinder.pickToleranceV, 0, 255); });
        spexEndFormTable();
    }
    ImGui::Separator();
    if (ImGui::Button("手动添加色段")) {
        WhizCrosshairFinderConfig::Segment s;
        s.name = "色段" + std::to_string(m_cfg.crosshairFinder.segments.size() + 1);
        s.enabled = true;
        m_cfg.crosshairFinder.segments.push_back(std::move(s));
    }
    ImGui::SameLine();
    if (ImGui::Button("清空所有色段")) {
        m_cfg.crosshairFinder.segments.clear();
    }
    ImGui::Separator();
    ImGui::TextDisabled("支持多色段，任一匹配即找到准星；“微容差”使用固定小容差，带容差按钮使用当前 H/S/V 容差参数。");
    ImGui::Spacing();
    for (size_t i = 0; i < m_cfg.crosshairFinder.segments.size(); ++i) {
        auto& s = m_cfg.crosshairFinder.segments[i];
        ImGui::PushID(static_cast<int>(i));
        const float midH = (s.hMin + s.hMax) * 0.5f;
        const float midS = (s.sMin + s.sMax) * 0.5f;
        const float midV = (s.vMin + s.vMax) * 0.5f;

        const ImGuiTreeNodeFlags segHdrFlags =
            ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap | ImGuiTreeNodeFlags_SpanAvailWidth;
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 6.0f));
        const bool opened = ImGui::CollapsingHeader((s.name.empty() ? "色段" : s.name).c_str(), segHdrFlags);
        ImGui::PopStyleVar();

        const ImVec2 hdrMin = ImGui::GetItemRectMin();
        const ImVec2 hdrMax = ImGui::GetItemRectMax();
        const float headerMidY = (hdrMin.y + hdrMax.y) * 0.5f;

        ImGui::SameLine(0.0f, 8.0f);
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, headerMidY - ImGui::GetFrameHeight() * 0.5f));
        ImGui::Checkbox("##segEnabled", &s.enabled);
        ImGui::SameLine(0.0f, 8.0f);
        {
            const float rowH = ImGui::GetFrameHeight();
            const float sq = std::max(14.0f, rowH - ImGui::GetStyle().FramePadding.y * 2.0f);
            const ImVec4 colRgb = hsvToRgbUi(midH, midS, midV);
            ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, headerMidY - sq * 0.5f));
            ImGui::ColorButton("##segPreviewMini", colRgb, ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoBorder, ImVec2(sq, sq));
        }
        ImGui::SameLine(0.0f, 8.0f);
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, headerMidY - ImGui::GetFrameHeight() * 0.5f));
        if (ImGui::SmallButton("删除")) {
            m_cfg.crosshairFinder.segments.erase(m_cfg.crosshairFinder.segments.begin() + static_cast<long long>(i));
            ImGui::PopID();
            break;
        }

        if (opened) {
            char nameBuf[64] = {};
            strncpy_s(nameBuf, s.name.c_str(), _TRUNCATE);
            if (ImGui::InputText("名称", nameBuf, sizeof(nameBuf))) s.name = nameBuf;
            ImGui::TextDisabled("H/S/V min-max:");
            auto drawCompactMinMax = [&](const char* tag, float* vMin, float* vMax, float lo, float hi) {
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(tag);
                ImGui::SameLine();
                ImGui::SetNextItemWidth(68.0f);
                ImGui::InputFloat((std::string("##") + tag + "Min").c_str(), vMin, 0.0f, 0.0f, "%.0f");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(68.0f);
                ImGui::InputFloat((std::string("##") + tag + "Max").c_str(), vMax, 0.0f, 0.0f, "%.0f");
                *vMin = std::clamp(*vMin, lo, hi);
                *vMax = std::clamp(*vMax, lo, hi);
                if (*vMin > *vMax) std::swap(*vMin, *vMax);
            };

            drawCompactMinMax("H", &s.hMin, &s.hMax, 0.0f, 360.0f);
            ImGui::SameLine(0.0f, 10.0f);
            drawCompactMinMax("S", &s.sMin, &s.sMax, 0.0f, 255.0f);
            ImGui::SameLine(0.0f, 10.0f);
            drawCompactMinMax("V", &s.vMin, &s.vMax, 0.0f, 255.0f);

            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("预览");
            ImGui::SameLine(42.0f);
            ImGui::ColorButton("##segPreviewLarge", hsvToRgbUi(midH, midS, midV),
                ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoBorder,
                ImVec2(40.0f, 18.0f));
        }
        ImGui::Spacing();
        ImGui::PopID();
    }
    spexFormInsetEnd();
    spexContentPadEnd();
}

void WhizKidPlugin::drawDeviceUI() {
    if (!canAccessCoreUi()) return;
    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    static const char* deviceNames[] = {"SendInput", "MAKCU", "Net", "DhzBox"};
    spexContentPadBegin();
    int current = static_cast<int>(cfg.deviceType);
    if (current < 0 || current >= IM_ARRAYSIZE(deviceNames)) current = 0;
    if (spexBeginFormTable("tbl_device")) {
        spexFormRow("设备类型", [&]() {
            if (spexCombo("devType", &current, deviceNames, IM_ARRAYSIZE(deviceNames))) {
                closeDevice();
                std::lock_guard<std::mutex> lk(m_cfgMutex);
                m_cfg.deviceType = static_cast<WhizDeviceType>(current);
                cfg.deviceType = m_cfg.deviceType;
            }
        });
        spexEndFormTable();
    }
    if (cfg.deviceType == WhizDeviceType::SendInput) {
        // no extra fields
    }
    // 设备类型切换时，必须断开当前连接，避免“旧设备连接状态”残留到新设备类型。
    // （已在上面 Combo 回调里 closeDevice）
    if (cfg.deviceType == WhizDeviceType::MAKCU) {
        if (spexBeginFormTable("tbl_makcu")) {
            char portBuf[64] = {};
            strncpy_s(portBuf, cfg.serialPort.c_str(), _TRUNCATE);
            spexFormRow("COM端口", [&]() {
                if (ImGui::InputText("##com", portBuf, sizeof(portBuf))) {
                    std::lock_guard<std::mutex> lk(m_cfgMutex);
                    m_cfg.serialPort = portBuf;
                }
            });
            int baud = cfg.baudRate;
            spexFormRow("波特率", [&]() {
                ImGui::InputInt("##baud", &baud);
            });
            if (baud != cfg.baudRate) {
                std::lock_guard<std::mutex> lk(m_cfgMutex);
                m_cfg.baudRate = std::clamp(baud, 9600, 4000000);
            }
            bool makcu4m = cfg.makcuUpgrade4MBaud;
            spexFormRow("4M升速", [&]() {
                if (ImGui::Checkbox("开启 4M 切速##makcu4m", &makcu4m)) {
                    std::lock_guard<std::mutex> lk(m_cfgMutex);
                    m_cfg.makcuUpgrade4MBaud = makcu4m;
                }
            });
            spexEndFormTable();
            ImGui::TextDisabled("默认留空：连接时自动扫描 CH340/CH343；填写 COM3 或仅数字则只连该口。");
            ImGui::TextDisabled(
                "说明：此处波特率须与设备当前串口线速率一致；仅「已连接」不代表速率已对上。");
            ImGui::TextDisabled(
                "若已连接但按键/移动无反应：多数为速率不一致——请把波特率改为 4000000，或保持 115200 并勾选「开启 "
                "4M 切速」后断开重连（由低速切到 4M）。");
            ImGui::TextDisabled(
                "若 4M 下异常再试：波特率改回 115200 并关闭「4M 切速」。");
        }
    } else if (cfg.deviceType == WhizDeviceType::Net) {
        if (spexBeginFormTable("tbl_net")) {
            char hostBuf[64] = {};
            strncpy_s(hostBuf, cfg.netHost.c_str(), _TRUNCATE);
            spexFormRow("IP", [&]() {
                if (ImGui::InputText("##ip", hostBuf, sizeof(hostBuf))) {
                    std::lock_guard<std::mutex> lk(m_cfgMutex);
                    m_cfg.netHost = hostBuf;
                }
            });
            int port = cfg.netPort;
            spexFormRow("端口", [&]() { ImGui::InputInt("##port", &port); });
            if (port != cfg.netPort) {
                std::lock_guard<std::mutex> lk(m_cfgMutex);
                m_cfg.netPort = std::clamp(port, 1, 65535);
            }
            char uuidBuf[64] = {};
            strncpy_s(uuidBuf, cfg.netUuid.c_str(), _TRUNCATE);
            spexFormRow("UUID", [&]() {
                if (ImGui::InputText("##uuid", uuidBuf, sizeof(uuidBuf))) {
                    std::lock_guard<std::mutex> lk(m_cfgMutex);
                    m_cfg.netUuid = uuidBuf;
                }
            });
            spexEndFormTable();
        }
    } else if (cfg.deviceType == WhizDeviceType::DhzBox) {
        if (spexBeginFormTable("tbl_dhz")) {
            char dhzHost[64] = {};
            strncpy_s(dhzHost, cfg.dhzHost.c_str(), _TRUNCATE);
            spexFormRow("DhzBox IP", [&]() {
                if (ImGui::InputText("##dhzip", dhzHost, sizeof(dhzHost))) {
                    std::lock_guard<std::mutex> lk(m_cfgMutex);
                    m_cfg.dhzHost = dhzHost;
                }
            });
            int dport = cfg.dhzPort;
            spexFormRow("DhzBox 端口", [&]() { ImGui::InputInt("##dhzport", &dport); });
            if (dport != cfg.dhzPort) {
                std::lock_guard<std::mutex> lk(m_cfgMutex);
                m_cfg.dhzPort = std::clamp(dport, 1, 65535);
            }
            int randv = cfg.dhzRandom;
            spexFormRow("DhzBox RANDOM", [&]() { ImGui::InputInt("##dhzrand", &randv); });
            if (randv != cfg.dhzRandom) {
                std::lock_guard<std::mutex> lk(m_cfgMutex);
                m_cfg.dhzRandom = randv;
            }
            spexEndFormTable();
        }
    }

    ImGui::Separator();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 12.0f);
    {
        const float padX = ImGui::GetCursorPosX();
        const float wrapPos = ImGui::GetCursorPos().x + std::max(80.0f, ImGui::GetContentRegionAvail().x);
        ImGui::PushTextWrapPos(wrapPos);
        const std::string connFull = std::string("连接状态: ") + m_connectionStatus;
        ImGui::TextWrapped("%s", connFull.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        ImGui::SetCursorPosX(padX);
        if (m_isConnected) {
            spexBadge("已连接", ImVec4(0.13f, 0.34f, 0.18f, 0.95f), ImVec4(0.80f, 1.0f, 0.85f, 1.0f), 86.0f);
        } else {
            spexBadge("未连接", ImVec4(0.32f, 0.14f, 0.14f, 0.95f), ImVec4(1.0f, 0.82f, 0.82f, 1.0f), 86.0f);
        }
        ImGui::SameLine();
        if (ImGui::Button(m_isConnected ? "断开连接" : "连接设备", ImVec2(86.0f, 0.0f))) {
            if (m_isConnected) closeDevice();
            else if (!initDevice()) m_stats.errorCount.fetch_add(1, std::memory_order_relaxed);
        }
        if (m_isConnected) {
            ImGui::SameLine();
            if (ImGui::Button("重连设备", ImVec2(86.0f, 0.0f))) {
                closeDevice();
                if (!initDevice()) m_stats.errorCount.fetch_add(1, std::memory_order_relaxed);
            }
            ImGui::SameLine();
            if (ImGui::Button("测试移动", ImVec2(86.0f, 0.0f)))
                testMoveDeviceImmediate(100, 100);
        }
    }

    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 12.0f);
    ImGui::TextUnformatted("按键状态:");
    ImGui::SameLine();
    auto drawKeyStateBadge = [&](const char* label, bool down) {
        if (down) spexBadge(label, ImVec4(0.13f, 0.34f, 0.18f, 0.95f), ImVec4(0.80f, 1.0f, 0.85f, 1.0f), 48.0f);
        else spexBadge(label, ImVec4(0.18f, 0.18f, 0.24f, 0.95f), ImVec4(0.78f, 0.80f, 0.88f, 1.0f), 48.0f);
    };
    drawKeyStateBadge("左键", monitorMouseLeft() != 0); ImGui::SameLine();
    drawKeyStateBadge("右键", monitorMouseRight() != 0); ImGui::SameLine();
    drawKeyStateBadge("中键", monitorMouseMiddle() != 0); ImGui::SameLine();
    drawKeyStateBadge("侧键1", monitorMouseSide1() != 0); ImGui::SameLine();
    drawKeyStateBadge("侧键2", monitorMouseSide2() != 0);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 12.0f);
    ImGui::TextUnformatted("手搓模式");
    if (spexBeginFormTable("tbl_device_manual_mode")) {
        spexFormRow("手搓模式(去热键)", [&]() { spexToggle("##manualModeDev", &m_cfg.manualModeEnabled); });
        if (m_cfg.manualModeEnabled) {
            spexFormRow("持续自瞄", [&]() { spexToggle("##manualAimDev", &m_cfg.manualContinuousAim); });
            spexFormRow("持续扳机", [&]() { spexToggle("##manualTrigDev", &m_cfg.manualContinuousTrigger); });
            spexFormRow("手搓动作需找色命中", [&]() { spexToggle("##manualRequireCrosshairHitDev", &m_cfg.manualRequireCrosshairHit); });
            spexFormRow("手搓压枪", [&]() { spexToggle("##manualRecoilDev", &m_cfg.manualRecoil); });

            ImGui::TextDisabled("手搓模式下：业务功能不再依赖热键，按勾选持续运行（仅保留紧急停机/总开关热键）。");

            // 手搓模式：强制统一参数，避免独立参数冲突
            m_cfg.useUnifiedParams = true;
            m_cfg.useUnifiedTriggerParams = true;
            m_cfg.useUnifiedMacroParams = true;
            m_cfg.useUnifiedRecoilParams = true;
        }
        spexEndFormTable();
    }

    spexContentPadEnd();
    return;
}

void WhizKidPlugin::drawConfigUI() {
    // 配置页临时放行：避免授权状态抖动造成“点加载配置即跳页”。
    refreshConfigList();
    spexContentPadBegin();
    spexFormInsetBegin();
    static char cfgName[128] = "main";
    static std::string lastShownName;
    if (lastShownName != m_currentConfigName) {
        strncpy_s(cfgName, m_currentConfigName.c_str(), _TRUNCATE);
        lastShownName = m_currentConfigName;
    }
    if (spexBeginFormTable("tbl_cfg")) {
        spexFormRow("配置名", [&]() { ImGui::InputText("##cfgName", cfgName, sizeof(cfgName)); });
        spexEndFormTable();
    }
    if (ImGui::Button("保存当前配置", ImVec2(120, 0))) saveConfigAs(cfgName);
    ImGui::SameLine();
    if (ImGui::Button("保存到当前文件", ImVec2(120, 0))) saveConfig();
    ImGui::Separator();
    static std::string pendingDeleteName;
    bool openDeletePopup = false;
    for (const auto& name : m_configNames) {
        ImGui::PushID(name.c_str());
        const bool isCurrent = (name == m_currentConfigName);
        if (isCurrent) ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "● %s (当前)", name.c_str());
        else ImGui::Text("  %s", name.c_str());
        ImGui::SameLine();
        if (ImGui::Button("加载", ImVec2(80, 0))) loadConfigByName(name);
        ImGui::SameLine();
        if (name != "main" && ImGui::Button("删除", ImVec2(80, 0))) {
            pendingDeleteName = name;
            openDeletePopup = true;
        }
        ImGui::PopID();
    }

    if (openDeletePopup) ImGui::OpenPopup("确认删除配置");

    if (ImGui::BeginPopupModal("确认删除配置", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("确定删除配置：%s ?", pendingDeleteName.empty() ? "(空)" : pendingDeleteName.c_str());
        ImGui::TextDisabled("删除后不可恢复。");
        ImGui::Spacing();
        if (ImGui::Button("确认删除", ImVec2(120, 0))) {
            if (!pendingDeleteName.empty() && pendingDeleteName != "main") {
                deleteConfigByName(pendingDeleteName);
            }
            pendingDeleteName.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("取消", ImVec2(120, 0))) {
            pendingDeleteName.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    spexFormInsetEnd();
    spexContentPadEnd();
}

void WhizKidPlugin::drawStatsUI() {
    if (!canAccessCoreUi()) return;
    size_t moveQueueDepth = 0;
    {
        std::lock_guard<std::mutex> qk(m_moveMutex);
        moveQueueDepth = m_moveQueue.size();
    }
    WhizAimPipeline::AsyncStats pstats{};
    if (m_pipeline) pstats = m_pipeline->getAsyncStats();

    spexContentPadBegin();
    ImGui::Text("状态标签");
    ImGui::SameLine();
    spexBadge(m_enabled.load() ? "插件已启用" : "插件未启用",
              m_enabled.load() ? ImVec4(0.13f, 0.30f, 0.18f, 0.95f) : ImVec4(0.30f, 0.15f, 0.15f, 0.95f),
              ImVec4(0.92f, 0.92f, 0.95f, 1.0f));
    ImGui::SameLine();
    spexBadge(m_isConnected ? "设备在线" : "设备离线",
              m_isConnected ? ImVec4(0.14f, 0.30f, 0.35f, 0.95f) : ImVec4(0.28f, 0.20f, 0.12f, 0.95f),
              ImVec4(0.92f, 0.92f, 0.95f, 1.0f));
    ImGui::Separator();
    ImGui::Text("帧计数: %llu", m_stats.frameCount.load());
    ImGui::Text("移动指令入队: %llu", m_stats.moveCmdCount.load());
    ImGui::Text("移动指令发送: %llu", m_stats.sentCmdCount.load());
    ImGui::Text("队列丢弃: %llu", m_stats.droppedCmdCount.load());
    ImGui::Text("串口接收包: %llu", m_stats.serialRxCount.load());
    ImGui::Text("心跳次数: %llu", m_stats.heartbeatCount.load());
    ImGui::Text("错误次数: %llu", m_stats.errorCount.load());
    ImGui::Text("按键掩码: 0x%02X", static_cast<unsigned int>(m_buttonMask.load()));
    ImGui::Separator();
    ImGui::Text("流水线线程: %s", pstats.running ? "运行中" : "未启用");
    ImGui::Text("三级缓冲A产出序号: %llu", pstats.producedA);
    ImGui::Text("三级缓冲B消费序号: %llu", pstats.consumedB);
    ImGui::Text("Stage2 sleep(ms): %d", pstats.stage2SleepMs);
    ImGui::Text("Stage3 sleep(ms): %d", pstats.stage3SleepMs);
    ImGui::Text("Move队列深度: %zu", moveQueueDepth);
    spexContentPadEnd();
}

void WhizKidPlugin::onDrawUI() {
    applyDeferredDisableIfNeeded();

    const bool delDown = (GetAsyncKeyState(VK_DELETE) & 0x8000) != 0;
    if (delDown && !m_delKeyWasDown) {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        m_cfg.aimEnabled = !m_cfg.aimEnabled;
    }
    m_delKeyWasDown = delDown;

    if (!ImGui::GetCurrentContext()) {
        if (g_whizImguiContext) ImGui::SetCurrentContext(g_whizImguiContext);
    }
    if (!ImGui::GetCurrentContext()) return;

    applySpexLikeStyle();

    if (m_focusStandaloneWindow) {
        ImGui::SetNextWindowFocus();
        m_focusStandaloneWindow = false;
    }

    if (m_disclaimerDeclined) {
        m_enabled.store(false);
        return;
    }

    if (!m_disclaimerAccepted) {
        ImGui::SetNextWindowSize(ImVec2(680, 520), ImGuiCond_Appearing);
        bool open = true;
        if (ImGui::Begin("免责声明确认", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize)) {
            ImGui::TextWrapped("请先阅读并确认以下条款：");
            ImGui::Separator();
            ImGui::BeginChild("disclaimer_text", ImVec2(0, 390), true);
            ImGui::TextWrapped("本插件及其相关说明、演示、代码（以下简称\"本工具\"）仅供学习人工智能算法、计算机视觉技术、硬件控制原理等合法研究目的使用。\n\n"
                             "使用者在下载、运行、修改或传播本工具前，应仔细阅读并完全理解以下条款：\n\n"
                             "1. 合法使用\n"
                             "   - 本工具不用于任何违反国家法律法规、平台规则、游戏用户协议或影响公平竞争环境的场景。\n"
                             "   - 不允许，也不支持任何正常经营中的线上游戏，一旦违反，作者有权无责任停止授权。\n"
                             "   - 使用者应确保其使用行为完全符合所在地区法律政策及所涉及软件、平台的用户协议。\n\n"
                             "2. 禁止违规用途\n"
                             "   使用者不得将本工具用于包括但不限于：\n"
                             "   - 游戏中的作弊、自瞄、透视、修改数据等破坏公平性的行为；\n"
                             "   - 影响他人正常游戏体验，造成经济损失或扰乱平台秩序的行为；\n"
                             "   - 任何形式的商业化、传播或提供违规外挂服务。\n\n"
                             "3. 风险自担\n"
                             "   - 任何因使用者使用、修改、传播本工具而产生的账号封禁、设备封禁、法律责任或其他风险，全部由使用者自行承担，与作者无关。\n\n"
                             "4. 无担保说明\n"
                             "   - 本工具以\"现状\"提供，不作任何技术保证、稳定性保证或适用性保证。作者不对任何直接或间接损失承担责任。\n\n"
                             "5. 学习研究目的声明\n"
                             "   作者发布本工具意在：\n"
                             "   - 帮助学习CV、深度学习、目标检测、C语言指令集调用等技术原理；\n"
                             "   - 探讨AI技术在不同领域的安全性、目标识别机制；\n"
                             "   - 推动人工智能技术的合理研究。\n\n"
                             "6. 视为接受\n"
                             "   使用者一旦使用或继续使用本工具，即视为完全接受本免责声明的全部条款。\n");
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.95f, 0.32f, 0.32f, 1.0f), "【风险提示】不同意将立即关闭插件功能，且不进入主界面。");
            ImGui::EndChild();
            ImGui::Spacing();
            if (ImGui::Button("我已阅读并同意", ImVec2(200, 0))) {
                m_disclaimerAccepted = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("不同意并关闭功能", ImVec2(200, 0))) {
                m_disclaimerAccepted = false;
                m_disclaimerDeclined = true;
                m_enabled.store(false);
                {
                    std::lock_guard<std::mutex> lk(m_cfgMutex);
                    m_cfg.aimEnabled = false;
                }
                m_showStandaloneWindow = false;
                m_uiMinimized = false;
            }
        }
        ImGui::End();
        return;
    }

    if (!isLicenseAuthorized()) {
        // 强收口：未授权时强制回会员中心，禁止进入主功能菜单
        m_showStandaloneWindow = true;
        m_uiMinimized = false;

        ImGui::SetNextWindowSize(ImVec2(680, 360), ImGuiCond_Appearing);
        bool open = true;
        if (ImGui::Begin("会员中心", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize)) {
            drawMembershipUI();
        }
        ImGui::End();
        return;
    }

    if (m_uiMinimized) {
        if (m_barIntroPlaying) {
            m_barIntroT = std::min(1.0f, m_barIntroT + ImGui::GetIO().DeltaTime * 8.0f);
            if (m_barIntroT >= 0.999f) {
                m_barIntroT = 1.0f;
                m_barIntroPlaying = false;
            }
        }
        const float barAlpha = m_barIntroPlaying ? easeOutCubic(m_barIntroT) : 1.0f;

        auto vkLabel = [](int vk) -> std::string {
            if (vk <= 0) return "无";
            if (vk == VK_LBUTTON) return "左键";
            if (vk == VK_RBUTTON) return "右键";
            if (vk == VK_MBUTTON) return "中键";
            if (vk == VK_XBUTTON1) return "侧键1";
            if (vk == VK_XBUTTON2) return "侧键2";
            if (vk == VK_SHIFT) return "Shift";
            char buf[32] = {};
            sprintf_s(buf, "VK_%d", vk);
            return buf;
        };

        WhizConfig cfg;
        {
            std::lock_guard<std::mutex> lk(m_cfgMutex);
            cfg = m_cfg;
        }

        ImGui::SetNextWindowSize(ImVec2(980.0f, 460.0f), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.98f * barAlpha);
        if (ImGui::Begin("Whiz Kid 迷你面板", nullptr,
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize)) {
            ImGui::SetWindowFontScale(1.02f);
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, barAlpha);

            {
                const float w = ImGui::GetCursorPos().x + std::max(120.0f, ImGui::GetContentRegionAvail().x);
                ImGui::PushTextWrapPos(w);
                ImGui::TextWrapped("Whiz Kid | %s", m_connectionStatus.c_str());
                ImGui::PopTextWrapPos();
            }
            if (ImGui::Button("展开")) {
                m_uiMinimized = false;
                m_windowIntroAlpha = 0.0f;
                m_windowIntroOffsetY = 8.0f;
                m_windowIntroPlaying = true;
                m_windowOutroPlaying = false;
                m_windowOutroT = 0.0f;
            }
            ImGui::SameLine();
            if (ImGui::Button("关闭")) m_showStandaloneWindow = false;

            ImGui::Separator();
            ImGui::TextUnformatted("运行状态");

            if (ImGui::BeginTable("mini_status_table", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
                ImGui::TableSetupColumn("项目", ImGuiTableColumnFlags_WidthFixed, 220.0f);
                ImGui::TableSetupColumn("状态");
                ImGui::TableHeadersRow();

                auto row = [&](const char* k, const std::string& v, const ImVec4* c = nullptr) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextUnformatted(k);
                    ImGui::TableSetColumnIndex(1);
                    if (c) ImGui::TextColored(*c, "%s", v.c_str());
                    else ImGui::TextUnformatted(v.c_str());
                };

                const ImVec4 green(0.45f, 0.85f, 0.45f, 1.0f);
                const ImVec4 red(0.90f, 0.42f, 0.42f, 1.0f);

                float flashCurH = 0.0f;
                int trigPhase = 0;
                bool trigIn = false;
                {
                    std::lock_guard<std::mutex> slk(m_stateMutex);
                    flashCurH = m_overlayFlashAreaRatio;
                    trigPhase = m_overlayTriggerPhase;
                    trigIn = m_overlayTriggerInTrig;
                }

                auto keyName = [](int k) -> const char* {
                    if (k == 1) return "左键";
                    if (k == 2) return "右键";
                    if (k == 3) return "中键";
                    if (k == 4) return "侧键1";
                    if (k == 5) return "侧键2";
                    if (k == 6) return "Shift";
                    return "未设置";
                };
                auto keyDownById = [](int k) -> bool {
                    int vk = 0;
                    if (k == 1) vk = VK_LBUTTON;
                    else if (k == 2) vk = VK_RBUTTON;
                    else if (k == 3) vk = VK_MBUTTON;
                    else if (k == 4) vk = VK_XBUTTON1;
                    else if (k == 5) vk = VK_XBUTTON2;
                    else if (k == 6) vk = VK_SHIFT;
                    if (vk <= 0) return false;
                    return (GetAsyncKeyState(vk) & 0x8000) != 0;
                };
                const int aimSlots[5] = {cfg.aimButton, cfg.aimButton2, cfg.aimButton3, cfg.aimButton4, cfg.aimButton5};
                const auto activeAimSlotIndexMini = [&](const WhizConfig& c) -> int {
                    const int ks[] = {c.aimButton, c.aimButton2, c.aimButton3, c.aimButton4, c.aimButton5};
                    bool down[5] = {false, false, false, false, false};
                    for (int i = 0; i < 5; ++i) down[i] = ks[i] > 0 && keyDownById(ks[i]);
                    static bool s_prevDown[5] = {false, false, false, false, false};
                    static std::deque<int> s_pressOrder;
                    for (int i = 0; i < 5; ++i) {
                        if (down[i] && !s_prevDown[i]) {
                            const int id = i + 1;
                            s_pressOrder.erase(std::remove(s_pressOrder.begin(), s_pressOrder.end(), id), s_pressOrder.end());
                            s_pressOrder.push_back(id);
                        }
                    }
                    for (int i = 0; i < 5; ++i) {
                        if (!down[i] && s_prevDown[i]) {
                            const int id = i + 1;
                            s_pressOrder.erase(std::remove(s_pressOrder.begin(), s_pressOrder.end(), id), s_pressOrder.end());
                        }
                        s_prevDown[i] = down[i];
                    }
                    if (c.aimMultiKeyPriorityMode == 2) {
                        for (int i = 0; i < 5; ++i) if (down[i]) return i + 1;
                        return 0;
                    }
                    if (c.aimMultiKeyPriorityMode == 1) {
                        for (int id : s_pressOrder) {
                            const int idx = id - 1;
                            if (idx >= 0 && idx < 5 && down[idx]) return id;
                        }
                        return 0;
                    }
                    for (auto it = s_pressOrder.rbegin(); it != s_pressOrder.rend(); ++it) {
                        const int id = *it;
                        const int idx = id - 1;
                        if (idx >= 0 && idx < 5 && down[idx]) return id;
                    }
                    return 0;
                };
                const int activeAimSlotIdx = cfg.manualModeEnabled ? 1 : activeAimSlotIndexMini(cfg);
                const int activeAimKeyId = (activeAimSlotIdx >= 1 && activeAimSlotIdx <= 5) ? aimSlots[activeAimSlotIdx - 1] : 0;
                int pendingAimKeyId = 0;
                for (int i = 0; i < 5; ++i) {
                    if (aimSlots[i] > 0) {
                        pendingAimKeyId = aimSlots[i];
                        break;
                    }
                }
                const int activeParamKey = cfg.useUnifiedParams
                    ? std::clamp(cfg.aimButton, 1, 6)
                    : std::clamp(m_buttonParamsSelectedKey, 1, 6);
                const std::string src = cfg.useUnifiedParams
                    ? "全局（统一参数）"
                    : (std::string("按键独立（") + keyName(activeParamKey) + "）");
                int pidAlgDisplay = std::clamp(cfg.pidAlgorithm, 0, 6);
                bool pidEnabledDisplay = cfg.pidEnabled;
                if (!cfg.useUnifiedParams) {
                    auto it = cfg.buttonParams.find(activeParamKey);
                    if (it != cfg.buttonParams.end()) {
                        pidAlgDisplay = std::clamp(it->second.pidAlgorithm, 0, 6);
                        pidEnabledDisplay = it->second.pidEnabled;
                    }
                }
                std::string alg = "Whiz内置";
                if (pidAlgDisplay == 1) alg = "复杂模式";
                else if (pidAlgDisplay == 2) alg = "动态阈值";
                else if (pidAlgDisplay == 3) alg = "微分预测";
                else if (pidAlgDisplay == 4) alg = "锁死PID";
                else if (pidAlgDisplay == 5) alg = "自适应控制器";
                else if (pidAlgDisplay == 6) alg = "积分分离PID";
                if (!pidEnabledDisplay) alg = std::string("已关闭（") + alg + "）";

                auto devName = [](WhizDeviceType t) -> const char* {
                    if (t == WhizDeviceType::SendInput) return "SendInput";
                    if (t == WhizDeviceType::MAKCU) return "MAKCU";
                    if (t == WhizDeviceType::Net) return "Net";
                    if (t == WhizDeviceType::DhzBox) return "DhzBox";
                    return "Unknown";
                };
                std::string dzMode = cfg.deadzone.mode == 0 ? "范围" : "时间";
                std::string dzState = cfg.deadzone.enabled ? (std::string("开(") + dzMode + ")") : "关";
                if (m_deadzoneActive) dzState += " | 命中";
                std::string devState = m_isConnected ? "已连接" : "未连接";
                if (!m_isConnected) {
                    if (!isLicenseAuthorized() || m_connectionStatus.find("未授权") != std::string::npos) devState = "认证锁定";
                    else if (m_connectionStatus.find("心跳") != std::string::npos) devState = "心跳失败";
                    else if (m_connectionStatus.find("串口") != std::string::npos ||
                             m_connectionStatus.find("COM") != std::string::npos ||
                             m_connectionStatus.find("MAKCU") != std::string::npos) devState = "串口未开";
                    else if (m_connectionStatus.find("失败") != std::string::npos) devState = m_connectionStatus;
                }
                const std::string activeAimKeyText = activeAimKeyId > 0
                    ? (std::string(keyName(activeAimKeyId)) + "（槽位" + std::to_string(activeAimSlotIdx) + "）")
                    : (pendingAimKeyId > 0
                        ? (std::string("未触发（待按：") + keyName(std::clamp(pendingAimKeyId, 1, 6)) + "）")
                        : "未设置");
                const std::string effectiveParamKeyText = cfg.useUnifiedParams
                    ? "全局"
                    : std::string(keyName(activeParamKey));
                const std::string slotModeText = cfg.useUnifiedParams ? "统一参数槽位" : "按键独立槽位";

                row("当前配置", m_currentConfigName);
                row("设备", std::string(devName(cfg.deviceType)) + " | " + devState, m_isConnected ? &green : &red);
                row("当前参数槽位", slotModeText, cfg.useUnifiedParams ? &green : &red);
                row("参数来源", src);
                row("当前生效参数键", effectiveParamKeyText, cfg.useUnifiedParams ? &green : &red);
                row("当前激活自瞄键", activeAimKeyText, activeAimKeyId > 0 ? &green : (pendingAimKeyId > 0 ? &green : &red));
                row("自瞄", cfg.aimEnabled ? "开" : "关", cfg.aimEnabled ? &green : &red);
                row("PID算法", alg, pidEnabledDisplay ? &green : &red);
                row("自瞄范围", std::to_string(std::clamp(cfg.aimRangePercent, 10, 100)) + "%");
                row("鼠标死区", dzState, cfg.deadzone.enabled ? &green : &red);
                row("轨迹人性化", cfg.humanize.enabled ? "开" : "关", cfg.humanize.enabled ? &green : &red);
                row("跟踪", cfg.plbTrack.enabled
                        ? (std::string("开 | ") + (cfg.plbTrack.trackBackend == 1 ? "新追踪" : "默认追踪"))
                        : "关",
                    cfg.plbTrack.enabled ? &green : &red);
                row("压枪", cfg.plbRecoil.enabled ? "开" : "关", cfg.plbRecoil.enabled ? &green : &red);
                row("扳机开关", cfg.trigger.enabled ? "开" : "关", cfg.trigger.enabled ? &green : &red);
                row("扳机阶段",
                    std::string(WhizKidPlugin::trigUiPhaseLabel(trigPhase)) + " | 圈" + (trigIn ? "内" : "外"),
                    cfg.trigger.enabled ? &green : &red);
                row("自动背闪", cfg.macro.flashDodgeEnabled ? "开" : "关", cfg.macro.flashDodgeEnabled ? &green : &red);

                ImGui::EndTable();
            }

            ImGui::PopStyleVar();
        }
        ImGui::End();
        return;
    }

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 targetSize(1100.0f, 760.0f);
    ImVec2 basePos(vp->Pos.x + (vp->Size.x - targetSize.x) * 0.5f,
                   vp->Pos.y + (vp->Size.y - targetSize.y) * 0.5f);
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        if (m_cfg.uiWindowPosSaved) {
            basePos.x = m_cfg.uiWindowPosX;
            basePos.y = m_cfg.uiWindowPosY;
        }
    }
    float introAlpha = 1.0f;
    float introOffsetY = 0.0f;
    if (m_windowIntroPlaying) {
        const float dt = ImGui::GetIO().DeltaTime;
        m_windowIntroAlpha = std::min(1.0f, m_windowIntroAlpha + dt * 3.8f);
        const float eased = easeOutCubic(m_windowIntroAlpha);
        introAlpha = eased;
        introOffsetY = (1.0f - eased) * 12.0f;
        if (m_windowIntroAlpha >= 0.999f) {
            m_windowIntroPlaying = false;
            m_windowIntroAlpha = 1.0f;
        }
    }
    if (m_windowOutroPlaying) {
        m_windowOutroT = std::min(1.0f, m_windowOutroT + ImGui::GetIO().DeltaTime * 6.5f);
        const float easedOut = easeInCubic(m_windowOutroT);
        introAlpha *= (1.0f - easedOut);
        introOffsetY += easedOut * 8.0f;
        if (m_windowOutroT >= 0.999f) {
            m_windowOutroPlaying = false;
            m_windowOutroT = 0.0f;
            m_uiMinimized = true;
            m_barIntroPlaying = true;
            m_barIntroT = 0.0f;
            return;
        }
    }
    ImGui::SetNextWindowBgAlpha(0.98f * introAlpha);
    ImGui::SetNextWindowSize(targetSize, ImGuiCond_FirstUseEver);
    if (m_windowIntroPlaying) {
        ImGui::SetNextWindowPos(
            ImVec2(basePos.x, basePos.y + introOffsetY),
            ImGuiCond_Always);
    }
    bool windowOpen = true;
    char windowTitle[96] = {};
    std::snprintf(windowTitle, sizeof(windowTitle), "Whiz Kid 设置 v%s", getVersion());
    if (!ImGui::Begin(windowTitle, &windowOpen, ImGuiWindowFlags_NoCollapse)) {
        ImGui::End();
        if (!windowOpen) {
            m_showStandaloneWindow = true;
            m_windowOutroPlaying = true;
            m_windowOutroT = 0.0f;
        }
        return;
    }
    if (!windowOpen) {
        ImGui::End();
        m_showStandaloneWindow = true;
        m_windowOutroPlaying = true;
        m_windowOutroT = 0.0f;
        return;
    }
    ImGui::SetWindowFontScale(1.06f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, introAlpha);
    m_showStandaloneWindow = true;
    static int activePage = 0;
    static int pendingPage = 0; // 0设备 1自瞄 2鼠标死区 3压枪 4扳机 5宏 6背闪 7类别 8准心 9配置
    static float pageAlpha = 1.0f;
    static bool pageTransitioning = false;
    static bool pageSwitched = true;
    static float pageTransT = 1.0f;
    static float pageOffsetX = 0.0f;
    const float dt = ImGui::GetIO().DeltaTime;

    // UI显示层强拦截：未授权状态只允许免责声明/会员中心，禁止进入功能菜单页。
    // 但配置页(9)允许停留，避免用户在“加载配置”时被立即打回首页造成跳页体验。
    if (!canAccessCoreUi() && pendingPage != 9 && activePage != 9) {
        pendingPage = 0;
        activePage = 0;
    }
    const ImVec2 ws = ImGui::GetContentRegionAvail();
    const float leftW = 230.0f;

    ImGui::BeginChild("left_nav", ImVec2(leftW, ws.y), true, ImGuiWindowFlags_NoScrollbar);
    ImGui::Dummy(ImVec2(0, 8));
    spexBrandHeader("天才", "少年", "Whiz Kid");
    ImGui::Separator();
    static float navAnim[10] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    auto navBtn = [&](int iconType, const char* label, int idx) {
        const float target = (idx == pendingPage) ? 1.0f : 0.0f;
        const float speed = 8.0f; // about 120ms style response
        navAnim[idx] = navAnim[idx] + (target - navAnim[idx]) * std::clamp(dt * speed, 0.0f, 1.0f);
        const float eased = easeOutCubic(navAnim[idx]);
        if (spexNavIconButton(iconType, label, idx == pendingPage, eased, ImVec2(-1, 33))) {
            if (idx == 0 || requireAuthorizedAction("ui.navigate", false)) {
                pendingPage = idx;
            }
        }
    };
    navBtn(6, "设备", 0);
    navBtn(1, "自瞄", 1);
    navBtn(0, "鼠标死区", 2);
    navBtn(5, "压枪", 3);
    navBtn(8, "扳机", 4);
    navBtn(7, "宏功能", 5);
    navBtn(4, "自动背闪", 6);
    navBtn(3, "类别", 7);
    navBtn(2, "准心找色", 8);
    navBtn(9, "配置", 9);
    if (!pageTransitioning && pendingPage != activePage) {
        pageTransitioning = true;
        pageSwitched = false;
        pageTransT = 0.0f;
    }
    if (pageTransitioning) {
        pageTransT = std::min(1.0f, pageTransT + dt * 5.0f);
        const float eased = easeInOutCubic(pageTransT);
        if (!pageSwitched) {
            pageAlpha = 1.0f - eased;
            pageOffsetX = -7.0f * eased;
            if (pageTransT >= 1.0f) {
                activePage = pendingPage;
                pageSwitched = true;
                pageTransT = 0.0f;
            }
        } else {
            pageAlpha = eased;
            pageOffsetX = 7.0f * (1.0f - eased);
            if (pageTransT >= 1.0f) {
                pageTransitioning = false;
                pageAlpha = 1.0f;
                pageOffsetX = 0.0f;
            }
        }
    } else {
        pageAlpha = 1.0f;
        pageOffsetX = 0.0f;
    }
    ImGui::Separator();
    if (ImGui::Button("最小化为条", ImVec2(-1, 28))) {
        m_windowOutroPlaying = true;
        m_windowOutroT = 0.0f;
    }
    ImGui::EndChild();

    ImGui::SameLine();
    constexpr float footerH = 40.0f;
    ImGui::BeginChild("right_content", ImVec2(0, ws.y), false);
    ImGui::BeginChild("right_body", ImVec2(0, ws.y - footerH), false, ImGuiWindowFlags_NoScrollbar);
    spexBeginControlSkin();
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, pageAlpha);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + pageOffsetX);
    ImGui::Dummy(ImVec2(0, 6));
    if (activePage == 0) {
        spexSectionTitle("[设备]");
        const float gap = 10.0f;
        const float colW = (ImGui::GetContentRegionAvail().x - gap) * 0.52f;
        ImGui::BeginChild("dev_col_left", ImVec2(colW, 0), false);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 0));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 0));
        if (spexCardBegin("card_device_conn", 0.0f)) {
            spexCardHeader("设备连接");
            drawDeviceUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("dev_col_right", ImVec2(0, 0), false);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 1));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 1));
        if (spexCardBegin("card_update_notice", 200.0f)) {
            char title[64] = {};
            std::snprintf(title, sizeof(title), "更新公告 v%s", getVersion());
            spexCardHeader(title);
            spexContentPadBegin();
            const float noticeH = 280.0f;
            // 固定高度 + 竖向滚动条，内容仅一份；需要时用滚轮查看，无自动滚动。
            ImGui::BeginChild("update_notice_scroll", ImVec2(0, noticeH), false, ImGuiWindowFlags_AlwaysVerticalScrollbar);
            ImGui::TextWrapped("v2.1.0 更新说明：");
            ImGui::Separator();
            ImGui::TextWrapped(
                "• 自瞄控制：多了一种 PID 相关调法（含「积分分离」等），在「自瞄 / PID」里能选算法、看说明。改完请点保存配置；若主程序有缓存，重载一次插件更保险。");
            ImGui::TextWrapped("• 复杂模式：已优化；各参数说明请悬停对应行标签。");
            ImGui::TextWrapped(
                "• 类别编号：填「优先 / 滞后 / 其它」等类别 ID 时，界面提示更清楚，减少填错；请仍和你当前模型里的类别编号一致。");
            ImGui::TextWrapped(
                "• MAKCU 设备：串口可自动找常见转接芯片（如 CH340/CH343），连接、握手更顺；连不上时看设备页提示排查。");
            ImGui::TextWrapped(
                "• 目标跟踪：除「默认追踪」外，多了「新追踪」可选，两种只能开一个；换方案会清空当前跟踪记忆，避免乱套。新追踪下面有中文参数，鼠标悬停小问号可看含义。");
            ImGui::TextWrapped(
                "• 版本：本窗口标题会显示 v2.1.0，方便确认已经换成这一版插件。");
            ImGui::Separator();
            ImGui::TextWrapped(
                "建议：先在「设备连接」里用「测试移动」确认鼠标能动，再调自瞄和跟踪；重要改动后记得保存配置。");
            ImGui::EndChild();
            spexContentPadEnd();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 2));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 2));
        if (spexCardBegin("card_device_tip", 150.0f)) {
            spexCardHeader("设备提示");
            spexContentPadBegin();
            ImGui::TextWrapped(
                "连接失败时请检查 IP/端口/UUID 或串口参数，Net/DhzBox 需设备在线并允许监听。"
                " Net 模式在本机 UDP 端口 1 接收键鼠回传（常见 kmbox Net 用法）；能连上但没反应时请放行防火墙或检查端口占用。");
            ImGui::Separator();
            ImGui::TextWrapped("建议先使用“测试移动”验证链路，再进行自瞄参数调试。");
            spexContentPadEnd();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 3));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 3));
        if (spexCardBegin("card_humanize", 250.0f)) {
            spexCardHeader("人性化设置");
            drawHumanizeUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 4));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 4));
        if (spexCardBegin("card_device_state", 180.0f)) {
            spexCardHeader("当前状态");
            spexContentPadBegin();
            {
                const float wrapPos = ImGui::GetCursorPos().x + std::max(80.0f, ImGui::GetContentRegionAvail().x);
                ImGui::PushTextWrapPos(wrapPos);
                ImGui::TextWrapped("连接状态: %s", m_connectionStatus.c_str());
                ImGui::PopTextWrapPos();
            }
            ImGui::Text("插件启用: %s", m_enabled.load() ? "是" : "否");
            ImGui::Text("设备连接: %s", m_isConnected ? "是" : "否");
            ImGui::Separator();
            ImGui::Text("自瞄开关: %s", m_cfg.aimEnabled ? "开启" : "关闭");
            ImGui::TextDisabled("快捷键: DEL");
            spexContentPadEnd();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 5));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 5));
        if (spexCardBegin("card_member_state", 170.0f)) {
            spexCardHeader("会员状态");
            spexContentPadBegin();
            ImGui::Text("当前会员: %s", m_licenseStatusText.c_str());
            ImGui::Text("到期时间: %s", m_licenseExpireText.c_str());
            ImGui::Text("套餐: %s", m_licensePlanTypeLabel.c_str());
            ImGui::Text("授权可用: %s", isLicenseAuthorized() ? "是" : "否");

            ImGui::Separator();
            if (isLicenseAuthorized()) {
                ImGui::TextColored(ImVec4(0.40f, 0.95f, 0.45f, 1.0f), "状态正常，可执行会员功能");
            } else {
                ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.55f, 1.0f), "当前不可用，请前往会员中心处理");
            }
            spexContentPadEnd();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::EndChild();
    } else if (activePage == 1) {
        spexSectionTitle("[自瞄]");
        const float gap = 10.0f;
        const float colW = (ImGui::GetContentRegionAvail().x - gap) * 0.52f;
        const float availY = ImGui::GetContentRegionAvail().y - 6.0f;
        const float colGap = 10.0f;
        const float leftTop = availY * 0.32f;
        const float leftBottom = std::max(120.0f, availY - leftTop - colGap);
        const float rightTop = availY * 0.42f;
        const float rightMid = std::max(120.0f, availY - rightTop - colGap);
        ImGui::BeginChild("aim_col_left", ImVec2(colW, 0), false);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 0));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 0));
        if (spexCardBegin("card_general", leftTop)) {
            spexCardHeader("基础设置");
            drawGeneralUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 1));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 1));
        if (spexCardBegin("card_pid", leftBottom)) {
            spexCardHeader("PID 参数");
            drawPidUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("aim_col_right", ImVec2(0, 0), false);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 2));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 2));
        if (spexCardBegin("card_button", rightTop)) {
            spexCardHeader("按键独立参数");
            drawButtonParamsUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 3));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 3));
        if (spexCardBegin("card_target", rightMid)) {
            spexCardHeader("目标与限制");
            drawTargetUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::EndChild();
    } else if (activePage == 2) {
        spexSectionTitle("[鼠标死区]");
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 0));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 0));
        if (spexCardBegin("card_deadzone", 0.0f)) {
            spexCardHeader("鼠标死区");
            drawDeadzoneUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    } else if (activePage == 3) {
        spexSectionTitle("[压枪]");
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 0));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 0));
        if (spexCardBegin("card_recoil", 0.0f)) {
            spexCardHeader("压枪参数");
            drawRecoilUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    } else if (activePage == 4) {
        spexSectionTitle("[扳机]");
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 0));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 0));
        if (spexCardBegin("card_trigger", 0.0f)) {
            spexCardHeader("扳机");
            drawTriggerUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    } else if (activePage == 5) {
        spexSectionTitle("[宏功能]");
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 0));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 0));
        if (spexCardBegin("card_macro", 0.0f)) {
            spexCardHeader("宏功能");
            drawMacroUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    } else if (activePage == 6) {
        spexSectionTitle("[自动背闪]");
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 0));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 0));
        if (spexCardBegin("card_backflash", 0.0f)) {
            spexCardHeader("自动背闪");
            drawBackflashUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    } else if (activePage == 7) {
        spexSectionTitle("[类别]");
        const float gap = 10.0f;
        const float colW = (ImGui::GetContentRegionAvail().x - gap) * 0.52f;
        ImGui::BeginChild("class_col_left", ImVec2(colW, 0), false);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 0));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 0));
        if (spexCardBegin("card_class_main", 0.0f)) {
            spexCardHeader("类别配置");
            drawClassUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("class_col_right", ImVec2(0, 0), false);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 1));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 1));
        if (spexCardBegin("card_class_tip", 200.0f)) {
            spexCardHeader("配置说明");
            spexContentPadBegin();
            ImGui::TextWrapped("以下规则用于三级目标筛选与冻结补偿：");
            ImGui::Separator();
            ImGui::BulletText("[优先级] 优先目标 > 滞后目标 > 其它目标。只有当前层无可用目标时，才会降级到下一层。");
            ImGui::BulletText("[类别ID] 填写模型类别ID；当类别ID = -1 时，该层禁用。");
            ImGui::BulletText("[锁定范围] 锁定范围最小值/最大值为目标框内比例：0=顶部，1=底部；左侧竖框会实时显示该区间。");
            ImGui::BulletText("[置信度] 最小置信度用于过滤检测结果；最小置信度 = 0 表示不过滤（不是禁用）。");
            ImGui::BulletText("[冻结] 头部冻结时长(ms)用于优先目标短暂丢失时保持上次头部点；=0 表示不启用。多人同屏时用离头最近的滞后全身框配对。");
            spexContentPadEnd();
        }
        ImGui::EndChild();
        ImGui::Spacing();
        if (spexCardBegin("card_class_model", 0.0f)) {
            spexCardHeader("模型信息");
            drawModelClassReferenceUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::EndChild();
    } else if (activePage == 8) {
        spexSectionTitle("[准心找色]");
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 0));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 0));
        if (spexCardBegin("card_crosshair")) {
            spexCardHeader("准心找色");
            drawCrosshairUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    } else if (activePage == 9) {
        spexSectionTitle("[配置]");
        const float gap = 10.0f;
        const float colW = (ImGui::GetContentRegionAvail().x - gap) * 0.52f;
        ImGui::BeginChild("cfg_col_left", ImVec2(colW, 0), false);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 0));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 0));
        if (spexCardBegin("card_config_main", 0.0f)) {
            spexCardHeader("配置管理");
            drawConfigUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("cfg_col_right", ImVec2(0, 0), false);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 1));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 1));
        if (spexCardBegin("card_stats", 260.0f)) {
            spexCardHeader("运行状态");
            drawStatsUI();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, spexStaggerAlpha(pageAlpha, 2));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spexStaggerOffset(pageAlpha, 2));
        if (spexCardBegin("card_cfg_tip", 110.0f)) {
            spexCardHeader("保存建议");
            spexContentPadBegin();
            ImGui::TextWrapped("调参前建议先“保存当前配置”，模型切换后再保存一次，便于回滚。");
            spexContentPadEnd();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::EndChild();
    }
    ImGui::PopStyleVar();
    spexEndControlSkin();
    ImGui::EndChild(); // right_body

    ImGui::BeginChild("right_footer", ImVec2(0, footerH), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::Separator();
    spexContentPadBegin();
    ImGui::TextDisabled("Whiz Kid | 配置与调试面板");
    ImGui::SameLine();
    spexBadge(m_isConnected ? "设备在线" : "设备离线",
              m_isConnected ? ImVec4(0.14f, 0.30f, 0.22f, 0.95f) : ImVec4(0.30f, 0.14f, 0.14f, 0.95f),
              ImVec4(0.92f, 0.92f, 0.95f, 1.0f));
    spexContentPadEnd();
    ImGui::EndChild(); // right_footer

    ImGui::EndChild();
    ImGui::PopStyleVar(); // intro alpha
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        const ImVec2 p = ImGui::GetWindowPos();
        m_cfg.uiWindowPosSaved = true;
        m_cfg.uiWindowPosX = p.x;
        m_cfg.uiWindowPosY = p.y;
    }
    ImGui::End();
}
