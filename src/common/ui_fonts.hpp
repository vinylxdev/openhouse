#pragma once

#include <map>
#include <string_view>
#include <tuple>

#include <imgui.h>

namespace lh::ui {

inline constexpr float kTitleSize = 26.f;
inline constexpr float kLargeSize = 39.f;

// One per ImGui context. ImGui also uses the active face at title sizes.
class AppFonts {
 public:
  // Poll the shared language setting and select the default font before ImGui::NewFrame().
  void Apply();
  ImFont* Get(std::string_view language, float scale);

 private:
  std::map<std::tuple<int, bool, int>, ImFont*> fonts_;   // by face, integer scale, letter spacing (px)
};

// A language's own face at the current scale (the language picker shows each name in it); null before Apply().
ImFont* LanguageFont(std::string_view language);

}  // namespace lh::ui
