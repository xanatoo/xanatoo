// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Tab items use AllowOverlap so the close button can sit on the tab. ImGui
// then ignores a click on the first frame the pointer is over the item.
// A mouse already hovered; a finger tap is that first frame. Feeding the
// tap as a touchscreen (what imgui_sdl3.cpp does for SDL_TOUCH_MOUSEID)
// lets ImGui hover for a frame before the button, and the click lands.
// The same batch tagged as a mouse presses an ordinary button and not the
// New Tab plus.

#include "imgui.h"
#include "imgui_internal.h"

#include <cassert>
#include <cfloat>

namespace {

struct Strip {
  ImVec2 plus{};
  ImVec2 two{};
  ImVec2 plain{};
  bool plus_pressed = false;
  bool two_selected = false;
  bool plain_pressed = false;
};

void draw_strip(Strip& s) {
  ImGui::SetNextWindowPos(ImVec2(0.f, 0.f), ImGuiCond_Always);
  ImGui::SetNextWindowSize(ImVec2(480.f, 96.f), ImGuiCond_Always);
  const ImGuiWindowFlags flags =
      ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
      ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse;
  ImGui::Begin("##tabs", nullptr, flags);
  if (ImGui::BeginTabBar("##bar", ImGuiTabBarFlags_FittingPolicyScroll |
                                      ImGuiTabBarFlags_Reorderable)) {
    if (ImGui::BeginTabItem("One")) ImGui::EndTabItem();
    bool open = true;
    const bool two = ImGui::BeginTabItem("Two", &open);
    const ImRect two_bb(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    if (two_bb.GetWidth() > 1.f) s.two = two_bb.GetCenter();
    if (two) ImGui::EndTabItem();
    s.two_selected = two;
    if (ImGui::TabItemButton("+##new-tab", ImGuiTabItemFlags_Trailing))
      s.plus_pressed = true;
    const ImRect plus_bb(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    if (plus_bb.GetWidth() > 1.f) s.plus = plus_bb.GetCenter();
    ImGui::EndTabBar();
  }
  if (ImGui::Button("plain")) s.plain_pressed = true;
  const ImRect plain_bb(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
  if (plain_bb.GetWidth() > 1.f) s.plain = plain_bb.GetCenter();
  ImGui::End();
}

void pump(Strip& s, int frames) {
  for (int i = 0; i < frames; ++i) {
    ImGui::NewFrame();
    draw_strip(s);
    ImGui::Render();
  }
}

// One poll's worth of events, in the order a finger tap reaches ImGui:
// position, press (SDL may omit motion, so the press repeats the position),
// release, then the lift clears the pointer.
void tap(ImVec2 p, ImGuiMouseSource source) {
  ImGuiIO& io = ImGui::GetIO();
  io.AddMouseSourceEvent(source);
  io.AddMousePosEvent(p.x, p.y);
  io.AddMousePosEvent(p.x, p.y);
  io.AddMouseButtonEvent(0, true);
  io.AddMousePosEvent(p.x, p.y);
  io.AddMouseButtonEvent(0, false);
  io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
}

struct Session {
  Session() {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(480.f, 200.f);
    io.DeltaTime = 1.f / 60.f;
    unsigned char* pixels = nullptr;
    int w = 0, h = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
    io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    pump(strip, 3);
    assert(strip.plus.x > 1.f && strip.two.x > 1.f && strip.plain.y > 1.f);
    strip.plus_pressed = strip.plain_pressed = false;
  }
  ~Session() { ImGui::DestroyContext(); }
  Strip strip;
};

}  // namespace

void test_tab_bar_touch() {
  {
    Session s;
    tap(s.strip.plain, ImGuiMouseSource_Mouse);
    pump(s.strip, 8);
    assert(s.strip.plain_pressed);
    assert(!s.strip.plus_pressed);
    s.strip.plain_pressed = s.strip.plus_pressed = false;
    tap(s.strip.plus, ImGuiMouseSource_Mouse);
    pump(s.strip, 8);
    assert(!s.strip.plus_pressed);
    s.strip.plus_pressed = false;
    tap(s.strip.two, ImGuiMouseSource_Mouse);
    pump(s.strip, 8);
    assert(!s.strip.two_selected);
  }
  {
    Session s;
    tap(s.strip.plain, ImGuiMouseSource_TouchScreen);
    pump(s.strip, 8);
    assert(s.strip.plain_pressed);
    s.strip.plain_pressed = s.strip.plus_pressed = false;
    tap(s.strip.plus, ImGuiMouseSource_TouchScreen);
    pump(s.strip, 8);
    assert(s.strip.plus_pressed);
  }
  {
    Session s;
    tap(s.strip.two, ImGuiMouseSource_TouchScreen);
    pump(s.strip, 8);
    assert(s.strip.two_selected);
  }
  {
    Session s;
    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
    io.AddMousePosEvent(s.strip.plus.x, s.strip.plus.y);
    pump(s.strip, 2);
    io.AddMouseButtonEvent(0, true);
    pump(s.strip, 1);
    io.AddMouseButtonEvent(0, false);
    pump(s.strip, 2);
    assert(s.strip.plus_pressed);
  }
}
