// Efeitos sobre a imagem pronta: brilho, onda de choque, névoa, raios de sol, cor de cada lugar e tubo antigo.
layout(binding = 0) uniform sampler2D scene;
layout(binding = 1) uniform sampler2D bloom;
layout(binding = 4) uniform sampler2D noise_tex;
layout(binding = 5) uniform sampler2D light_ground;
layout(binding = 6) uniform sampler2D light_people;
layout(binding = 9) uniform sampler2D light_dir;

vec3 shafts(vec2 at, vec2 grid) {
	vec2 k = 2.0 / light_size, l = (at * SCREEN + cam - light_from) * k;
	vec2 to = textureLod(light_dir, l, 0.0).xy;
	float power = length(to);
	vec2 dir = to / max(power, 0.001);
	vec3 sum = vec3(0);
	float jitter = bayer(grid);
	for (int i = 0; i < 8; i++) sum += max(textureLod(light_ground, l + dir * k * (float(i) + jitter) * 5.0, 0.0).rgb - ambient.rgb, 0.0) * (1.0 - float(i) / 9.0);
	float a = atan(dir.y, dir.x);
	float beam = 0.45 + 0.55 * noise(vec2(a * 9.0 + time * 0.10, time * 0.16)) + 0.35 * noise(vec2(a * 23.0 - time * 0.16, 4.0));
	return sum / 4.6 * beam;
}

// ---------- brilho em cinco tamanhos: desce pela metade a cada passo e volta somando ----------
void ps_claro() {
	vec2 s = 0.5 / SCREEN;
	vec3 c = vec3(0);
	for (int y = 0; y < 2; y++) for (int x = 0; x < 2; x++) c += min(textureLod(scene, uv + (vec2(x, y) * 2.0 - 1.0) * s * 0.5, 0.0).rgb, 4.0);
	c *= 0.25;
	float v = max(c.r, max(c.g, c.b));
	o0 = vec4(c * smoothstep(0.62, 1.15, v), 1);
}
void ps_desce() {
	vec2 s = 1.0 / vec2(textureSize(scene, 0));
	vec3 c = textureLod(scene, uv, 0.0).rgb * 4.0;
	for (int i = 0; i < 4; i++) c += textureLod(scene, uv + (vec2(i & 1, i >> 1) * 2.0 - 1.0) * s, 0.0).rgb;
	o0 = vec4(c / 8.0, 1);
}
void ps_sobe() {
	vec2 s = 1.0 / vec2(textureSize(scene, 0));
	vec3 c = vec3(0);
	for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++)
		c += textureLod(scene, uv + vec2(x, y) * s, 0.0).rgb * float((2 - abs(x)) * (2 - abs(y)));
	o0 = vec4(c / 16.0 * 0.85, 1);
}

void ps_final() {
	vec2 at = uv;
	if (sw_heat > 0.5 && extra.w > 0.0) {
		vec2 g = floor((uv * SCREEN + cam) * 2.0);
		float t = floor(time * 14.0) / 14.0;
		float rise = noise(vec2(g.x / 26.0, g.y / 15.0 + t * 2.4)) - 0.5;
		float hot = smoothstep(0.02, 0.45, luma(max(textureLod(light_people, (uv * SCREEN + cam - light_from) * 2.0 / light_size, 0.0).rgb - ambient.rgb, 0.0)));
		at.x += round(rise * 3.6 * hot) * 0.5 / SCREEN.x * extra.w;
	}
	if (wave.w > 0.0) {                                  // onda de choque
		vec2 v = at * SCREEN + cam - wave.xy;
		float d = length(v);
		float ring = exp(-pow((d - wave.z) / 9.0, 2.0));
		at -= v / max(d, 1.0) * ring * wave.w * 5.0 / SCREEN;
	}
	vec2 split = (at - 0.5) * hurt * 0.012;              // cores separadas ao apanhar
	vec3 c = vec3(textureLod(scene, at + split, 0.0).r, textureLod(scene, at, 0.0).g, textureLod(scene, at - split, 0.0).b);
	if (sw_bloom > 0.5) c += textureLod(bloom, at, 0.0).rgb * 0.40;

	if (sw_tone > 0.5) {
		c = c / (1.0 + max(max(c.r, max(c.g, c.b)) - 0.85, 0.0));          // claros não estouram
		float l = luma(c);
		c = mix(vec3(l), c, 1.06);
		c += tone_low.rgb * tone_low.a * (1.0 - smoothstep(0.0, 0.45, l));
		c = mix(c, c * tone_high.rgb, tone_high.a * smoothstep(0.25, 0.85, l));
	}

	if (sw_cloud > 0.5 && extra.x > 0.0) {
		vec2 g = floor((uv * SCREEN + cam) * 2.0) * 0.5;
		float v = textureLod(noise_tex, g / 760.0 + vec2(time * 0.0065, time * 0.0032), 0.0).g;
		c *= 1.0 - 0.20 * floor(smoothstep(0.46, 0.66, v) * 4.0 + bayer(g * 2.0)) / 4.0;
	}
	if (sw_shaft > 0.5) {
		vec2 g = floor((uv * SCREEN + cam) * 2.0);
		vec3 s = shafts((g * 0.5 + 0.25 - cam) / SCREEN, g);
		float dust = 0.55 + 0.9 * textureLod(noise_tex, g / 520.0 + vec2(-time * 0.012, time * 0.007), 0.0).g;
		s = floor(s * dust * 18.0 + bayer(g)) / 18.0;
		c += s * (0.050 + 0.22 * min(fog.a, 0.4)) * (1.0 - 0.7 * luma(c));
	}
	vec2 p = floor(uv * SCREEN + cam);
	if (sw_fog > 0.5) {
		float a = textureLod(noise_tex, p / 420.0 + vec2(time * 0.008, time * 0.002), 0.0).g;
		float b = textureLod(noise_tex, p / 230.0 + vec2(-time * 0.011, time * 0.004), 0.0).g;
		float dens = a * 0.6 + b * 0.4;
		c = mix(c, fog.rgb, smoothstep(0.38, 0.85, dens + 0.08) * fog.a);
		vec2 near = floor(uv * SCREEN + cam * 1.35);
		float veil = textureLod(noise_tex, near / vec2(610.0, 330.0) + vec2(time * 0.017, 0.3), 0.0).g;
		c = mix(c, fog.rgb * 1.15, floor(smoothstep(0.50, 0.80, veil) * 5.0 + bayer(near * 2.0)) / 5.0 * fog.a * 0.55);
		// a névoa perto das tochas e lampiões acende
		vec2 l = (uv * SCREEN + cam - light_from) * 2.0 / light_size;
		c += max(textureLod(light_people, l, 0.0).rgb - ambient.rgb, 0.0) * (0.03 + 0.10 * smoothstep(0.35, 0.8, dens)) * min(fog.a * 5.0, 1.0);
	}
	if (sw_rays > 0.5 && extra.x > 0.0) {                // raios de sol entre as copas
		vec2 q = floor((uv * SCREEN + cam) * 2.0) * 0.5;
		float across = dot(q, vec2(0.86, 0.51));
		float s = noise(vec2(across / 21.0 + time * 0.045, 3.0)) * 0.65 + noise(vec2(across / 8.0 - time * 0.03, 9.0)) * 0.35;
		float down = noise(vec2(dot(q, vec2(-0.51, 0.86)) / 90.0, across / 60.0));
		float ray = floor(smoothstep(0.52, 0.86, s) * smoothstep(0.20, 0.75, down) * 4.0 + bayer(q * 2.0)) / 4.0;
		c += vec3(1.0, 0.86, 0.58) * ray * extra.x * (0.45 + luma(c));
	}
	vec2 q = (uv - 0.5) * vec2(1.0, 0.92);
	float edge = smoothstep(0.34, 0.78, length(q));
	if (sw_fog > 0.5) c = mix(c, vec3(0.02, 0.01, 0.04), edge * 0.62);
	float pulse = max(hurt * 0.8, danger * (0.30 + 0.16 * sin(time * 5.0)));
	c = mix(c, vec3(0.55, 0.03, 0.05), smoothstep(0.30, 0.75, length(q)) * pulse);
	o0 = vec4(clamp(c, 0.0, 1.0), 1);
}

// Leva a imagem pronta para a janela.
void ps_janela() {
	if (sw_crt < 0.5) { o0 = vec4(textureLod(scene, uv, 0.0).rgb, 1); return; }
	vec2 q = uv * 2.0 - 1.0;                             // vidro curvo
	q *= 1.0 + dot(q.yx * q.yx, vec2(0.022, 0.034));
	vec2 p = q * 0.5 + 0.5;
	if (p.x < 0.0 || p.y < 0.0 || p.x > 1.0 || p.y > 1.0) { o0 = vec4(0, 0, 0, 1); return; }
	vec3 c = vec3(textureLod(scene, p + vec2(0.0007, 0), 0.0).r, textureLod(scene, p, 0.0).g, textureLod(scene, p - vec2(0.0007, 0), 0.0).b);
	c *= 0.80 + 0.20 * sin(p.y * 360.0 * 6.2831853);
	c *= 1.0 - 0.35 * pow(length(q) * 0.7, 3.0);
	o0 = vec4(c * 1.18, 1);
}
