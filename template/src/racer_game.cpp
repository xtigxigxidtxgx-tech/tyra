#include "racer_game.hpp"
#include <cmath>

namespace Racer {

using namespace Tyra;

static inline float clampF(float v, float lo, float hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

static inline Vec4 cross3(const Vec4& a, const Vec4& b) {
  return Vec4(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
              a.x * b.y - a.y * b.x, 1.0F);
}

static inline Vec4 normalize3(const Vec4& v) {
  const float len = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
  if (len < 0.0001F) return Vec4(0.0F, 0.0F, 0.0F, 1.0F);
  return Vec4(v.x / len, v.y / len, v.z / len, 1.0F);
}

static inline Vec4 add3(const Vec4& a, const Vec4& b) {
  return Vec4(a.x + b.x, a.y + b.y, a.z + b.z, 1.0F);
}

static inline Vec4 scale3(const Vec4& v, float s) {
  return Vec4(v.x * s, v.y * s, v.z * s, 1.0F);
}

RacerGame::RacerGame(Engine* t_engine) : engine(t_engine) {
  textureAtlas = nullptr;
  yaw = 0.0F;
  pitch = -0.06F;
  posX = 0.0F;
  feetY = 0.0F;
  posZ = 6.5F;
  velX = velY = velZ = 0.0F;
  eyeHeight = 1.65F;
  onGround = true;
  bobTimer = bobAmount = 0.0F;
  swayX = swayY = 0.0F;
  slashTimer = stabTimer = inspectTimer = 0.0F;
}

RacerGame::~RacerGame() {
  if (textureAtlas != nullptr) {
    engine->renderer.getTextureRepository().free(textureAtlas);
  }
}

void RacerGame::init() {
  loadTexture();
  engine->renderer.setClearScreenColor(Color(24.0F, 30.0F, 40.0F));
  mcpip.setRenderer(&engine->renderer.core);

  buildFloor();
  buildKnife();
  updateCamera();
  updateKnife();
}

void RacerGame::loop() {
  updatePlayer();
  updateCamera();
  updateKnife();

  engine->renderer.beginFrame(CameraInfo3D(&cameraPosition, &cameraLookAt));
  engine->renderer.renderer3D.usePipeline(mcpip);
  mcpip.render(floorPtrs, textureAtlas);
  mcpip.render(knifePtrs, textureAtlas);
  engine->renderer.endFrame();
}

void RacerGame::loadTexture() {
  auto& repo = engine->renderer.getTextureRepository();
  textureAtlas = repo.add(FileUtils::fromCwd("atlas.png"));
}

float RacerGame::normalizeStick(unsigned char raw, float deadzone) {
  const float norm = (static_cast<float>(raw) - 127.5F) / 127.5F;
  if (fabsf(norm) < deadzone) return 0.0F;
  const float sign = norm > 0.0F ? 1.0F : -1.0F;
  return sign * ((fabsf(norm) - deadzone) / (1.0F - deadzone));
}

void RacerGame::setBlockMatrix(FpsBlock& b, const Vec4& axisX,
                               const Vec4& axisY, const Vec4& axisZ,
                               const Vec4& pos, float sx, float sy, float sz) {
  // Matriz columna-mayor (base X, Y, Z escalada + traslación)
  b.model.data[0] = axisX.x * sx;
  b.model.data[1] = axisX.y * sx;
  b.model.data[2] = axisX.z * sx;
  b.model.data[3] = 0.0F;

  b.model.data[4] = axisY.x * sy;
  b.model.data[5] = axisY.y * sy;
  b.model.data[6] = axisY.z * sy;
  b.model.data[7] = 0.0F;

  b.model.data[8] = axisZ.x * sz;
  b.model.data[9] = axisZ.y * sz;
  b.model.data[10] = axisZ.z * sz;
  b.model.data[11] = 0.0F;

  b.model.data[12] = pos.x;
  b.model.data[13] = pos.y;
  b.model.data[14] = pos.z;
  b.model.data[15] = 1.0F;
}

void RacerGame::addWorldBox(std::vector<FpsBlock>& list, float x, float y,
                            float z, float sx, float sy, float sz,
                            const Color& color) {
  FpsBlock b;
  // Usa la primera celda blanca/clara de atlas.png (si usás white.png también sirve)
  b.atlasOffset = Vec4(0.0F, 0.0F, 0.0F, 0.0F);
  b.color = color;
  setBlockMatrix(b, Vec4(1.0F, 0.0F, 0.0F), Vec4(0.0F, 1.0F, 0.0F),
                 Vec4(0.0F, 0.0F, 1.0F), Vec4(x, y, z), sx, sy, sz);
  list.push_back(b);
}

void RacerGame::buildFloor() {
  floorBlocks.reserve(104);

  const int grid = 10;
  const float tileSize = 2.0F;
  const float tileThick = 0.25F;
  const float startX = -((grid - 1) * tileSize) * 0.5F;
  const float startZ = -((grid - 1) * tileSize) * 0.5F;

  // Escala de color PS2 GS: 0..128
  const Color tileLight(116.0F, 118.0F, 114.0F, 128.0F);
  const Color tileDark(28.0F, 32.0F, 38.0F, 128.0F);
  const Color borderSteel(54.0F, 60.0F, 70.0F, 128.0F);

  for (int gz = 0; gz < grid; ++gz) {
    for (int gx = 0; gx < grid; ++gx) {
      const bool isLight = ((gx + gz) % 2) == 0;
      const float wx = startX + gx * tileSize;
      const float wz = startZ + gz * tileSize;
      addWorldBox(floorBlocks, wx, -tileThick * 0.5F, wz, tileSize, tileThick,
                  tileSize, isLight ? tileLight : tileDark);
    }
  }

  // Marco perimetral metálico fino para resaltar la pista 10x10
  const float halfSpan = (grid * tileSize) * 0.5F;
  addWorldBox(floorBlocks, 0.0F, -0.09F, -halfSpan - 0.15F,
              grid * tileSize + 0.6F, 0.22F, 0.30F, borderSteel);
  addWorldBox(floorBlocks, 0.0F, -0.09F, halfSpan + 0.15F,
              grid * tileSize + 0.6F, 0.22F, 0.30F, borderSteel);
  addWorldBox(floorBlocks, -halfSpan - 0.15F, -0.09F, 0.0F, 0.30F, 0.22F,
              grid * tileSize, borderSteel);
  addWorldBox(floorBlocks, halfSpan + 0.15F, -0.09F, 0.0F, 0.30F, 0.22F,
              grid * tileSize, borderSteel);

  floorPtrs.reserve(floorBlocks.size());
  for (size_t i = 0; i < floorBlocks.size(); ++i) {
    floorBlocks[i].renderData.color = &floorBlocks[i].color;
    floorBlocks[i].renderData.model = &floorBlocks[i].model;
    floorBlocks[i].renderData.textureOffset = &floorBlocks[i].atlasOffset;
    floorPtrs.push_back(&floorBlocks[i].renderData);
  }
}

void RacerGame::addKnifePart(float lx, float ly, float lz, float sx, float sy,
                             float sz, const Color& color) {
  KnifePart p;
  p.lx = lx;
  p.ly = ly;
  p.lz = lz;
  p.sx = sx;
  p.sy = sy;
  p.sz = sz;
  p.color = color;
  knifeParts.push_back(p);

  FpsBlock b;
  b.atlasOffset = Vec4(0.0F, 0.0F, 0.0F, 0.0F);
  b.color = color;
  b.model.identity();
  knifeBlocks.push_back(b);
}

void RacerGame::buildKnife() {
  knifeParts.reserve(46);
  knifeBlocks.reserve(46);

  // Paleta Stiletto (escala GS 0..128)
  const Color cBrightEdge(126.0F, 128.0F, 128.0F, 128.0F);
  const Color cChrome(108.0F, 112.0F, 120.0F, 128.0F);
  const Color cBladeMid(88.0F, 94.0F, 106.0F, 128.0F);
  const Color cSteel(74.0F, 78.0F, 88.0F, 128.0F);
  const Color cDarkSteel(48.0F, 52.0F, 60.0F, 128.0F);
  const Color cGripBlack(20.0F, 22.0F, 26.0F, 128.0F);
  const Color cGripAccent(66.0F, 18.0F, 18.0F, 128.0F);
  const Color cBrass(110.0F, 92.0F, 48.0F, 128.0F);

  // --- 1. POMO (4 bloques) ---
  addKnifePart(0.000F, 0.000F, -0.240F, 0.032F, 0.044F, 0.020F, cChrome);
  addKnifePart(0.000F, 0.000F, -0.222F, 0.040F, 0.056F, 0.022F, cSteel);
  addKnifePart(0.000F, 0.028F, -0.214F, 0.036F, 0.016F, 0.028F, cDarkSteel);
  addKnifePart(0.000F, 0.000F, -0.252F, 0.016F, 0.016F, 0.010F, cBrightEdge);

  // --- 2. EMPUÑADURA STILETTO (11 bloques) ---
  addKnifePart(0.000F, 0.000F, -0.095F, 0.034F, 0.052F, 0.210F, cGripBlack);
  addKnifePart(-0.016F, 0.000F, -0.095F, 0.010F, 0.038F, 0.185F, cGripAccent);
  addKnifePart(0.016F, 0.000F, -0.095F, 0.010F, 0.038F, 0.185F, cGripAccent);
  addKnifePart(0.000F, 0.026F, -0.095F, 0.024F, 0.012F, 0.198F, cGripBlack);
  addKnifePart(0.000F, -0.026F, -0.095F, 0.026F, 0.012F, 0.195F, cGripBlack);
  addKnifePart(0.021F, 0.000F, -0.155F, 0.008F, 0.012F, 0.012F, cChrome);
  addKnifePart(0.021F, 0.000F, -0.095F, 0.008F, 0.012F, 0.012F, cChrome);
  addKnifePart(0.021F, 0.000F, -0.035F, 0.008F, 0.012F, 0.012F, cChrome);
  addKnifePart(-0.021F, 0.000F, -0.155F, 0.008F, 0.012F, 0.012F, cChrome);
  addKnifePart(0.022F, 0.010F, -0.005F, 0.012F, 0.018F, 0.024F, cBrass);
  addKnifePart(0.000F, 0.000F, 0.005F, 0.042F, 0.060F, 0.026F, cSteel);

  // --- 3. GUARDA CRUZADA CURVA (7 bloques) ---
  addKnifePart(0.000F, 0.000F, 0.030F, 0.046F, 0.092F, 0.024F, cChrome);
  addKnifePart(0.000F, 0.056F, 0.032F, 0.034F, 0.032F, 0.020F, cSteel);
  addKnifePart(0.000F, 0.080F, 0.042F, 0.026F, 0.024F, 0.020F, cChrome);
  addKnifePart(0.000F, 0.094F, 0.050F, 0.022F, 0.018F, 0.018F, cBrightEdge);
  addKnifePart(0.000F, -0.056F, 0.032F, 0.034F, 0.032F, 0.020F, cSteel);
  addKnifePart(0.000F, -0.080F, 0.042F, 0.026F, 0.024F, 0.020F, cChrome);
  addKnifePart(0.000F, -0.094F, 0.050F, 0.022F, 0.018F, 0.018F, cBrightEdge);

  // --- 4. RICASSO + HOJA PRINCIPAL + CANALETA + FILO (13 bloques) ---
  addKnifePart(0.000F, 0.000F, 0.062F, 0.020F, 0.050F, 0.042F, cDarkSteel);
  addKnifePart(0.000F, 0.020F, 0.145F, 0.015F, 0.014F, 0.135F, cDarkSteel);
  addKnifePart(0.000F, 0.019F, 0.275F, 0.014F, 0.013F, 0.135F, cDarkSteel);
  addKnifePart(0.000F, 0.004F, 0.145F, 0.012F, 0.024F, 0.135F, cBladeMid);
  addKnifePart(0.000F, 0.003F, 0.275F, 0.011F, 0.022F, 0.135F, cBladeMid);
  addKnifePart(0.007F, 0.006F, 0.195F, 0.004F, 0.010F, 0.180F, cDarkSteel);
  addKnifePart(-0.007F, 0.006F, 0.195F, 0.004F, 0.010F, 0.180F, cDarkSteel);
  addKnifePart(0.000F, -0.015F, 0.145F, 0.006F, 0.016F, 0.135F, cBrightEdge);
  addKnifePart(0.000F, -0.014F, 0.275F, 0.005F, 0.015F, 0.135F, cBrightEdge);
  addKnifePart(0.000F, 0.025F, 0.165F, 0.006F, 0.006F, 0.095F, cChrome);
  addKnifePart(0.000F, 0.024F, 0.275F, 0.005F, 0.006F, 0.130F, cBrightEdge);
  addKnifePart(0.008F, -0.003F, 0.210F, 0.003F, 0.008F, 0.200F, cBrightEdge);
  addKnifePart(-0.008F, -0.003F, 0.210F, 0.003F, 0.008F, 0.200F, cBrightEdge);

  // --- 5. PUNTA STILETTO ESCALONADA FINA (11 bloques) ---
  addKnifePart(0.000F, 0.003F, 0.360F, 0.010F, 0.038F, 0.038F, cBladeMid);
  addKnifePart(0.000F, -0.015F, 0.360F, 0.005F, 0.010F, 0.038F, cBrightEdge);
  addKnifePart(0.000F, 0.003F, 0.396F, 0.009F, 0.032F, 0.036F, cBladeMid);
  addKnifePart(0.000F, -0.011F, 0.396F, 0.004F, 0.009F, 0.036F, cBrightEdge);
  addKnifePart(0.000F, 0.004F, 0.430F, 0.008F, 0.026F, 0.034F, cChrome);
  addKnifePart(0.000F, 0.015F, 0.430F, 0.007F, 0.007F, 0.034F, cDarkSteel);
  addKnifePart(0.000F, 0.004F, 0.462F, 0.007F, 0.020F, 0.032F, cChrome);
  addKnifePart(0.000F, 0.004F, 0.492F, 0.006F, 0.015F, 0.030F, cBrightEdge);
  addKnifePart(0.000F, 0.004F, 0.518F, 0.005F, 0.010F, 0.026F, cBrightEdge);
  addKnifePart(0.000F, 0.004F, 0.540F, 0.004F, 0.007F, 0.022F, cBrightEdge);
  addKnifePart(0.000F, 0.004F, 0.558F, 0.003F, 0.004F, 0.018F, cBrightEdge);

  knifePtrs.reserve(knifeBlocks.size());
  for (size_t i = 0; i < knifeBlocks.size(); ++i) {
    knifeBlocks[i].renderData.color = &knifeBlocks[i].color;
    knifeBlocks[i].renderData.model = &knifeBlocks[i].model;
    knifeBlocks[i].renderData.textureOffset = &knifeBlocks[i].atlasOffset;
    knifePtrs.push_back(&knifeBlocks[i].renderData);
  }
}

void RacerGame::updatePlayer() {
  const auto& leftJoy = engine->pad.getLeftJoyPad();
  const auto& rightJoy = engine->pad.getRightJoyPad();
  const auto& pressed = engine->pad.getPressed();
  const auto& clicked = engine->pad.getClicked();

  const float moveX = normalizeStick(leftJoy.h, 0.16F);
  const float moveY = -normalizeStick(leftJoy.v, 0.16F);
  const float lookX = normalizeStick(rightJoy.h, 0.16F);
  const float lookY = normalizeStick(rightJoy.v, 0.16F);

  // Giro cámara (sensibilidad pensada para PS2 60Hz)
  const float lookSpeed = 0.055F;
  yaw += lookX * lookSpeed;
  pitch = clampF(pitch - lookY * lookSpeed, -1.25F, 1.25F);

  // Inercia (sway) del cuchillo al girar
  swayX += (-lookX * 0.045F - swayX) * 0.18F;
  swayY += (lookY * 0.032F - swayY) * 0.18F;

  // Acciones del cuchillo
  if (clicked.R1 && slashTimer <= 0.0F && stabTimer <= 0.0F) {
    slashTimer = 1.0F;
    inspectTimer = 0.0F;
  }
  if ((clicked.R2 || clicked.Circle) && slashTimer <= 0.0F &&
      stabTimer <= 0.0F) {
    stabTimer = 1.0F;
    inspectTimer = 0.0F;
  }
  if (clicked.Square && slashTimer <= 0.0F && stabTimer <= 0.0F) {
    inspectTimer = 1.0F;
  }

  // Dirección deseada en el plano XZ
  const float fwdX = sinf(yaw);
  const float fwdZ = -cosf(yaw);
  const float rgtX = cosf(yaw);
  const float rgtZ = sinf(yaw);

  float wishX = fwdX * moveY + rgtX * moveX;
  float wishZ = fwdZ * moveY + rgtZ * moveX;
  const float wishLen = sqrtf(wishX * wishX + wishZ * wishZ);
  if (wishLen > 1.0F) {
    wishX /= wishLen;
    wishZ /= wishLen;
  }

  // Física estilo Half-Life / Bunny Hop
  if (onGround) {
    const float speed = sqrtf(velX * velX + velZ * velZ);
    if (speed > 0.0001F) {
      const float friction = 0.15F;
      const float drop = speed * friction;
      const float newSpeed = speed - drop > 0.0F ? speed - drop : 0.0F;
      velX *= newSpeed / speed;
      velZ *= newSpeed / speed;
    }

    const float maxGroundSpeed = 0.175F;
    const float current = velX * wishX + velZ * wishZ;
    const float add = maxGroundSpeed - current;
    if (add > 0.0F) {
      float accel = 0.045F;
      if (accel > add) accel = add;
      velX += wishX * accel;
      velZ += wishZ * accel;
    }

    // Auto-bhop manteniendo X (Cross)
    if (pressed.Cross) {
      velY = 0.215F;
      onGround = false;
    }
  } else {
    // Air-strafe clásico de Source/GoldSrc
    const float airWishCap = 0.080F;
    const float current = velX * wishX + velZ * wishZ;
    const float add = airWishCap - current;
    if (add > 0.0F) {
      float airAccel = 0.024F;
      if (airAccel > add) airAccel = add;
      velX += wishX * airAccel;
      velZ += wishZ * airAccel;
    }
  }

  // Tope sano de velocidad horizontal para bhop
  const float hSpeed = sqrtf(velX * velX + velZ * velZ);
  const float maxBhopSpeed = 0.40F;
  if (hSpeed > maxBhopSpeed) {
    velX *= maxBhopSpeed / hSpeed;
    velZ *= maxBhopSpeed / hSpeed;
  }

  // Gravedad e integración
  velY -= 0.0115F;
  posX += velX;
  feetY += velY;
  posZ += velZ;

  // Colisión contra el piso 10x10 (-10.3..10.3)
  const bool overFloor = (posX >= -10.3F && posX <= 10.3F && posZ >= -10.3F &&
                          posZ <= 10.3F);
  if (overFloor && feetY <= 0.0F && velY <= 0.0F && feetY > -1.2F) {
    feetY = 0.0F;
    velY = 0.0F;
    onGround = true;
  } else if (!overFloor && feetY <= 0.0F) {
    onGround = false;
  }

  // Respawn si caés del mapa
  if (feetY < -14.0F) {
    posX = 0.0F;
    feetY = 0.0F;
    posZ = 6.5F;
    velX = velY = velZ = 0.0F;
    yaw = 0.0F;
    pitch = -0.06F;
    onGround = true;
  }

  // View-bob suave según velocidad
  if (onGround && hSpeed > 0.012F) {
    bobTimer += 0.14F + hSpeed * 0.42F;
    bobAmount += (clampF(hSpeed / 0.18F, 0.0F, 1.35F) - bobAmount) * 0.18F;
  } else {
    bobAmount *= 0.88F;
  }

  if (slashTimer > 0.0F) slashTimer = clampF(slashTimer - 0.065F, 0.0F, 1.0F);
  if (stabTimer > 0.0F) stabTimer = clampF(stabTimer - 0.050F, 0.0F, 1.0F);
  if (inspectTimer > 0.0F)
    inspectTimer = clampF(inspectTimer - 0.018F, 0.0F, 1.0F);
}

void RacerGame::updateCamera() {
  const float bobY = sinf(bobTimer * 2.0F) * 0.045F * bobAmount;
  cameraPosition = Vec4(posX, feetY + eyeHeight + bobY, posZ, 1.0F);

  const float cosP = cosf(pitch);
  const float dirX = sinf(yaw) * cosP;
  const float dirY = sinf(pitch);
  const float dirZ = -cosf(yaw) * cosP;

  cameraLookAt = Vec4(cameraPosition.x + dirX * 10.0F,
                      cameraPosition.y + dirY * 10.0F,
                      cameraPosition.z + dirZ * 10.0F, 1.0F);
}

void RacerGame::updateKnife() {
  const float cosP = cosf(pitch);
  const Vec4 camFwd =
      normalize3(Vec4(sinf(yaw) * cosP, sinf(pitch), -cosf(yaw) * cosP, 1.0F));
  const Vec4 camRight = normalize3(Vec4(cosf(yaw), 0.0F, sinf(yaw), 1.0F));
  const Vec4 camUp = normalize3(cross3(camRight, camFwd));

  // Offsets base: cuchillo stiletto sostenido de lado abajo a la derecha
  float offRight = 0.42F + swayX + cosf(bobTimer) * 0.024F * bobAmount;
  float offUp = -0.26F + swayY + fabsf(sinf(bobTimer)) * 0.020F * bobAmount;
  float offFwd = 0.88F + clampF(velY * 0.25F, -0.04F, 0.04F);

  // Orientación "de lado" (perfil visible hacia el centro de la pantalla)
  float kYaw = -0.48F;
  float kPitch = 0.14F;
  float kRoll = -0.92F;

  // Animación Tajo (R1)
  if (slashTimer > 0.0F) {
    const float t = 1.0F - slashTimer;
    const float swing = sinf(t * 3.1415926F);
    offRight -= swing * 0.36F;
    offUp += sinf(t * 3.1415926F * 2.0F) * 0.06F;
    offFwd += swing * 0.12F;
    kYaw -= swing * 0.95F;
    kRoll -= swing * 0.65F;
    kPitch -= swing * 0.28F;
  }

  // Animación Estocada (R2 / Círculo)
  if (stabTimer > 0.0F) {
    const float t = 1.0F - stabTimer;
    const float thrust = sinf(t * 3.1415926F);
    offRight -= thrust * 0.12F;
    offUp += thrust * 0.07F;
    offFwd += thrust * 0.32F;
    kYaw += thrust * 0.36F;
    kRoll += thrust * 0.45F;
    kPitch -= thrust * 0.10F;
  }

  // Animación Inspección / giro stiletto (Cuadrado)
  if (inspectTimer > 0.0F) {
    const float t = 1.0F - inspectTimer;
    const float wave = sinf(t * 3.1415926F);
    offRight -= wave * 0.14F;
    offUp += wave * 0.08F;
    kRoll += t * 6.2831853F;
    kYaw -= wave * 0.50F;
  }

  // Construimos base 3D local del cuchillo en espacio de cámara:
  // Rotación Yaw (Y), Pitch (X), Roll (Z)
  const float cy = cosf(kYaw), sy = sinf(kYaw);
  const float cp = cosf(kPitch), sp = sinf(kPitch);
  const float cr = cosf(kRoll), sr = sinf(kRoll);

  // Ejes en coords de cámara (x=right, y=up, z=fwd)
  const float lx0 = cy * cr + sy * sp * sr;
  const float ly0 = cp * sr;
  const float lz0 = -sy * cr + cy * sp * sr;

  const float lx1 = -cy * sr + sy * sp * cr;
  const float ly1 = cp * cr;
  const float lz1 = sy * sr + cy * sp * cr;

  const float lx2 = sy * cp;
  const float ly2 = -sp;
  const float lz2 = cy * cp;

  const Vec4 axisX =
      add3(add3(scale3(camRight, lx0), scale3(camUp, ly0)), scale3(camFwd, lz0));
  const Vec4 axisY =
      add3(add3(scale3(camRight, lx1), scale3(camUp, ly1)), scale3(camFwd, lz1));
  const Vec4 axisZ =
      add3(add3(scale3(camRight, lx2), scale3(camUp, ly2)), scale3(camFwd, lz2));

  const Vec4 knifeOrigin =
      add3(add3(add3(cameraPosition, scale3(camRight, offRight)),
                scale3(camUp, offUp)),
           scale3(camFwd, offFwd));

  const float knifeScale = 1.0F;
  for (size_t i = 0; i < knifeParts.size(); ++i) {
    const KnifePart& p = knifeParts[i];
    const Vec4 worldPos = add3(
        add3(add3(knifeOrigin, scale3(axisX, p.lx * knifeScale)),
             scale3(axisY, p.ly * knifeScale)),
        scale3(axisZ, p.lz * knifeScale));
    setBlockMatrix(knifeBlocks[i], axisX, axisY, axisZ, worldPos,
                   p.sx * knifeScale, p.sy * knifeScale, p.sz * knifeScale);
  }
}

}  // namespace Racer
