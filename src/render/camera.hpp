// Câmera orbital em torno de um ponto-alvo.
#pragma once

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace cardiac {

class OrbitCamera {
 public:
  void reset(const glm::vec3& target) {
    target_ = target;
    yaw_ = 0.0f;
    pitch_ = 0.05f;
    distance_ = 30.0f;
  }
  void rotate(float dx, float dy) {
    yaw_ -= dx * 0.008f;
    pitch_ = std::clamp(pitch_ + dy * 0.008f, -1.5f, 1.5f);
  }
  void zoom(float steps) { distance_ = std::clamp(distance_ * std::pow(0.9f, steps), 8.0f, 90.0f); }
  void pan(float dx, float dy) {
    const glm::vec3 r = right(), u = up();
    const float k = distance_ * 0.0016f;
    target_ += (-dx * r + dy * u) * k;
  }
  void setAngles(float yaw, float pitch) {
    yaw_ = yaw;
    pitch_ = pitch;
  }
  void setDistance(float d) { distance_ = d; }

  glm::vec3 position() const {
    return target_ + distance_ * glm::vec3(std::sin(yaw_) * std::cos(pitch_), std::sin(pitch_),
                                           std::cos(yaw_) * std::cos(pitch_));
  }
  glm::vec3 forward() const { return glm::normalize(target_ - position()); }
  glm::vec3 right() const { return glm::normalize(glm::cross(forward(), glm::vec3(0, 1, 0))); }
  glm::vec3 up() const { return glm::cross(right(), forward()); }
  glm::mat4 view() const { return glm::lookAt(position(), target_, glm::vec3(0, 1, 0)); }
  glm::mat4 projection(float aspect) const { return glm::perspective(glm::radians(32.0f), aspect, 2.0f, 200.0f); }
  // Direção da luz principal: acima e à direita da câmera.
  glm::vec3 lightDir() const { return glm::normalize(-forward() * 0.75f + up() * 0.55f + right() * 0.35f); }
  float yaw() const { return yaw_; }
  float pitch() const { return pitch_; }
  float distance() const { return distance_; }
  glm::vec3 target() const { return target_; }

 private:
  glm::vec3 target_{0.0f};
  float yaw_ = 0.0f, pitch_ = 0.05f, distance_ = 30.0f;
};

}  // namespace cardiac
