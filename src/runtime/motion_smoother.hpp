// Optional motion filtering after tracking and correction glides, before host prediction.
// Speed-adaptive low-pass filtering (Casiez, Roussel, Vogel, CHI 2012):
// https://gery.casiez.net/1euro/ . Vector norms keep the response independent of room axes;
// rotations use shortest-arc quaternion interpolation. No sample window or heap allocation.
#pragma once

#include <algorithm>
#include <cmath>
#include <Eigen/Geometry>

namespace lh::runtime {

class MotionSmoother {
 public:
  struct Result {
    Eigen::Isometry3d pose = Eigen::Isometry3d::Identity();
    Eigen::Vector3d velocity = Eigen::Vector3d::Zero();
    Eigen::Vector3d angularVelocity = Eigen::Vector3d::Zero();
  };

  void SetTimeConstant(double seconds) {
    seconds = std::isfinite(seconds) ? std::clamp(seconds, 0.0, 0.15) : 0.0;
    if (seconds == seconds_) return;
    seconds_ = seconds;
    Reset();
  }
  bool Enabled() const { return seconds_ > 0; }
  void Reset() { haveSample_ = false; }

  const Result& Update(double time, const Eigen::Isometry3d& pose) {
    if (!std::isfinite(time) || !pose.matrix().allFinite()) {
      Reset();
      result_ = Result{};
      result_.pose = pose;
      return result_;
    }
    const double dt = time - time_;
    const Eigen::Quaterniond rotation(pose.rotation());
    const Eigen::Quaterniond previous(raw_.rotation());
    const Eigen::Vector3d turn = RotationDelta(previous, rotation);
    // Reacquisition, a changed clock, or a tracking jump starts at the new pose.
    if (!Enabled() || !haveSample_ || dt < 0 || dt >= 0.25 ||
        (pose.translation() - raw_.translation()).squaredNorm() > 0.25 || turn.norm() > 1.5707963267948966) {
      result_ = Result{};
      result_.pose = pose;
      derivative_.setZero();
      angularDerivative_.setZero();
    } else if (dt == 0) {
      return result_;  // polling the same sample must not advance the filter
    } else {
      const double derivativeAlpha = Alpha(5.0, dt);
      derivative_ += derivativeAlpha * ((pose.translation() - raw_.translation()) / dt - derivative_);
      angularDerivative_ += derivativeAlpha * (turn / dt - angularDerivative_);
      const double minimumCutoff = 1.0 / (kTwoPi * seconds_);
      // beta units: Hz/(m/s) for position, Hz/(rad/s) for rotation.
      const double positionAlpha = Alpha(minimumCutoff + 20.0 * derivative_.norm(), dt);
      const double rotationAlpha = Alpha(minimumCutoff + 4.0 * angularDerivative_.norm(), dt);
      const Eigen::Vector3d oldPosition = result_.pose.translation();
      const Eigen::Quaterniond oldRotation(result_.pose.rotation());
      result_.pose.translation() += positionAlpha * (pose.translation() - result_.pose.translation());
      const Eigen::Quaterniond filtered = oldRotation.slerp(rotationAlpha, rotation).normalized();
      result_.pose.linear() = filtered.toRotationMatrix();
      // Filter the derivatives of the displayed pose too. Otherwise host prediction can
      // put the suppressed jitter straight back. Acceleration is omitted by the caller.
      const Eigen::Vector3d velocity = (result_.pose.translation() - oldPosition) / dt;
      const Eigen::Vector3d angularVelocity = RotationDelta(oldRotation, filtered) / dt;
      result_.velocity += derivativeAlpha * (velocity - result_.velocity);
      result_.angularVelocity += derivativeAlpha * (angularVelocity - result_.angularVelocity);
    }
    raw_ = pose;
    time_ = time;
    haveSample_ = true;
    return result_;
  }

 private:
  static constexpr double kTwoPi = 6.283185307179586;
  static double Alpha(double cutoff, double dt) { return dt / (dt + 1.0 / (kTwoPi * cutoff)); }
  static Eigen::Vector3d RotationDelta(const Eigen::Quaterniond& from, const Eigen::Quaterniond& to) {
    Eigen::Quaterniond delta = (to * from.conjugate()).normalized();
    if (delta.w() < 0) delta.coeffs() *= -1;
    const Eigen::AngleAxisd angle(delta);
    return angle.axis() * angle.angle();
  }

  double seconds_ = 0, time_ = 0;
  bool haveSample_ = false;
  Eigen::Isometry3d raw_ = Eigen::Isometry3d::Identity();
  Eigen::Vector3d derivative_ = Eigen::Vector3d::Zero(), angularDerivative_ = Eigen::Vector3d::Zero();
  Result result_;
};

}  // namespace lh::runtime
