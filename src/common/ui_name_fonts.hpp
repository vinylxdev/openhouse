#pragma once

#include <filesystem>
#include <string>

#include <imgui.h>

#include "platform/platform.hpp"

namespace lh::ui {

inline void MergeTrackerNameFonts(ImFontAtlas& atlas) {
#ifdef _WIN32
  const auto dir = platform::FsPath(platform::Env("WINDIR")) / "Fonts";
  const std::filesystem::path candidates[] = {
      dir / "segoeui.ttf", dir / "msyh.ttc", dir / "mingliub.ttc", dir / "msgothic.ttc", dir / "malgun.ttf"};
#else
  const std::filesystem::path candidates[] = {
      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
      "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
      "/usr/share/fonts/TTF/DejaVuSans.ttf",          // Arch
      "/usr/share/fonts/noto/NotoSans-Regular.ttf",   // Arch
      "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
      "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
      "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
      "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
      "/usr/share/fonts/google-noto-sans-cjk-vf-fonts/NotoSansCJK-VF.ttc"};
#endif
  ImFontConfig merge;
  merge.MergeMode = true;
  merge.Flags = ImFontFlags_NoLoadError;
  // The OpenGL2 backend builds the atlas on demand from the installed fonts.
  for (const auto& path : candidates) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error)) continue;
    const auto utf8 = path.u8string();
    // CJK glyphs at the main font's size read smaller and denser than the Latin text around them. Drawn a bit
    // larger they still fit in the main font's line height, which is what rows and buttons are sized from.
    const auto name = path.filename().string();
    const bool cjk = name.find("CJK") != std::string::npos || name == "msyh.ttc" || name == "mingliub.ttc" ||
                     name == "msgothic.ttc" || name == "malgun.ttf";
    ImFontConfig cfg = merge;
    // a merged font's size against the main font's is the scale its glyphs are drawn at
    if (cjk && !atlas.Fonts.empty() && !atlas.Fonts.back()->Sources.empty())
      cfg.SizePixels = atlas.Fonts.back()->Sources[0]->SizePixels * 1.12f;
    atlas.AddFontFromFileTTF(reinterpret_cast<const char*>(utf8.c_str()), 0.0f, &cfg);
  }
}

}  // namespace lh::ui
