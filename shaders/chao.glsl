// Chão orgânico, água animada e a rachadura cósmica. A máscara tem um pixel por bloco:
// R caminho, G água, B piso do chefe, A sombra de paredes e árvores.
layout(binding = 0) uniform sampler2D mask;
layout(binding = 1) uniform sampler2D base_tex;
layout(binding = 2) uniform sampler2D dirt_tex;
layout(binding = 3) uniform sampler2D boss_tex;
layout(binding = 4) uniform sampler2D noise_tex;
layout(binding = 5) uniform sampler2D light_ground;
layout(binding = 6) uniform sampler2D light_people;
layout(binding = 7) uniform sampler2D shadow_tex;
layout(binding = 8) uniform sampler2D mirror_tex;
layout(binding = 9) uniform sampler2D light_dir;

vec4 grain(vec2 p) { return textureLod(noise_tex, p, 0.0); }

vec3 water(vec2 px, float w, float north, float n, out float shine) {
	float t = floor(time * 9.0) / 9.0;
	float a = grain((px + vec2(t * 5.0, t * 2.4)) / 128.0).r;
	float b = grain((px * 0.8 + vec2(-t * 4.0, t * 3.4) + 51.0) / 128.0).r;
	float swell = grain((px * 0.5 + vec2(t * 3.0, -t * 1.5)) / 128.0).g;
	float depth = smoothstep(0.5, 1.0, w);
	float crest = a * b;
	float tone = 0.40 - depth * 0.24 + (swell - 0.5) * 0.5 + crest * 0.42;
	tone = floor(clamp(tone, 0.0, 0.99) * 5.0) / 4.0;
	vec3 col = mix(liq_deep.rgb, liq_mid.rgb, sat(tone * 1.7));
	col = mix(col, liq_light.rgb, sat((tone - 0.55) * 1.7));
	shine = crest > 0.62 ? 1.0 : 0.0;
	if (crest > 0.80) col = mix(liq_foam.rgb, vec3(0.87, 0.99, 0.98), 0.5);      // brilho na crista das ondas
	if (liq_more.x > 0.5) {                                              // veneno: bolhas que incham e estouram
		vec2 g = floor(px / 26.0), f = fract(px / 26.0) - 0.5 - (hash2(g) - 0.5) * 0.5;
		float life = fract(time * (0.18 + 0.22 * hash(g + 4.0)) + hash(g + 9.0)), d = length(f) * 26.0, big = 1.0 + life * 3.6;
		if (hash(g + 2.0) > 0.62 && life < 0.9 && d < big) col = d > big - 1.1 ? liq_foam.rgb : mix(col, liq_light.rgb, 0.6);
	}
	if (north <= 0.5) { col = mix(col, vec3(0.05, 0.045, 0.06), 0.75); shine = 0.0; }   // barranco
	float lap = 0.045 + 0.030 * sin(time * 1.5 + n * 11.0 + px.x * 0.02);  // espuma que avança e recua
	float edge = w - 0.5;
	if (edge < lap && edge > lap - 0.035) col = liq_foam.rgb;
	else if (edge < lap) col = mix(col, mix(liq_mid.rgb, liq_light.rgb, 0.75), 0.55);
	float lap2 = 0.15 + 0.035 * sin(time * 1.1 + n * 8.0 + 2.0);
	if (abs(edge - lap2) < 0.010 && a > 0.35) col = mix(col, mix(liq_light.rgb, liq_foam.rgb, 0.5), 0.65);
	return col;
}

// Lava: placas escuras boiando em ferro derretido. Devolve luz própria.
vec3 lava(vec2 px, float w, float n) {
	float t = floor(time * 8.0) / 8.0;
	vec2 p = px + vec2(t * 2.2, sin(t * 0.4) * 5.0);
	float a = grain((p + 40.0 * grain(p / 190.0).rg) / 128.0).g, b = grain((px * 1.4 - vec2(t * 3.0, t)) / 128.0).r;
	float hot = floor(clamp(1.0 - abs(a - 0.5) * 5.0 + (b - 0.5) * 0.7 + 0.12 * sin(time * 1.3 + a * 9.0), 0.0, 0.99) * 5.0) / 4.0;
	vec3 col = mix(liq_deep.rgb, liq_mid.rgb, sat(hot * 1.6));
	col = mix(col, liq_light.rgb, sat((hot - 0.55) * 2.2));
	float edge = w - 0.5;
	if (edge < 0.05) col = mix(liq_foam.rgb, liq_mid.rgb, step(0.028, edge) * 0.8);
	return col;
}

// Abismo: o céu embaixo dos pés, com a beirada da ilha acesa.
vec3 abyss(vec2 px, float w, float north, float n) {
	vec2 far = px - cam * 1.2;                                           // anda mais devagar que o chão: parece longe
	far = floor(far) + 0.5;
	vec3 col = little_sky(far) * 0.44;
	float big = hash(floor(far / 9.0) + 5.0);
	vec2 f = abs(mod(far, 9.0) - 4.5);
	if (big > 0.975 && (f.x < 0.6 || f.y < 0.6) && f.x + f.y < 3.6) col = vec3(0.75, 0.80, 1.3) * (0.6 + 0.5 * sin(time * 2.0 + big * 700.0));
	if (north <= 0.5) {                                                  // paredão que some na escuridão
		float deep = smoothstep(0.5, 0.95, w);
		vec3 rock = vec3(0.13, 0.10, 0.24) * (0.5 + 0.9 * grain(vec2(px.x, px.y * 0.35) / 90.0).r);
		col = mix(steps(rock, 14.0, px), col, step(bayer(px), deep));
	}
	if (w - 0.5 < 0.035) col = liq_foam.rgb * (0.75 + 0.25 * sin(time * 1.6 + px.x * 0.06 + px.y * 0.05));
	return col;
}

// Distância até a borda entre pedaços: o desenho das rachaduras.
float cracks(vec2 p) {
	vec2 i = floor(p), f = fract(p), near = vec2(0);
	float best = 9.0;
	for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {
		vec2 c = vec2(x, y), r = c + hash2(i + c) - f;
		if (dot(r, r) < best) { best = dot(r, r); near = r; }
	}
	float d = 9.0;
	for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) {
		vec2 c = vec2(x, y), r = c + hash2(i + c) - f;
		if (dot(r - near, r - near) > 0.0001) d = min(d, dot((near + r) * 0.5, normalize(r - near)));
	}
	return d;
}

vec3 ground(vec2 px, float path, float boss) {
	vec3 c = textureLod(base_tex, px / 256.0, 0.0).rgb;
	if (path > 0.5) c = textureLod(dirt_tex, px / 256.0, 0.0).rgb;
	if (boss > 0.5) c = textureLod(boss_tex, px / 128.0, 0.0).rgb;
	return c;
}

float pool(vec2 px) {
	float v = grain(px / 410.0 + 0.37).g * 0.68 + grain(px / 150.0 + 0.11).g * 0.32;
	return 1.0 - v;
}

vec3 wet_floor(vec2 px, vec3 dry, vec2 lit_at, float path, float boss, out vec3 gleam) {
	gleam = vec3(0);
	float level = 1.0 - extra.y * 0.92, p = pool(px);
	float in_pool = extra.y > 0.0 && path <= 0.5 ? step(level * 0.62 + 0.10, p) : 0.0, rim = extra.y > 0.0 ? step(level * 0.62 + 0.075, p) - in_pool : 0.0;
	float dark = luma(dry);
	float smooth_ = extra.z * smoothstep(0.02, 0.10, dark);
	vec3 col = dry;
	if (rim > 0.5) col *= 0.70;
	float mirror_k = max(in_pool * 0.62, smooth_);
	if (mirror_k <= 0.001) return col;
	float t = floor(time * 7.0) / 7.0;
	float wob = in_pool > 0.5 ? round((grain((px + vec2(t * 5.0, 0)) / 70.0).r - 0.5) * 3.0) : round((dark - 0.3) * 2.0);
	vec4 r = textureLod(mirror_tex, ((px + vec2(wob, 0)) * 0.5 - cam) / SCREEN, 0.0);
	if (in_pool > 0.5) col = mix(col, vec3(dark) * vec3(0.72, 0.86, 1.10), 0.45) * 0.62 + liq_mid.rgb * 0.05;
	col = mix(col, r.rgb / max(r.a, 0.001) * 0.78, r.a * mirror_k);
	vec3 lamp = max(textureLod(light_people, lit_at, 0.0).rgb - ambient.rgb, 0.0);
	vec2 dir = textureLod(light_dir, lit_at, 0.0).xy;
	float a = grain((px + vec2(t * 3.0, t * 1.2)) / vec2(150.0, 96.0)).r, b = grain((px * 0.8 + vec2(-t * 2.4, t * 1.6) + 51.0) / vec2(150.0, 96.0)).r;
	float k = in_pool > 0.5 ? step(0.67, a * b) * 0.8 : 0.0;
	k += rim > 0.5 ? 0.0 : floor(smoothstep(0.30, 1.0, length(dir)) * 4.0 + bayer(px)) / 4.0 * 0.16;
	gleam = lamp * k * mirror_k;
	return col;
}

void ps_chao() {
	vec2 where = gl_FragCoord.xy / zoom + cam;
	vec2 px = floor(where * 2.0) + 0.5;
	vec2 c = px / 32.0;
	vec4 m = textureLod(mask, c / cells, 0.0);
	float n = grain(px / 128.0).g * 0.6 + grain(px / 47.0).g * 0.4;
	float path = m.r + (n - 0.5) * 0.55;
	float w = m.g + (n - 0.5) * 0.30;
	vec3 col = ground(px, path, m.b);
	vec2 lit_at = (px * 0.5 - light_from) * 2.0 / light_size;
	if (sw_relief > 0.5 && w <= 0.5) {                   // pedras e tufos ganham lado claro e lado escuro
		vec3 d = textureLod(light_dir, lit_at, 0.0).rgb;
		vec2 to = d.xy + vec2(-0.10, -0.14) * ambient.g;   // um pouco de luz do céu
		float power = min(length(to) * 2.2, 1.0);
		vec2 o = round(normalize(to + 1e-5) * 1.45);
		float rise = luma(ground(px - o, path, m.b)) - luma(ground(px + o, path, m.b));
		col *= 1.0 + clamp(rise * 2.4, -0.30, 0.38) * power;
	}
	if (m.b <= 0.5) {
		if (path > 0.5 && path < 0.56) col *= 0.62;
		else if (path > 0.44 && path <= 0.5) col *= 0.86;
	}

	vec3 lit = soft_light(textureLod(light_ground, lit_at, 0.0).rgb, 0.60);
	float shade = 1.0 - 0.46 * textureLod(shadow_tex, gl_FragCoord.xy / (SCREEN * zoom), 0.0).r;
	vec3 glint = vec3(0);
	if (w > 0.5) {
		float high = liq_more.x > 2.5 ? 0.62 : 0.22;
		float north = textureLod(mask, (c - vec2(0.0, high)) / cells, 0.0).g + (n - 0.5) * 0.30;
		float shine = 0.0;
		if (liq_more.x > 1.5) {                          // brilha sozinho: nem luz nem sombra mudam a cor
			col = liq_more.x > 2.5 ? abyss(px, w, north, n) : lava(px, w, n);
			lit = vec3(1);
			shade = mix(1.0, shade, liq_more.x > 2.5 ? 0.0 : 0.35);
			m.a = 0.0;
		} else col = sw_water > 0.5 ? water(px, w, north, n, shine) : liq_mid.rgb * 0.7;
		if (sw_mirror > 0.5 && north > 0.5 && liq_more.x < 1.5) {
			// reflexo tremido de árvores, casas e gente, em pixels inteiros
			float t = floor(time * 9.0) / 9.0;
			float wob = round(sin(px.y * 0.55 + t * 4.0) * 1.3 + (grain((px + t * 7.0) / 90.0).r - 0.5) * 3.0);
			vec2 q = ((px + vec2(wob, 0)) * 0.5 - cam) / SCREEN;
			vec4 r = textureLod(mirror_tex, q, 0.0);
			col = mix(col, r.rgb / max(r.a, 0.001) * vec3(0.55, 0.75, 0.9), r.a * 0.5 * smoothstep(0.5, 0.62, w));
		}
		// a luz dos lampiões cintila nas ondas
		glint = max(textureLod(light_people, lit_at, 0.0).rgb - ambient.rgb, 0.0) * shine * 0.55;
		shade = mix(1.0, shade, 0.5);
	} else if (w > 0.40) {
		col = mix(col, vec3(0.16, 0.125, 0.10), 0.72);
	}
	if (w <= 0.5 && sw_wet > 0.5 && extra.y + extra.z > 0.0) col = wet_floor(px, col, lit_at, path, m.b, glint);
	// sombra de paredes e árvores em degraus, como no resto do desenho
	col *= 1.0 - 0.17 * floor(smoothstep(0.05, 0.75, m.a) * 3.99);
	col = col * lit * shade + glint;
	if (rift.w > 0.0) {                                  // o mundo ainda não cicatrizou: dá para ver as estrelas
		float d = length((px * 0.5 - rift.xy) * vec2(1.0, 1.25)) / rift.z;
		if (d < 1.0) {
			float k = cracks(px / 44.0 + (n - 0.5) * 0.35) * 22.0;            // em unidades
			float open = rift.w * (1.0 - d) * (1.0 - d) * 5.2 + (d < 0.92 ? 0.22 * rift.w : 0.0);
			if (k < open) col = little_sky(px) * 1.15;
			else if (k < open + 0.55) col = vec3(0.55, 0.95, 1.25) * (0.55 + 0.6 * rift.w * (1.0 - d));
			else col += vec3(0.22, 0.16, 0.55) * exp(-(k - open) * 0.45) * rift.w * (1.0 - d) * 0.8;
		}
	}
	o0 = vec4(col, 1.0);
}
