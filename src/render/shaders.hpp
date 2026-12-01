// Código-fonte GLSL (OpenGL 3.3 core) embutido.
#pragma once

namespace cardiac::shaders {

// Deformação por contração: cada vértice acompanha a variação de volume das câmaras próximas.
#define CARDIAC_DEFORM_GLSL \
  R"GLSL(
uniform vec3 uCenters[4];
uniform vec4 uScaleOuter;
uniform vec4 uScaleInner;
uniform float uTime;
uniform vec2 uChaos;  // fibrilação: atrial, ventricular
vec3 deformPoint(vec3 p, vec4 w0, float inner) {
  vec4 s = mix(uScaleOuter, uScaleInner, inner);
  vec3 d = vec3(0.0);
  d += w0.x * (s.x - 1.0) * (p - uCenters[0]);
  d += w0.y * (s.y - 1.0) * (p - uCenters[1]);
  d += w0.z * (s.z - 1.0) * (p - uCenters[2]);
  d += w0.w * (s.w - 1.0) * (p - uCenters[3]);
  float q = uChaos.x * (w0.z + w0.w) + uChaos.y * (w0.x + w0.y);
  d += q * 0.07 * vec3(sin(uTime * 37.0 + p.x * 5.0), sin(uTime * 41.0 + p.y * 6.0), sin(uTime * 33.0 + p.z * 5.0));
  return p + d;
}
)GLSL"

inline constexpr const char* kHeartVert = R"GLSL(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aW0;
layout(location = 3) in vec4 aW1;
layout(location = 4) in float aW2;
layout(location = 5) in vec2 aAct;
layout(location = 6) in float aInner;
uniform mat4 uViewProj;
uniform vec4 uClip;
uniform float uClipOn;
)GLSL" CARDIAC_DEFORM_GLSL R"GLSL(
out vec3 vPos;
out vec3 vNormal;
out vec4 vW0;
out vec4 vW1;
out float vW2;
out vec2 vAct;
out float vInner;
out float gl_ClipDistance[1];
void main() {
  vec3 p = deformPoint(aPos, aW0, aInner);
  vPos = p;
  vNormal = aNormal;
  vW0 = aW0; vW1 = aW1; vW2 = aW2; vAct = aAct; vInner = aInner;
  gl_ClipDistance[0] = uClipOn > 0.5 ? dot(uClip.xyz, p) + uClip.w : 1.0;
  gl_Position = uViewProj * vec4(p, 1.0);
}
)GLSL";

inline constexpr const char* kHeartFrag = R"GLSL(#version 330 core
in vec3 vPos;
in vec3 vNormal;
in vec4 vW0;
in vec4 vW1;
in float vW2;
in vec2 vAct;
in float vInner;
uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform float uOpacity;
uniform int uPass;          // 0 = só endocárdio/íntima, 1 = só superfície externa
uniform float uShowAct;
uniform vec2 uChaos;
uniform float uTime;
uniform vec4 uElec;         // tempo atrial, tempo ventricular, duração P, duração QRS
uniform vec2 uApd;          // duração do potencial de ação atrial e ventricular
uniform int uSelected;      // estrutura selecionada (-1 = nenhuma)
uniform float uPulse;
out vec4 fragColor;

float hash(vec3 p) {
  p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3));
  p *= 17.0;
  return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}
float noise(vec3 x) {
  vec3 i = floor(x), f = fract(x);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(mix(hash(i), hash(i + vec3(1,0,0)), f.x), mix(hash(i + vec3(0,1,0)), hash(i + vec3(1,1,0)), f.x), f.y),
             mix(mix(hash(i + vec3(0,0,1)), hash(i + vec3(1,0,1)), f.x), mix(hash(i + vec3(0,1,1)), hash(i + vec3(1,1,1)), f.x), f.y), f.z);
}
float apShape(float t, float apd) {
  return smoothstep(0.0, 0.010, t) * (1.0 - smoothstep(apd - 0.07, apd, t));
}
float fib(vec3 p, float t) {
  float a = sin(2.2 * p.x + 3.1 * sin(1.7 * p.y + 9.0 * t) + 17.0 * t);
  float b = sin(1.9 * p.y - 2.7 * p.z + 2.3 * sin(1.3 * p.x - 11.0 * t) - 13.0 * t);
  float c = sin(2.6 * p.z + 1.4 * p.x + 5.0 * sin(2.1 * p.y + 7.0 * t) + 21.0 * t);
  return smoothstep(0.30, 0.95, (a * b + c) * 0.5 + 0.35);
}
void main() {
  if (uPass == 0 && vInner < 0.5) discard;
  if (uPass == 1 && vInner >= 0.5) discard;

  vec3 N = normalize(vNormal);
  if (!gl_FrontFacing) N = -N;
  vec3 V = normalize(uCamPos - vPos);

  float wV = vW0.x + vW0.y;
  float wA = vW0.z + vW0.w;
  float wVes = vW1.x + vW1.y + vW1.z + vW1.w + vW2;
  float n1 = noise(vPos * 3.5);
  float n2 = noise(vPos * 11.0);

  // Cor base
  vec3 muscle = mix(vec3(0.50, 0.09, 0.08), vec3(0.62, 0.15, 0.12), n1);
  vec3 atrium = mix(vec3(0.66, 0.22, 0.20), vec3(0.76, 0.32, 0.27), n1);
  vec3 col;
  float gloss;
  if (vInner < 0.5) {
    vec3 aorta = vec3(0.80, 0.22, 0.18);
    vec3 pa = vec3(0.34, 0.38, 0.78);
    vec3 vena = vec3(0.30, 0.36, 0.72);
    vec3 pv = vec3(0.82, 0.30, 0.25);
    col = wV * muscle + wA * atrium + vW1.x * aorta + vW1.y * pa + (vW1.z + vW1.w) * vena + vW2 * pv;
    col *= 0.92 + 0.16 * n2;
    // gordura epicárdica nos sulcos (onde câmaras se encontram)
    float groove = 4.0 * wV * wA + 4.0 * vW0.x * vW0.y;
    float fat = smoothstep(0.55, 0.98, groove) * (0.45 + 0.55 * n1);
    col = mix(col, vec3(0.90, 0.72, 0.32), fat * 0.75);
    gloss = 0.30;
  } else {
    vec3 left = vec3(0.86, 0.30, 0.28);
    vec3 right = vec3(0.58, 0.33, 0.66);
    float leftness = vW0.x + vW0.z + vW1.x + vW2;
    col = mix(right, left, clamp(leftness, 0.0, 1.0));
    col *= 0.88 + 0.22 * n2;
    gloss = 0.55;
  }

  // Mapa de ativação elétrica
  float Va = apShape(uElec.x - vAct.x * uElec.z, uApd.x);
  float apdV = uApd.y * (1.0 - 0.10 * vAct.y);
  float Vv = apShape(uElec.y - vAct.y * uElec.w, apdV);
  Va = mix(Va, fib(vPos, uTime), uChaos.x);
  Vv = mix(Vv, fib(vPos * 1.3 + 4.0, uTime), uChaos.y);
  float volt = clamp(Va * wA + Vv * wV, 0.0, 1.0);
  float cover = clamp(wA + wV, 0.0, 1.0);
  vec3 rest = vec3(0.10, 0.20, 0.55);
  vec3 depol = vec3(1.00, 0.86, 0.18);
  vec3 ap = mix(rest, depol, volt);
  col = mix(col, ap, uShowAct * 0.90 * cover);
  col += depol * 0.20 * volt * (1.0 - uShowAct) * cover;

  // Destaque da estrutura selecionada
  if (uSelected >= 0) {
    float ws = 0.0;
    if (uSelected == 0) ws = vW0.x; else if (uSelected == 1) ws = vW0.y;
    else if (uSelected == 2) ws = vW0.z; else if (uSelected == 3) ws = vW0.w;
    else if (uSelected == 4) ws = vW1.x; else if (uSelected == 5) ws = vW1.y;
    else if (uSelected == 6) ws = vW1.z; else if (uSelected == 7) ws = vW1.w;
    else ws = vW2;
    ws = smoothstep(0.35, 0.75, ws);
    col = mix(col, vec3(0.35, 0.80, 1.0), ws * (0.18 + 0.12 * uPulse));
  }

  // Iluminação
  vec3 L = normalize(uLightDir);
  vec3 Lf = normalize(vec3(-uLightDir.x, -0.3 * uLightDir.y, uLightDir.z));
  float diff = max(dot(N, L), 0.0) * 0.75 + max(dot(N, Lf), 0.0) * 0.25;
  float wrap = max(dot(N, L) * 0.5 + 0.5, 0.0);
  float hemi = 0.5 + 0.5 * N.y;
  vec3 H = normalize(L + V);
  float spec = pow(max(dot(N, H), 0.0), 48.0) * gloss;
  float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
  vec3 lit = col * (0.20 + 0.26 * hemi + 0.62 * diff + 0.14 * wrap) + vec3(spec) + rim * vec3(0.16, 0.20, 0.30);
  float alpha = (vInner < 0.5) ? uOpacity : 1.0;
  fragColor = vec4(lit, alpha);
}
)GLSL";

// Objetos simples (valvas, coronárias, tampa do corte): cor por vértice e iluminação dupla face.
inline constexpr const char* kSolidVert = R"GLSL(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
layout(location = 3) in vec4 aW0;
uniform mat4 uViewProj;
uniform vec4 uClip;
uniform float uClipOn;
uniform float uDeform;
)GLSL" CARDIAC_DEFORM_GLSL R"GLSL(
out vec3 vPos;
out vec3 vNormal;
out vec3 vColor;
out float gl_ClipDistance[1];
void main() {
  vec3 p = uDeform > 0.5 ? deformPoint(aPos, aW0, 0.0) : aPos;
  vPos = p;
  vNormal = aNormal;
  vColor = aColor;
  gl_ClipDistance[0] = uClipOn > 0.5 ? dot(uClip.xyz, p) + uClip.w : 1.0;
  gl_Position = uViewProj * vec4(p, 1.0);
}
)GLSL";

inline constexpr const char* kSolidFrag = R"GLSL(#version 330 core
in vec3 vPos;
in vec3 vNormal;
in vec3 vColor;
uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform float uHighlight;
out vec4 fragColor;
void main() {
  vec3 N = normalize(vNormal);
  if (!gl_FrontFacing) N = -N;
  vec3 V = normalize(uCamPos - vPos);
  vec3 L = normalize(uLightDir);
  float diff = max(dot(N, L), 0.0);
  float back = max(dot(-N, L), 0.0) * 0.35;
  vec3 H = normalize(L + V);
  float spec = pow(max(dot(N, H), 0.0), 40.0) * 0.35;
  vec3 c = vColor * (0.35 + 0.65 * diff + back) + vec3(spec);
  c = mix(c, vec3(0.35, 0.85, 1.0), uHighlight * 0.45);
  fragColor = vec4(c, 1.0);
}
)GLSL";

inline constexpr const char* kCapFrag = R"GLSL(#version 330 core
in vec3 vPos;
in vec3 vNormal;
in vec3 vColor;
uniform vec3 uCamPos;
out vec4 fragColor;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
void main() {
  float g = hash(floor(vPos.xy * 14.0) + floor(vPos.z * 14.0));
  vec3 c = vColor * (0.92 + 0.10 * g);
  fragColor = vec4(c, 1.0);
}
)GLSL";

inline constexpr const char* kParticleVert = R"GLSL(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aColor;
layout(location = 2) in float aSize;
uniform mat4 uViewProj;
uniform float uPixelScale;
uniform vec4 uClip;
uniform float uClipOn;
out vec3 vColor;
out float gl_ClipDistance[1];
void main() {
  vColor = aColor;
  gl_ClipDistance[0] = uClipOn > 0.5 ? dot(uClip.xyz, aPos) + uClip.w : 1.0;
  gl_Position = uViewProj * vec4(aPos, 1.0);
  gl_PointSize = clamp(aSize * uPixelScale / max(gl_Position.w, 0.1), 2.0, 40.0);
}
)GLSL";

inline constexpr const char* kParticleFrag = R"GLSL(#version 330 core
in vec3 vColor;
out vec4 fragColor;
void main() {
  vec2 d = gl_PointCoord * 2.0 - 1.0;
  float r2 = dot(d, d);
  if (r2 > 1.0) discard;
  float a = (1.0 - r2);
  fragColor = vec4(vColor * (0.75 + 0.5 * a), 0.35 + 0.65 * a);
}
)GLSL";

inline constexpr const char* kBackgroundVert = R"GLSL(#version 330 core
out vec2 vUv;
void main() {
  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
  vUv = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.999, 1.0);
}
)GLSL";

inline constexpr const char* kBackgroundFrag = R"GLSL(#version 330 core
in vec2 vUv;
uniform vec3 uTop;
uniform vec3 uBottom;
out vec4 fragColor;
void main() {
  float t = clamp(vUv.y, 0.0, 1.0);
  vec2 c = vUv - 0.5;
  float vig = 1.0 - 0.35 * dot(c, c);
  fragColor = vec4(mix(uBottom, uTop, t) * vig, 1.0);
}
)GLSL";

}  // namespace cardiac::shaders
