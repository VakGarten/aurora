// O que todos os shaders enxergam. A mesma ordem está em src/video.cpp (struct Frame, Pass e CineBlock).
#ifdef VULKAN
#define BLOCK(n) layout(std140, set = 0, binding = 10 + n)
#define gl_VertexID gl_VertexIndex
#else
#define BLOCK(n) layout(std140, binding = n)
#endif
BLOCK(0) uniform Frame {
	vec2 cam;            // canto da tela, em unidades do mundo
	float zoom;          // pixels por unidade
	float time;
	vec2 cells;          // tamanho do mapa em blocos
	vec2 light_from;     // canto do mapa de luz
	vec2 light_size;     // tamanho do mapa de luz em pixels (2 por unidade)
	float hurt;          // 1 logo depois de apanhar
	float danger;        // 1 com pouca vida
	vec4 ambient;        // luz geral do mapa
	vec4 fog;            // cor e quantidade de névoa
	vec4 tone_low;       // cor puxada nas sombras
	vec4 tone_high;      // cor puxada nas luzes
	vec4 wave;           // onda de choque: centro, raio, força
	vec4 rift;           // rachadura no chão: centro, raio, força
	vec4 extra;
	float sw_light, sw_shadow, sw_water, sw_mirror;
	float sw_wind, sw_fog, sw_bloom, sw_tone;
	float sw_crt, sw_relief, sw_rays, sw_wet;
	float sw_shaft, sw_heat, sw_cloud, sw_pad;
	vec4 liq_deep, liq_mid, liq_light, liq_foam;     // cores do líquido do mapa
	vec4 liq_more;       // x: 0 água, 1 veneno, 2 lava, 3 abismo de estrelas
};
BLOCK(1) uniform Target {
	vec2 pass_size;      // tamanho do alvo em pixels
	vec2 pass_from;      // canto do alvo
	float pass_scale;    // pixels por unidade neste alvo
	float pass_flip;     // -1 só na janela, que o OpenGL guarda de cabeça para baixo
	vec2 pass_pad;
};
BLOCK(2) uniform Cine {      // cutscene (src/cena.cpp)
	vec4 c_world;        // cor (0 cinza a 1 normal), claridade, tom do espaço, força do vidro
	vec4 c_space;        // viagem, nuvens, velocidade da luz, estrelas
	vec4 c_galaxy;       // centro, tamanho, giro
	vec4 c_galaxy2;      // presença, abertura do corte, achatamento, ângulo do corte
	vec4 c_planet;       // centro, raio, presença
	vec4 c_nova;         // centro, raio, força
	vec4 c_fx;           // clarão, negativo, borrão radial, cores separadas
	vec4 c_shock;        // centro, raio, força
	vec4 c_view;         // centro do borrão, tempo da cena, grão
};
const vec2 SCREEN = vec2(320.0, 180.0);

#ifdef VERTEX
layout(location = 0) out vec2 uv; layout(location = 1) out vec4 color; layout(location = 2) out vec4 fx;
#else
layout(location = 0) in vec2 uv; layout(location = 1) in vec4 color; layout(location = 2) in vec4 fx;
layout(location = 0) out vec4 o0;
layout(location = 1) out vec4 o1;
layout(location = 2) out vec4 o2;
#endif

float sat(float v) { return clamp(v, 0.0, 1.0); }
float luma(vec3 c) { return dot(c, vec3(0.30, 0.59, 0.11)); }
mat2 spin(float a) { float c = cos(a), s = sin(a); return mat2(c, s, -s, c); }

// Luz forte clareia sem estourar nem trocar a cor do desenho.
vec3 soft_light(vec3 l, float keep) {
	float m = max(l.r, max(l.g, l.b));
	return m > 1.0 ? l * ((1.0 + (m - 1.0) * keep) / m) : l;
}

float hash(vec2 p) {
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}
vec2 hash2(vec2 p) { return vec2(hash(p), hash(p + 71.7)); }
float noise(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) {
	float s = 0.0, a = 0.5;
	for (int i = 0; i < 5; i++) { s += noise(p) * a; p = p * 2.03 + 17.1; a *= 0.5; }
	return s;
}
// Trama 4x4: troca degradê liso por pontinhos, como em pixel art.
float bayer(vec2 p) {
	const float M[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
	ivec2 q = ivec2(p) & 3;
	return (M[q.y * 4 + q.x] + 0.5) / 16.0;
}
vec3 steps(vec3 c, float n, vec2 px) { return floor(c * n + bayer(px)) / n; }

// Céu pequeno, visto pelas rachaduras do chão.
vec3 little_sky(vec2 px) {
	float n = fbm(px / 46.0 + vec2(time * 0.03, 0.0)), m = fbm(px / 30.0 - vec2(0.0, time * 0.04) + 9.0);
	vec3 c = mix(vec3(0.03, 0.02, 0.12), vec3(0.30, 0.10, 0.62), smoothstep(0.35, 0.75, n));
	c += vec3(0.05, 0.34, 0.62) * smoothstep(0.5, 0.85, m);
	c = steps(c, 9.0, px);
	float s = hash(px + 3.0);
	if (s > 0.978) c = vec3(0.7, 0.8, 1.3) * (0.7 + 0.7 * sin(time * 3.0 + s * 900.0));
	return c;
}
