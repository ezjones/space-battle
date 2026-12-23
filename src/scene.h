// The whole battle. Everything that moves is a pure function of time, so any frame can be rendered alone.
#pragma once
#include <string>
#include <vector>
#include "ships.h"

// GPU records (scalar layout, mirrored in shaders/pathtrace.comp). Positions are relative to Scene::origin.
struct GpuInst { uint32_t vtx = 0, idx = 0, tri = 0, seed = 0; vec3 color{1}; float p0 = 0; uint32_t team = 0; float scale = 1, p2 = 0, p3 = 0; };
static_assert(sizeof(GpuInst) == 48);
struct GpuLight { vec4 a, b, c, d; };   // position,influence  colour,source radius  half segment,-  velocity,-
struct GpuVol { vec4 a, b, c, d, e; };  // centre,half size  velocity,frame  local X axis,variant  heat,density,seed,-  strongest fire nearby: position,strength (0: none)
struct GpuPlume { vec4 a, b, c, d; };   // nozzle,radius  direction*length,co-moving flag  colour,seed  velocity,-
struct GpuGlobals { vec4 sunDir, sunColor, planet, planetAxis; uint32_t bigLights, vols, plumes; float pixel; vec4 planetSun, lens, nova, novaB, ringN; };  // pixel: footprint per metre of distance

constexpr float CELL = 40.f;  // light grid: GRID^3 cells centred on the hero
constexpr int GRID = 64;
constexpr float FINAL = 35.92f, PASS = 35.44f, RING_PASS = 38.62f;  // the reactor goes; just before it the hero flies out past the lens; the shock ring reaches the camera
constexpr float FAR_DIST = 60000.f;

struct Camera { vec3 pos, fwd, right, up; float tanHalf; };

struct Track {  // baked flight path, sampled with cubic interpolation
    float t0 = 0, hz = 120; std::vector<vec3> p, f, u;
    vec3 pos(float t) const; Xform at(float t) const; vec3 vel(float t) const { return (pos(t + .01f) - pos(t - .01f)) * 50.f; }
    void orient(float weight, bool level);  // derives heading and banking from the motion
};
struct Actor { uint32_t model; GpuInst gi; Track track; float born = -1e9f, death = 1e9f; int team = 0; bool lead = false; float scale = 1; uint8_t mask = 1; bool beacon = false, doomed = false; };  // beacon: carries bright running lights; doomed: explodes if there is a clear spot for it
struct Bolt { float t0, life; vec3 p, v; float len, r; vec3 color; bool lead; int only = -1; };  // only: staged for that cutaway, absent from every other view
struct Blast { float t0, life, R; vec3 p, v; int variant; float spin, heat, density; int sparks; uint32_t seed; };
struct Chunk { float t0, life; vec3 p, v, axis; float w, scale; uint32_t proto; GpuInst gi; };
struct Placed { uint32_t proto; Xform x; GpuInst gi; int piece = -1; float born = -1e9f, death = 1e9f; };
struct Piece { vec3 pivot, v, v2, axis; float w, w2, t0; };  // a part of the mothership and how it drifts off
struct Nova { vec3 c; float R = 0, op = 0, ring = 0, gain = 0; };  // the reactor going up: white ball, then a flat shock ring
struct Turret { vec3 p, up; float phase; };
struct Battery { int only, host; Xform x; float phase; GpuInst gi; };  // a big gun built for one cutaway; x: its platform, in the space of the ship that carries it (host < 0: the world)
inline float beaconLevel(uint32_t seed) { float u = float((seed * 2654435761u) >> 16 & 1023) / 1023; return .40f + .90f * u * u; }  // every swarm ship has its own brightness, so the swarm has depth
struct Spark { vec3 a, b, color; float size, cap = 3.4f; bool comet = false, lamp = false; };  // positions at shutter open and close
struct Dust { vec3 a, b; float bright; };
struct LightGrid { std::vector<uint32_t> offset, index; };
LightGrid buildGrid(const std::vector<GpuLight>& l);

struct Scene {
    float duration = 41.9f;
    std::vector<Mesh> protos;
    vec3 sunDir, sunColor, planetDir, planetSun; float planetDist;

    void build(float seconds);
    // Film time runs slower than script time through the big moments. Everything below takes script time.
    float filmLength() const { return float(warp_.size() - 1) / 240; }
    float script(float film) const; float pace(float film) const { return (script(film + .01f) - script(film - .01f)) * 50; }
    Camera camera(float t) const;             // the master, one unbroken take
    Camera camera(float t, int cut) const;    // a cutaway, or the master when cut < 0
    int cutAt(float film) const; int cutDuring(float t) const; bool inside(int cut) const; std::string cutLabel(int cut) const; void checkCuts() const;
    float aperture(int cut) const; float focus(float t, int cut) const; Xform head(float t) const;
    static constexpr float APERTURE = .030f;  // radius in metres
    float focus(float t) const;               // follows the hero a moment late
    Xform hero(float t) const { return actors_[0].track.at(t); }
    void sparks(float t, float shutter, std::vector<Spark>& out, int cut) const;
    float flash(float t) const;      // whole-frame light burst
    float fade(float t) const;
    Nova nova(float t) const;
    std::string shotLabel(float t) const;
    std::string check() const;

    // Visible set for one frame, relative to `origin` (the hero's position at t).
    vec3 origin; std::vector<GpuInst> insts; std::vector<uint32_t> protoOf; std::vector<uint8_t> masks;
    std::vector<GpuLight> bigLights, lights; std::vector<GpuVol> vols; std::vector<GpuPlume> plumes; GpuGlobals globals{};
    void gather(float t, int cut);
    void transforms(float t, float (*out)[12]) const;

private:
    std::vector<float> warp_; std::vector<Box3> shells_;
    enum Kind : uint8_t { K_ACTOR, K_BOLT, K_CHUNK, K_PLACED, K_TURRET, K_HEAD, K_BATTERY, K_GLINT };
    struct Ref { Kind kind; uint32_t i; }; std::vector<Ref> refs_;
    std::vector<Actor> actors_; std::vector<Bolt> bolts_; std::vector<Blast> blasts_; std::vector<Chunk> chunks_, wrecks_; std::vector<Placed> placed_; std::vector<Turret> turrets_; std::vector<Piece> pieces_; vec3 ringUp_{0, 1, 0};
    std::vector<Box3> solids_;       // mothership blocks and gantries, for clearance and shots
    struct Hull { int actor; float r, len; }; std::vector<Hull> hulls_;  // capital ships as capsules
    std::vector<Camera> cam_; Track rig_;  // rig_: the hero's path without banking
    struct ModelInfo { uint32_t proto; std::vector<Nozzle> nozzles; std::vector<vec3> guns; }; std::vector<ModelInfo> models_;
    uint32_t openProto_ = 0, helmetProto_ = 0, glassProto_ = 0; std::vector<float> jolt_; int cut_ = -1; vec3 lean(float t) const; float jolt(float t) const; uint32_t batteryProto_ = 0, dressProto_ = 0; vec3 sun(int cut) const; bool onCruiser(int cut) const; void launchLights(int cut); std::vector<Battery> batteries_; std::vector<int> lead_; Xform battery(const Battery& b, float t) const; Xform batteryPart(const Battery& b, int part, float t) const; float recoil(const Battery& b, int barrel, float t) const; void buildLaunch(); void buildBatteries(); void clearCuts(); public: int take(int n) const; void clearTake(int cut);
    uint32_t boltProto_ = 0, turretProto_ = 0, debrisProto_ = 0, torpedoModel_ = 0;
    std::vector<vec3> floods_;        // trench floodlights
    size_t flyby_ = 0;                // the burning wreck that shoots past the lens
    float now_ = 0;                   // the frame being gathered
    struct Hit { float t, amp; }; std::vector<Hit> kicks_;

    void buildModels(); void buildHeroPath(); void buildMothership(); void buildCapitals(); void buildEscorts(); void buildSkirmish(); void buildWaves(); void buildSwarm(); void buildFinale(); void buildWrecks(); void buildCamera(); void cullSwarm(); void clearLens(); void buildPace();
    Track relative(const std::vector<vec4>& keys, uint32_t seed, float wobble, float until) const;
    void shoot(const Actor& a, float t, vec3 target, float speed, float spread, Rng& r, float life = 1.4f);
    void destroy(Actor& a, float t, float R, Rng& r);
    void blast(float t, vec3 p, vec3 v, float R, float life, Rng& r, float heat = 1, float density = 1, int sparks = 90);
    void scatter(float t, vec3 p, vec3 v, int n, float size, float speed, vec3 color, int team, Rng& r);
    Xform drift(int piece, const Xform& x, float t) const; static int pieceOf(vec3 p);
    vec3 turretAim(const Turret& q, float t) const;
    float clearance(vec3 p, float t) const;
};
