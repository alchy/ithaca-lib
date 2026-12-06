// @component view3d_core
// @purpose   Zakladni 3D matematika bez grafiky: vektor Vec3, matice Mat4 (sloupcove), paprsek Ray, pohledova a projekcni matice.
// @depends   -
// @thread    any
//
// Konvence cele vrstvy view3d (a kotev editoru):
//   * jednotky jsou METRY;
//   * osy sceny: +X vlevo z pohledu osoby (divame-li se na obliceji zepredu, vpravo v obraze),
//     +Y nahoru, +Z dopredu (od osoby ke kamere). Souradny system je pravotocivy - stejny jako
//     v OpenGL, kamera se diva po sve ose -Z;
//   * Mat4 je 4 x 4 float ve SLOUPCOVEM poradi: prvek radku r a sloupce c je m[c * 4 + r]
//     (stejne jako render::DrawMesh a OpenGL, matice se predavaji beze zmeny);
//   * vse je hlavickove a bez alokaci - testuje se bez okna.
#pragma once

#include <cmath>

namespace ithaca::view3d {

// Bod nebo smer ve 3D.
struct Vec3 {
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;
};

// Soucet. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
// Rozdil. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
// Nasobek cislem. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Vec3 operator*(Vec3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
// Opacny vektor. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Vec3 operator-(Vec3 a) { return {-a.x, -a.y, -a.z}; }
// Skalarni soucin. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
// Vektorovy soucin. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
// Delka. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
// Jednotkovy vektor; nulovy vektor zustane nulovy. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline Vec3 normalize(Vec3 a) {
    const float len = length(a);
    return len > 1e-20f ? a * (1.f / len) : Vec3{};
}

// Paprsek: pocatek a jednotkovy smer.
struct Ray {
    Vec3 origin;
    Vec3 direction{0.f, 0.f, -1.f};
    // Bod paprsku ve vzdalenosti t. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr Vec3 at(float t) const { return origin + direction * t; }
};

// Matice 4 x 4, sloupcove poradi (viz uvod hlavicky). Vychozi je jednotkova.
struct Mat4 {
    float m[16] = {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f};
    // Prvek radku `row` a sloupce `col`. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr float at(int row, int col) const { return m[col * 4 + row]; }
    // Zapisovatelny prvek radku `row` a sloupce `col`. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr float& at(int row, int col) { return m[col * 4 + row]; }
};

// Soucin matic a * b (nejdriv se aplikuje b). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 out;
    for (int c = 0; c < 4; ++c) {
        for (int r = 0; r < 4; ++r) {
            float sum = 0.f;
            for (int k = 0; k < 4; ++k) sum += a.at(r, k) * b.at(k, c);
            out.at(r, c) = sum;
        }
    }
    return out;
}

// Ctyrrozmerny vysledek nasobeni (homogenni souradnice).
struct Vec4 {
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;
    float w = 1.f;
};

// Matice krat (x, y, z, w). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Vec4 transform(const Mat4& a, Vec4 v) {
    return {a.at(0, 0) * v.x + a.at(0, 1) * v.y + a.at(0, 2) * v.z + a.at(0, 3) * v.w,
            a.at(1, 0) * v.x + a.at(1, 1) * v.y + a.at(1, 2) * v.z + a.at(1, 3) * v.w,
            a.at(2, 0) * v.x + a.at(2, 1) * v.y + a.at(2, 2) * v.z + a.at(2, 3) * v.w,
            a.at(3, 0) * v.x + a.at(3, 1) * v.y + a.at(3, 2) * v.z + a.at(3, 3) * v.w};
}
// Bod (w = 1) pres matici vcetne deleni w. Vlakno: libovolne, RT-SAFE. Chybu nehlasi (w = 0 vrati xyz).
inline Vec3 transformPoint(const Mat4& a, Vec3 p) {
    const Vec4 h = transform(a, {p.x, p.y, p.z, 1.f});
    if (std::fabs(h.w) < 1e-20f) return {h.x, h.y, h.z};
    return {h.x / h.w, h.y / h.w, h.z / h.w};
}
// Smer (w = 0) pres matici. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Vec3 transformDirection(const Mat4& a, Vec3 d) {
    const Vec4 h = transform(a, {d.x, d.y, d.z, 0.f});
    return {h.x, h.y, h.z};
}

// Posun. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Mat4 translation(Vec3 t) {
    Mat4 out;
    out.at(0, 3) = t.x;
    out.at(1, 3) = t.y;
    out.at(2, 3) = t.z;
    return out;
}
// Otoceni kolem osy Y o uhel [rad] (kladny = proti smeru hodin pri pohledu shora).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline Mat4 rotationY(float radians) {
    Mat4 out;
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    out.at(0, 0) = c;
    out.at(0, 2) = s;
    out.at(2, 0) = -s;
    out.at(2, 2) = c;
    return out;
}

// Inverze obecne matice 4 x 4 (rozvoj podle doplnku). Vraci false (a jednotkovou matici), kdyz
// je matice singularni. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline bool invert(const Mat4& in, Mat4& out) {
    const float* m = in.m;
    float inv[16];
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
    const float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (std::fabs(det) < 1e-30f) {
        out = Mat4{};
        return false;
    }
    const float k = 1.f / det;
    for (int i = 0; i < 16; ++i) out.m[i] = inv[i] * k;
    return true;
}

// Pohledova matice: kamera v `eye` se diva na `target`, `up` urcuje, kde je nahore.
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi (eye == target da jednotkovou matici).
inline Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up) {
    const Vec3 forward = normalize(target - eye);
    Vec3 right = normalize(cross(forward, up));
    if (length(right) < 1e-6f) right = {1.f, 0.f, 0.f};
    const Vec3 true_up = cross(right, forward);
    if (length(forward) < 1e-6f) return Mat4{};
    Mat4 out;
    out.at(0, 0) = right.x;
    out.at(0, 1) = right.y;
    out.at(0, 2) = right.z;
    out.at(1, 0) = true_up.x;
    out.at(1, 1) = true_up.y;
    out.at(1, 2) = true_up.z;
    out.at(2, 0) = -forward.x;
    out.at(2, 1) = -forward.y;
    out.at(2, 2) = -forward.z;
    out.at(0, 3) = -dot(right, eye);
    out.at(1, 3) = -dot(true_up, eye);
    out.at(2, 3) = dot(forward, eye);
    return out;
}

// Perspektivni projekce (jako glFrustum): okno [left, right] x [bottom, top] na blizke rovine.
// Nesoumerne okno = posun obrazu (stereo off-axis). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline Mat4 frustum(float left, float right, float bottom, float top, float near_plane, float far_plane) {
    Mat4 out;
    out.at(0, 0) = 2.f * near_plane / (right - left);
    out.at(1, 1) = 2.f * near_plane / (top - bottom);
    out.at(0, 2) = (right + left) / (right - left);
    out.at(1, 2) = (top + bottom) / (top - bottom);
    out.at(2, 2) = -(far_plane + near_plane) / (far_plane - near_plane);
    out.at(2, 3) = -2.f * far_plane * near_plane / (far_plane - near_plane);
    out.at(3, 2) = -1.f;
    out.at(3, 3) = 0.f;
    return out;
}

// Soumerna perspektiva: svisle zorne pole [stupne] a pomer stran sirka / vyska.
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline Mat4 perspective(float fov_y_deg, float aspect, float near_plane, float far_plane) {
    const float top = near_plane * std::tan(fov_y_deg * 0.5f * 3.14159265f / 180.f);
    const float right = top * aspect;
    return frustum(-right, right, -top, top, near_plane, far_plane);
}

// Pravouhla (ortograficka) projekce. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline Mat4 orthographic(float left, float right, float bottom, float top, float near_plane, float far_plane) {
    Mat4 out;
    out.at(0, 0) = 2.f / (right - left);
    out.at(1, 1) = 2.f / (top - bottom);
    out.at(2, 2) = -2.f / (far_plane - near_plane);
    out.at(0, 3) = -(right + left) / (right - left);
    out.at(1, 3) = -(top + bottom) / (top - bottom);
    out.at(2, 3) = -(far_plane + near_plane) / (far_plane - near_plane);
    return out;
}

}  // namespace ithaca::view3d
