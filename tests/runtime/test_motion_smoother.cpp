#include <gtest/gtest.h>
#include <limits>
#include "runtime/motion_smoother.hpp"

namespace {
using lh::runtime::MotionSmoother;
constexpr double kPi = 3.14159265358979323846;

Eigen::Isometry3d Pose(double x, double yaw = 0) {
  Eigen::Isometry3d pose = Eigen::Isometry3d::Identity();
  pose.translation().x() = x;
  pose.linear() = Eigen::AngleAxisd(yaw, Eigen::Vector3d::UnitY()).toRotationMatrix();
  return pose;
}

TEST(MotionSmoother, ReducesPositionRotationAndPredictedJitter) {
  MotionSmoother smoother;
  smoother.SetTimeConstant(0.05);
  double inputPosition = 0, outputPosition = 0, predictedPosition = 0, inputRotation = 0, outputRotation = 0;
  for (int i = 0; i < 2000; ++i) {
    const double time = i / 500.0;
    const double wave = std::sin(2 * kPi * 40 * time);
    const auto input = Pose(0.001 * wave, 0.005 * wave);
    const auto& out = smoother.Update(time, input);
    if (i < 500) continue;
    inputPosition += input.translation().squaredNorm();
    outputPosition += out.pose.translation().squaredNorm();
    predictedPosition += (out.pose.translation() + 0.01 * out.velocity).squaredNorm();
    inputRotation += std::pow(Eigen::AngleAxisd(input.rotation()).angle(), 2);
    outputRotation += std::pow(Eigen::AngleAxisd(out.pose.rotation()).angle(), 2);
  }
  EXPECT_LT(std::sqrt(outputPosition / inputPosition), 0.25);
  EXPECT_LT(std::sqrt(predictedPosition / inputPosition), 0.4);
  EXPECT_LT(std::sqrt(outputRotation / inputRotation), 0.25);
}

TEST(MotionSmoother, AdaptsToFastMotionWithBoundedLag) {
  MotionSmoother smoother;
  smoother.SetTimeConstant(0.10);
  MotionSmoother::Result out;
  for (int i = 0; i <= 500; ++i) out = smoother.Update(i / 250.0, Pose(i / 250.0, 2 * i / 250.0));
  EXPECT_GE(2 - out.pose.translation().x(), 0);
  EXPECT_LT(2 - out.pose.translation().x(), 0.015);  // under 15 ms at 1 m/s
  EXPECT_NEAR(out.velocity.x(), 1.0, 0.02);
  EXPECT_LT(Eigen::AngleAxisd(out.pose.rotation().transpose() * Pose(2, 4).rotation()).angle(), 0.05);
  EXPECT_NEAR(out.angularVelocity.y(), 2.0, 0.02);
}

TEST(MotionSmoother, PollingTheSameTimestampDoesNotAdvanceIt) {
  MotionSmoother smoother;
  smoother.SetTimeConstant(0.05);
  smoother.Update(0, Pose(0));
  const auto once = smoother.Update(0.01, Pose(0.01));
  for (int i = 0; i < 100; ++i) {
    const auto& again = smoother.Update(0.01, Pose(0.02));
    EXPECT_TRUE(again.pose.isApprox(once.pose, 1e-12));
    EXPECT_TRUE(again.velocity.isApprox(once.velocity, 1e-12));
  }
}

TEST(MotionSmoother, ResetsAfterGapsClockChangesAndTrackingJumps) {
  MotionSmoother smoother;
  smoother.SetTimeConstant(0.05);
  smoother.Update(1, Pose(0));
  smoother.Update(1.01, Pose(0.01));
  EXPECT_TRUE(smoother.Update(2, Pose(0.1)).pose.isApprox(Pose(0.1)));
  EXPECT_TRUE(smoother.Update(0.5, Pose(0.2)).pose.isApprox(Pose(0.2)));
  EXPECT_TRUE(smoother.Update(0.51, Pose(3)).pose.isApprox(Pose(3)));
  EXPECT_TRUE(smoother.Update(0.52, Pose(3, kPi)).pose.isApprox(Pose(3, kPi)));
  smoother.Reset();  // invalid/coasting/held output resets the state in DeviceTracker
  const auto& reacquired = smoother.Update(0.53, Pose(3.1));
  EXPECT_TRUE(reacquired.pose.isApprox(Pose(3.1)));
  EXPECT_TRUE(reacquired.velocity.isZero());
  EXPECT_TRUE(reacquired.angularVelocity.isZero());
}

TEST(MotionSmoother, DisabledAndChangedSettingsDoNotReuseOldHistory) {
  MotionSmoother smoother;
  EXPECT_FALSE(smoother.Enabled());
  smoother.Update(0, Pose(0));
  EXPECT_TRUE(smoother.Update(0.01, Pose(0.02)).pose.isApprox(Pose(0.02)));
  smoother.SetTimeConstant(0.05);
  EXPECT_TRUE(smoother.Update(0.02, Pose(0.03)).pose.isApprox(Pose(0.03)));
  smoother.Update(0.03, Pose(0.04));
  smoother.SetTimeConstant(0);
  EXPECT_TRUE(smoother.Update(0.04, Pose(0.05)).pose.isApprox(Pose(0.05)));
  smoother.SetTimeConstant(std::numeric_limits<double>::quiet_NaN());
  EXPECT_FALSE(smoother.Enabled());
}

TEST(MotionSmoother, InvalidTimestampDoesNotPoisonFollowingSamples) {
  MotionSmoother smoother;
  smoother.SetTimeConstant(0.05);
  smoother.Update(std::numeric_limits<double>::quiet_NaN(), Pose(0));
  EXPECT_TRUE(smoother.Update(1, Pose(0.1)).pose.isApprox(Pose(0.1)));
  EXPECT_TRUE(smoother.Update(1.01, Pose(0.11)).pose.matrix().allFinite());
}

TEST(MotionSmoother, SimilarResponseAtDifferentSampleRates) {
  auto follow = [](int hz) {
    MotionSmoother smoother;
    smoother.SetTimeConstant(0.05);
    MotionSmoother::Result out;
    for (int i = 0; i <= 2 * hz; ++i) out = smoother.Update(double(i) / hz, Pose(0.2 * i / hz, 0.6 * i / hz));
    return out;
  };
  const auto slow = follow(60), fast = follow(1000);
  EXPECT_LT((slow.pose.translation() - fast.pose.translation()).norm(), 0.0005);
  EXPECT_LT(Eigen::AngleAxisd(slow.pose.rotation().transpose() * fast.pose.rotation()).angle(), 0.002);
}

TEST(MotionSmoother, RotationWrapAndRoomAxesDoNotIntroduceJumps) {
  MotionSmoother original, transformed;
  original.SetTimeConstant(0.05);
  transformed.SetTimeConstant(0.05);
  const auto frame = Eigen::Translation3d(2, -1, 3) * Eigen::AngleAxisd(0.7, Eigen::Vector3d(1, 2, 3).normalized());
  for (int i = 0; i < 200; ++i) {
    const auto pose = Pose(i * 0.001, (179 + i * 0.02) * kPi / 180);
    const auto a = original.Update(i / 500.0, pose);
    const auto b = transformed.Update(i / 500.0, frame * pose);
    EXPECT_TRUE(b.pose.isApprox(frame * a.pose, 1e-10));
    EXPECT_TRUE(b.velocity.isApprox(frame.rotation() * a.velocity, 1e-9));
    EXPECT_LT(Eigen::AngleAxisd(a.pose.rotation().transpose() * pose.rotation()).angle(), 0.05);
    EXPECT_TRUE(a.angularVelocity.allFinite());
  }
}
}  // namespace
