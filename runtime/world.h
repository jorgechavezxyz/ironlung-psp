// What tools/export_data.py writes into <scene>.ilw. Unity's axes: x right, y up, z forward (left-handed), metres.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
struct V3 { float x = 0, y = 0, z = 0; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; } inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; } V3 norm(V3 a);
struct M34 { float m[12]; V3 pt(V3 p) const { return {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]}; }
  V3 col(int i) const { return {m[i], m[4 + i], m[8 + i]}; } float det() const { return dot(col(0), cross(col(1), col(2))); } };
struct Vtx { V3 p, n; float u, v, r, g, b, a; };
struct Texture { std::string name; int w, h, point, clamp; std::vector<uint8_t> px; };        // RGBA, bottom row first
enum Kind { LIT, STANDARD, DIFFUSE, UNLIT, WATER, TEXT, PARTICLE };
struct Material { std::string name; int kind, tex, emTex, mode; float tint[4], em[3], st[4], cut; float gloss = 0; };        // mode 1: holes, 2: see-through, 3: added to what is there. tex -1: none, -2: the photo camera's picture
struct Sub { int at, n; };
struct Mesh { std::string name; std::vector<Vtx> v; std::vector<Sub> subs; std::vector<uint32_t> idx; };
struct Draw { std::string name; int id, mesh, layer, on, shown; std::vector<int> mats; M34 m; };        // shown: it and all its parents are switched on
struct Light { std::string name; int on, type, mask, cookie; V3 pos, dir, up, col; float power, range, angle; };        // type 0 spot, 1 sun, 2 point; mask: bit per layer
struct Cam { std::string name; int on, mask; M34 m; float fov, near_, far_, bg[4]; };
struct Zone { std::string name; M34 m; };                           // a trigger: the unit cube around 0, moved by m
struct Proto { int mesh, mat; V3 scale; }; struct Tree { float x, y, z, w, h, turn, proto, tone; };        // tone: each tree has its own brightness
struct Ground { int res = 0, layer, tex; V3 pos, scale; float tile[2], far_; std::vector<int16_t> h; std::vector<Proto> protos; std::vector<Tree> trees;
  float at(int x, int z) const { x = x < 0 ? 0 : x >= res ? res - 1 : x; z = z < 0 ? 0 : z >= res ? res - 1 : z; return pos.y + h[z * res + x] * scale.y / 32766.f; } };
struct World { std::vector<Texture> tex; std::vector<Material> mat; std::vector<Mesh> mesh; std::vector<Draw> draw; std::vector<Light> light; std::vector<Cam> cam; std::vector<Zone> zone; Ground ground; bool load(const char* path); };
