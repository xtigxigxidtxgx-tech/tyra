#pragma once

#include <tyra>
#include <vector>

namespace Racer {

class RacerGame : public Tyra::Game {
 public:
  RacerGame(Tyra::Engine* engine);
  ~RacerGame();

  void init();
  void loop();

 private:
  void updatePlayer();
  void updateWeapon();

  Tyra::Engine* engine;
  Tyra::StaticPipeline stapip;

  // Arma AK-47
  Tyra::StaticMesh* akMesh = nullptr;
  Tyra::StaPipOptions akOptions;

  // Cámara y jugador
  Tyra::Vec4 playerPos;
  Tyra::Vec4 cameraLookAt;
  float yaw = 0.0f;
  float pitch = 0.0f;
  float walkBob = 0.0f;
};

}  // namespace Racer
