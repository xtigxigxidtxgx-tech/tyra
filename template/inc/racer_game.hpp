#pragma once

#include <tyra>
#include <vector>

namespace Racer {

struct FpsBlock {
  Tyra::Vec4 atlasOffset;
  Tyra::Color color;
  Tyra::M4x4 model;
  Tyra::McpipBlock renderData;
};

struct KnifePart {
  float lx, ly, lz;
  float sx, sy, sz;
  Tyra::Color color;
};

class RacerGame : public Tyra::Game {
 public:
  explicit RacerGame(Tyra::Engine* engine);
  ~RacerGame();

  void init();
  void loop();

 private:
  void loadTexture();
  void buildFloor();
  void buildKnife();
  void updatePlayer();
  void updateKnife();
  void updateCamera();

  void setBlockMatrix(FpsBlock& b, const Tyra::Vec4& axisX,
                      const Tyra::Vec4& axisY, const Tyra::Vec4& axisZ,
                      const Tyra::Vec4& pos, float sx, float sy, float sz);
  void addWorldBox(std::vector<FpsBlock>& list, float x, float y, float z,
                   float sx, float sy, float sz, const Tyra::Color& color);
  void addKnifePart(float lx, float ly, float lz, float sx, float sy, float sz,
                    const Tyra::Color& color);
  float normalizeStick(unsigned char raw, float deadzone);

  Tyra::Engine* engine;
  Tyra::Texture* textureAtlas;
  Tyra::MinecraftPipeline mcpip;

  // Escena y punteros pre-alocados (cero heap allocations por frame)
  std::vector<FpsBlock> floorBlocks;
  std::vector<FpsBlock> knifeBlocks;
  std::vector<KnifePart> knifeParts;
  std::vector<Tyra::McpipBlock*> floorPtrs;
  std::vector<Tyra::McpipBlock*> knifePtrs;

  // Cámara
  Tyra::Vec4 cameraPosition;
  Tyra::Vec4 cameraLookAt;
  float yaw;
  float pitch;

  // Jugador y física Bunny Hop
  float posX, feetY, posZ;
  float velX, velY, velZ;
  float eyeHeight;
  bool onGround;

  // Animación y sway del cuchillo
  float bobTimer;
  float bobAmount;
  float swayX, swayY;
  float slashTimer;
  float stabTimer;
  float inspectTimer;
};

}  // namespace Racer
