#include <gtest/gtest.h>

#include "common/ui_fonts.hpp"

namespace {

class UiFonts : public ::testing::Test {
 protected:
  void SetUp() override {
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(800, 600);
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  }

  void TearDown() override { ImGui::DestroyContext(); }

  lh::ui::AppFonts fonts;
};

TEST_F(UiFonts, SwitchesRegionalGlyphsAndReusesFacesAtTitleSizes) {
  ImFont* chinese = fonts.Get("zh-Hans", 1.f);
  ImFont* japanese = fonts.Get("ja", 1.f);
  EXPECT_NE(chinese, japanese);
  EXPECT_EQ(chinese, fonts.Get("zh-Hans", 1.f));
  EXPECT_NE(chinese, fonts.Get("zh-Hans", 2.f));   // 2 px between letters there, not 1
  ImGui::GetIO().FontDefault = chinese;
  ImGui::NewFrame();
  for (ImFont* face : {chinese, japanese, chinese}) {
    for (float size : {13.f, lh::ui::kTitleSize, lh::ui::kLargeSize}) {
      ImGui::PushFont(face, size);
      const auto* han = ImGui::GetFontBaked()->FindGlyphNoFallback(0x5668);  // Regional forms of 器.
      const auto* latin = ImGui::GetFontBaked()->FindGlyphNoFallback('A');
      EXPECT_NE(han, nullptr);
      EXPECT_NE(latin, nullptr);
      if (han) {
        EXPECT_STREQ(face->Sources[han->SourceIdx]->Name,
                     face == japanese ? "OpenHousePixel-ja.ttf" : "OpenHousePixel-zh-Hans.ttf");
        EXPECT_FLOAT_EQ(han->AdvanceX, size * 12.f / 13.f + 1.f);   // and 1 px between letters
      }
      if (latin) EXPECT_EQ(static_cast<unsigned>(latin->SourceIdx), 1u);   // Fusion Pixel's too, not Proggy's
      ImGui::PopFont();
    }
  }
  ImGui::EndFrame();
}

TEST_F(UiFonts, EveryLanguageDrawsInFusionPixel) {
  ImFont* english = fonts.Get("en", 1.5f);
  ImFont* japanese = fonts.Get("ja", 1.5f);
  ImFont* korean = fonts.Get("ko", 1.f);
  EXPECT_NE(english, japanese);
  EXPECT_EQ(english, fonts.Get("tr", 1.25f));
  EXPECT_EQ(fonts.Get("en", 1.f), fonts.Get("ru", 1.f));
  EXPECT_STREQ(english->Sources[0]->Name, "ProggyForever.ttf");   // the sizes only
  EXPECT_STREQ(english->Sources[1]->Name, "OpenHousePixel-latin.ttf");
  EXPECT_STREQ(japanese->Sources[1]->Name, "OpenHousePixel-ja.ttf");
  EXPECT_STREQ(korean->Sources[1]->Name, "OpenHousePixel-ko.ttf");
  ImGui::GetIO().FontDefault = english;
  ImGui::NewFrame();
  // English, Turkish and Russian letters, all from the Latin subset at 12/13 of the size.
  for (ImWchar cp : {ImWchar('A'), ImWchar('%'), ImWchar(0x0131), ImWchar(0x011F), ImWchar(0x0416)}) {
    const auto* g = ImGui::GetFontBaked()->FindGlyphNoFallback(cp);
    ASSERT_NE(g, nullptr) << cp;
    EXPECT_EQ(static_cast<unsigned>(g->SourceIdx), 1u) << cp;
  }
  ImGui::PushFont(korean, 13.f);
  const auto* hangul = ImGui::GetFontBaked()->FindGlyphNoFallback(0xD55C);   // 한
  ASSERT_NE(hangul, nullptr);
  EXPECT_STREQ(korean->Sources[hangul->SourceIdx]->Name, "OpenHousePixel-ko.ttf");
  EXPECT_FLOAT_EQ(hangul->AdvanceX, 13.f);
  ImGui::PopFont();
  ImGui::EndFrame();
}

}  // namespace
