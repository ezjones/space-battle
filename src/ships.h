// Procedural spacecraft. Metres, +Z forward, +Y up, origin at the centre of mass.
#pragma once
#include "mesh.h"

struct Nozzle { vec3 pos; float radius; };  // exhaust points backwards (-Z)
struct Model { Mesh mesh; std::vector<Nozzle> nozzles; std::vector<vec3> guns; };

Model buildHero(bool open = false);  // 15 m strike fighter, also flown by the wingmen; open = without the canopy, for shots from inside
constexpr vec3 EYE{0, 1.98f, 1.6f};  // the pilot's head, in the hero's own space
Mesh buildCanopyGlass();     // its panes, seen by camera rays only
Mesh buildCockpit();         // seat, dash, canopy frame and the pilot's body, in the hero's own space
Mesh buildHelmet();          // centred on the head
Model buildEnemyFighter();   // 13 m interceptor
Model buildFriendlyCruiser();  // 460 m
Model buildEnemyCruiser(int half);  // 520 m; half 0 = front, 1 = rear, so it can break in two
Mesh dressHull(const Mesh& hull, vec3 lo, vec3 hi, float cell, uint32_t seed);  // plating and machinery laid over a bare hull, for shots that stand on it
Mesh buildBattery(int part);   // a heavy twin gun for close-ups: 0 platform, 1 house (turns about Y), 2 one barrel (from its trunnion, along +Z), 3 the tower under it
Mesh buildTurret();          // 9 m, aims along +Z, sits on -Y
Mesh buildTorpedo();
std::vector<Mesh> buildDebris();     // unit-size torn chunks
std::vector<Mesh> buildHullTiles();  // TILE x TILE metres of machinery on the XZ plane, growing along +Y
constexpr float TILE = 80.f;
constexpr int SMOOTH_TILES = 4;      // the first few tiles are mostly plain plating
Mesh buildBeam();            // unit gantry segment along X
struct ShellSize { float z, out, top, bot; };
constexpr float SHELL_IN = 153;      // the shells start just behind the trench walls
constexpr ShellSize SHELL_SIZES[] = {{-3050, 157, 6, 6}, {-2400, 360, 190, 170}, {-1200, 740, 400, 370}, {0, 1010, 540, 460}, {700, 1080, 560, 470}, {1300, 880, 430, 380}, {1680, 420, 180, 170}};
Mesh buildMotherShell();
// The mothership breaks along ragged planes. Every part of it belongs to one of ten pieces: four per side, two for the spine.
constexpr float SHELL_CUTS[] = {-1725, -450, 650}; constexpr float SPINE_CUT = 1120; constexpr int PIECES = 10;
float cutJag(vec3 p);                                  // how far the break wanders from its plane
Mesh cutMesh(const Mesh& m, float z0, float z1);       // the triangles between two breaks
Mesh buildWound(float z, float dir, uint32_t seed);    // torn decks and girders that close off a shell piece
Mesh buildMotherSpine();
Mesh buildReactor();         // radius 70 core and its cage, facing -Z
Mesh buildFloodlight();      // 6 m wide, shining along +Y
Mesh buildBolt();            // unit capsule along Z
