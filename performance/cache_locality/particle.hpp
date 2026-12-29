#pragma once
struct Particle {
  float x, y, z, vx, vy, vz, mass;
  int id;
};
static_assert(sizeof(Particle) == 32);
