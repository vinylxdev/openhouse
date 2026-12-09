#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <limits>
#include <nlohmann/json.hpp>
#include "lh/input_sink.hpp"
#include "lh/session.hpp"
#include "platform/platform.hpp"

namespace {
using nlohmann::json;

class SessionMotionSmoothing : public testing::Test {
 protected:
  void SetUp() override {
    path_ = std::filesystem::temp_directory_path() /
            ("lh-motion-" + std::to_string(lh::platform::ProcessId()) + ".json");
    Write(json::object());
  }
  void TearDown() override {
    session_.reset();
    std::filesystem::remove(path_);
  }
  void Write(const json& settings) { std::ofstream(path_) << settings; }
  void Load() {
    session_.reset();
    lh::SessionOptions options;
    options.settingsPath = path_.string();
    options.replayPath = path_.string() + ".no-such-capture";
    options.steamDatabasePath = "-";
    options.preinitDirectory = "-";
    session_ = lh::Session::Create(options);
    std::string error;
    // Reads settings before failing to open the nonexistent replay; never opens USB.
    ASSERT_FALSE(session_->Start(&error));
  }
  void Attach(const std::string& serial, const std::string& role = "generic_tracker") {
    auto* input = dynamic_cast<lh::IInputSink*>(session_.get());
    ASSERT_NE(input, nullptr);
    input->OnDeviceAttached(serial, json{{"device_class", role}, {"lighthouse_config",
        {{"modelPoints", {{0, 0, 0}}}, {"modelNormals", {{0, 0, 1}}}}}}.dump());
  }
  double Smoothing(const std::string& serial) {
    for (const auto& device : session_->Snapshot().devices)
      if (device.info.serial == serial) return device.info.motionSmoothingMs;
    ADD_FAILURE() << "no device " << serial;
    return -1;
  }
  std::filesystem::path path_;
  std::unique_ptr<lh::Session> session_;
};

TEST_F(SessionMotionSmoothing, PerDeviceOptInAndHeadsetExclusion) {
  Load();
  Attach("body");
  Attach("reference");
  Attach("headset", "hmd");
  EXPECT_EQ(Smoothing("body"), 0);
  session_->SetDeviceMotionSmoothing("body", 0.04);
  session_->SetDeviceMotionSmoothing("headset", 0.04);
  EXPECT_DOUBLE_EQ(Smoothing("body"), 40);
  EXPECT_EQ(Smoothing("reference"), 0);
  EXPECT_EQ(Smoothing("headset"), 0);
  session_->SetDeviceEnabled("body", false);
  session_->SetDeviceEnabled("body", true);
  EXPECT_DOUBLE_EQ(Smoothing("body"), 40);
  auto* input = dynamic_cast<lh::IInputSink*>(session_.get());
  input->OnDeviceDetached("body");
  Attach("body");
  EXPECT_DOUBLE_EQ(Smoothing("body"), 40);
}

TEST_F(SessionMotionSmoothing, PersistsWithoutReplacingOtherSettings) {
  Write({{"deviceMotionSmoothingMs", {{"body", 70}}}, {"trackerNames", {{"body", "Waist"}}},
         {"roles", {{"body", "generic_tracker"}}}});
  Load();
  Attach("body");
  EXPECT_DOUBLE_EQ(Smoothing("body"), 70);
  session_->SetDeviceMotionSmoothing("body", 0.025);
  Load();
  Attach("body");
  EXPECT_DOUBLE_EQ(Smoothing("body"), 25);
  const json saved = json::parse(std::ifstream(path_));
  EXPECT_EQ(saved["trackerNames"]["body"], "Waist");
  EXPECT_EQ(saved["roles"]["body"], "generic_tracker");
  session_->SetDeviceMotionSmoothing("body", 0);
  Load();
  Attach("body");
  EXPECT_EQ(Smoothing("body"), 0);
}

TEST_F(SessionMotionSmoothing, InvalidValuesAreIgnoredAndLargeValuesClamped) {
  Write({{"deviceMotionSmoothingMs", {{"large", 900}, {"negative", -5}, {"text", "50"}, {"headset", 80}}}});
  Load();
  for (const char* serial : {"large", "negative", "text"}) Attach(serial);
  Attach("headset", "hmd");
  EXPECT_DOUBLE_EQ(Smoothing("large"), 150);
  EXPECT_EQ(Smoothing("negative"), 0);
  EXPECT_EQ(Smoothing("text"), 0);
  EXPECT_EQ(Smoothing("headset"), 0);
  session_->SetDeviceMotionSmoothing("large", std::numeric_limits<double>::quiet_NaN());
  EXPECT_DOUBLE_EQ(Smoothing("large"), 150);
}
}  // namespace
