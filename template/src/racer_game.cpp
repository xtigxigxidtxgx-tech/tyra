#include "racer_game.hpp"
#include <cmath>

namespace Racer {

using namespace Tyra;

RacerGame::RacerGame(Engine* t_engine) { engine = t_engine; }

RacerGame::~RacerGame() {
  if (akMesh != nullptr) {
    delete akMesh;
  }
}

void RacerGame::init() {
  // Inicializar pipeline 3D estático
  stapip.setRenderer(&engine->renderer);

  // Fondo oscuro tipo vacío/cielo nocturno
  engine->renderer.setClearScreenColor(Color(15.0f, 18.0f, 28.0f));

  // Posición inicial del jugador en el centro del piso 10x10 (altura ojos = 1.8)
  playerPos = Vec4(0.0f, 1.8f, 0.0f);
  cameraLookAt = Vec4(0.0f, 1.8f, -1.0f);

  // Cargar AK-47 suelto desde la misma carpeta del .elf (sin PNG)
  ObjLoaderOptions objOptions;
  objOptions.scale = 0.08f;
  objOptions.flipUVs = true;

  auto data = ObjLoader::load(FileUtils::fromCwd("ak47.obj"), objOptions);
  akMesh = new StaticMesh(data.get());

  // Evitar parpadeo del arma en primera persona
  akOptions.frustumCulling = PipelineFrustumCulling_None;
}

void RacerGame::loop() {
  updatePlayer();
  updateWeapon();

  // Preparar cámara
  CameraInfo3D cameraInfo(&playerPos, &cameraLookAt);

  engine->renderer.beginFrame(cameraInfo);

  // 1. PISO PLANO DE 10x10 LOSAS PINTADAS (SIN PAREDES)
  const int gridSize = 10;
  const float tileSize = 2.0f;
  const float halfGrid = (gridSize * tileSize) * 0.5f;

  for (int x = 0; x < gridSize; x++) {
    for (int z = 0; z < gridSize; z++) {
      float posX = -halfGrid + (x * tileSize) + (tileSize * 0.5f);
      float posZ = -halfGrid + (z * tileSize) + (tileSize * 0.5f);

      Color tileColor = ((x + z) % 2 == 0)
                            ? Color(140.0f, 145.0f, 155.0f)
                            : Color(65.0f, 70.0f, 80.0f);

      // Borde rojo sutil en las losas del abismo
      if (x == 0 || x == gridSize - 1 || z == 0 || z == gridSize - 1) {
        tileColor = ((x + z) % 2 == 0)
                        ? Color(160.0f, 90.0f, 90.0f)
                        : Color(110.0f, 55.0f, 55.0f);
      }

      engine->renderer.renderer3D.utility.drawBox(
          Vec4(posX, -0.1f, posZ),
          Vec4(tileSize, 0.2f, tileSize),
          tileColor);
    }
  }

  // 2. DIBUJAR EL AK-47 EN PRIMERA PERSONA
  if (akMesh != nullptr) {
    engine->renderer.renderer3D.usePipeline(stapip);
    stapip.render(akMesh, akOptions);
  }

  engine->renderer.endFrame();
}

void RacerGame::updatePlayer() {
  const auto& leftJoy = engine->pad.getLeftJoyPad();
  const auto& rightJoy = engine->pad.getRightJoyPad();

  // Rotación de cámara con Joystick Derecho
  const float lookSpeed = 0.045f;
  if (std::abs(rightJoy.h - 128) > 20) {
    yaw += ((rightJoy.h - 128) / 128.0f) * lookSpeed;
  }
  if (std::abs(rightJoy.v - 128) > 20) {
    pitch -= ((rightJoy.v - 128) / 128.0f) * lookSpeed;
  }

  if (pitch > 1.3f) pitch = 1.3f;
  if (pitch < -1.3f) pitch = -1.3f;

  float forwardX = std::sin(yaw);
  float forwardZ = -std::cos(yaw);
  float rightX = std::cos(yaw);
  float rightZ = std::sin(yaw);

  // Movimiento con Joystick Izquierdo
  const float moveSpeed = 0.14f;
  bool isMoving = false;

  if (std::abs(leftJoy.v - 128) > 20) {
    float moveForward = -((leftJoy.v - 128) / 128.0f) * moveSpeed;
    playerPos.x += forwardX * moveForward;
    playerPos.z += forwardZ * moveForward;
    isMoving = true;
  }

  if (std::abs(leftJoy.h - 128) > 20) {
    float moveStrafe = ((leftJoy.h - 128) / 128.0f) * moveSpeed;
    playerPos.x += rightX * moveStrafe;
    playerPos.z += rightZ * moveStrafe;
    isMoving = true;
  }

  // BARRERA FÍSICA INVISIBLE EN LOS BORDES DEL PISO 10x10
  const float maxLimit = 9.6f;
  if (playerPos.x > maxLimit) playerPos.x = maxLimit;
  if (playerPos.x < -maxLimit) playerPos.x = -maxLimit;
  if (playerPos.z > maxLimit) playerPos.z = maxLimit;
  if (playerPos.z < -maxLimit) playerPos.z = -maxLimit;

  // Balanceo suave al caminar
  if (isMoving) {
    walkBob += 0.18f;
  } else {
    walkBob = 0.0f;
  }
  playerPos.y = 1.8f + std::sin(walkBob) * 0.04f;

  cameraLookAt.x = playerPos.x + std::sin(yaw) * std::cos(pitch);
  cameraLookAt.y = playerPos.y + std::sin(pitch);
  cameraLookAt.z = playerPos.z - std::cos(yaw) * std::cos(pitch);
}

void RacerGame::updateWeapon() {
  if (akMesh == nullptr) return;

  float forwardX = std::sin(yaw);
  float forwardZ = -std::cos(yaw);
  float rightX = std::cos(yaw);
  float rightZ = std::sin(yaw);

  float offsetRight = 0.35f + std::cos(walkBob * 0.5f) * 0.015f;
  float offsetDown = -0.32f + std::abs(std::sin(walkBob * 0.5f)) * 0.015f;
  float offsetForward = 0.65f;

  akMesh->translation.identity();
  akMesh->translation.translate(Vec4(
      playerPos.x + (rightX * offsetRight) + (forwardX * offsetForward),
      playerPos.y + offsetDown,
      playerPos.z + (rightZ * offsetRight) + (forwardZ * offsetForward)));

  akMesh->rotation.identity();
  akMesh->rotation.rotateY(-yaw);
}

}  // namespace Racer

