// CPU-side triangle meshes and the modelling primitives used by the generators.
#pragma once
#include <functional>
#include <vector>
#include "math.h"

// Material ids. Keep in sync with shaders/materials.glsl.
enum Mat : uint32_t {
    M_HERO,      // white and orange fighter paint, worn
    M_HULL,      // panelled hull plating, tinted by the instance colour
    M_DARK,      // gunmetal machinery
    M_GLASS,     // canopy
    M_ENGINE,    // glowing nozzle, instance colour
    M_BOLT,      // laser, instance colour
    M_WINDOW,    // rows of lit windows
    M_LAMP,      // small running light, instance colour
    M_SCORCHED,  // torn metal with glowing edges
    M_REACTOR,   // mothership core
    M_EYE,       // enemy sensor slit
    M_TRIM,      // bare bright metal
    M_BAY,       // lit hangar interior
    M_SHELL,     // smooth ceramic armour, tinted by the instance colour
    M_GLOW,      // energy seams in the fleet's colour
    M_ACCENT,    // painted accent, instance colour
    M_HELMET,    // the pilot's helmet: black lacquer
    M_VISOR,     // smoked mirror
    M_SUIT,      // black leather
    M_PAD,       // black rubber and leather
    M_PANEL,     // cockpit metal
    M_SCREEN,    // cockpit displays
    M_HUD,       // small cyan lights and aiming marks
    M_FRAME,     // canopy bars: dark satin metal, worn at the edges
    M_LED,       // status lights; first texture coordinate picks colour and blinking
    M_READOUT    // small instrument displays; first texture coordinate picks the content
};

struct Vertex { vec3 p; uint32_t n; vec2 uv; };
static_assert(sizeof(Vertex) == 24);
uint32_t packNormal(vec3 n);

struct Mesh {
    std::vector<Vertex> v;
    std::vector<uint32_t> idx;
    std::vector<uint32_t> mat;  // one per triangle

    uint32_t vert(vec3 p, vec3 n, vec2 uv = {});
    void tri(uint32_t a, uint32_t b, uint32_t c, uint32_t m);
    void quad(vec3 a, vec3 b, vec3 c, vec3 d, uint32_t m, vec2 ua = {}, vec2 ub = {}, vec2 uc = {}, vec2 ud = {});
    // Quad with uv in metres, measured from corner a.
    void quadM(vec3 a, vec3 b, vec3 c, vec3 d, uint32_t m, vec2 org = {});
    void box(vec3 lo, vec3 hi, uint32_t m, const Xform& x = {});
    void boxC(vec3 c, vec3 half, uint32_t m, const Xform& x = {}) { box(c - half, c + half, m, x); }
    void roundBox(vec3 c, vec3 half, float r, uint32_t m, const Xform& x = {}, int seg = 3);
    // Tube of constant radius between two points.
    void tube(vec3 a, vec3 b, float r, uint32_t m, int seg = 8, bool caps = true);
    // Surface of revolution about local +Z; profile is (radius, z), mats per span.
    void lathe(const std::vector<vec2>& prof, const std::vector<uint32_t>& mats, const Xform& x, int seg = 24);
    // Grid of nu*nv points with a material callback per cell; smooth normals split at the crease angle.
    void grid(int nu, int nv, bool wrapU, const std::function<vec3(int, int)>& pos,
              const std::function<uint32_t(int, int)>& mat, const std::function<vec2(int, int)>& uv, float creaseDeg = 40);
    void sphere(vec3 c, vec3 r, uint32_t m, int seg = 14);
    void append(const Mesh& o, const Xform& x);
};
