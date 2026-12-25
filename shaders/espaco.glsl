// O espaço que aparece quando o mundo quebra: nuvens de gás, estrelas em camadas, planeta com anel,
// galáxia espiral (que pode ser cortada ao meio) e a explosão final. Tudo calculado, sem imagens.
const float TAU = 6.2831853;

vec3 clouds(vec2 q, float t) {
	vec2 w = vec2(fbm(q * 1.4 + vec2(t * 0.05, 0.0)), fbm(q * 1.4 + 7.3));
	float n = fbm(q * 1.7 + w * 1.9 + vec2(t * 0.09, 0.0));
	float m = fbm(q * 1.15 - w * 1.5 + 3.1);
	vec3 c = mix(vec3(0.006, 0.005, 0.030), vec3(0.040, 0.022, 0.15), n);
	c += vec3(0.34, 0.09, 0.56) * pow(smoothstep(0.42, 0.90, n), 1.6);
	c += vec3(0.04, 0.34, 0.62) * pow(smoothstep(0.46, 0.88, m), 1.8);
	c += vec3(0.95, 0.38, 0.40) * pow(smoothstep(0.32, 0.60, n * m), 2.0) * 0.55;
	c *= 0.42 + 0.58 * smoothstep(0.24, 0.56, fbm(q * 3.0 + w + 9.0));       // poeira escura na frente
	return c;
}

vec3 star_layer(vec2 p, float size, float chance, float seed, float shine) {
	vec2 cell = floor(p / size), at = fract(p / size) * size;
	float h = hash(cell + seed);
	if (h > chance) return vec3(0);
	vec2 s = floor((0.2 + 0.6 * hash2(cell + seed + 5.0)) * size * 2.0) * 0.5 + 0.25;
	vec2 d = abs(at - s);
	float big = hash(cell + seed + 11.0);
	float blink = 0.65 + 0.35 * sin(time * (1.5 + big * 4.0) + h * 400.0);
	vec3 tint = big < 0.33 ? vec3(0.62, 0.80, 1.35) : big < 0.7 ? vec3(1.1, 1.08, 1.15) : big < 0.88 ? vec3(1.35, 0.95, 0.62) : vec3(1.35, 0.62, 1.10);
	float v = d.x < 0.26 && d.y < 0.26 ? 1.0 : 0.0;
	if (big > 0.80) {                                    // as maiores ganham pontas em cruz
		float arm = 1.0 + 3.0 * shine * blink;
		v = max(v, (d.x < 0.26 && d.y < arm) || (d.y < 0.26 && d.x < arm) ? 0.55 * (1.0 - max(d.x, d.y) / (arm + 0.4)) + 0.05 : 0.0);
		v += 0.10 * shine * exp(-dot(d, d) * 0.12);
	}
	return tint * v * blink;
}

// Riscos de luz para o voo entre as estrelas.
vec3 streaks(vec2 p, float speed) {
	float r = length(p) + 0.01, a = atan(p.y, p.x) / TAU + 0.5;
	vec3 c = vec3(0);
	for (int i = 0; i < 4; i++) {
		float n = 70.0 + 46.0 * float(i), id = floor(a * n), h = hash(vec2(id, float(i) * 9.0));
		float across = abs(fract(a * n) - 0.5) / n * TAU * r;
		float head = fract(h * 7.0 + time * (0.7 + h) * 1.2);
		float at = head * head * 230.0, len = at * 0.55 * speed + 1.0;
		float v = smoothstep(at - len, at, r) * step(r, at) * step(across, 0.35 + 0.4 * head);
		c += mix(vec3(0.5, 0.75, 1.6), vec3(1.5, 0.9, 1.6), h) * v * step(0.35, h);
	}
	return c * speed;
}

vec4 planet(vec2 p) {                                    // gigante de gás com anel
	float R = c_planet.z;
	vec2 d = (p - c_planet.xy) / R;
	vec2 e = spin(0.42) * d;
	float ring = length(e * vec2(1.0, 3.7));
	bool front = e.y > 0.0;
	vec4 o = vec4(0);
	float r2 = dot(d, d);
	if (r2 < 1.0) {
		vec3 n = vec3(d, sqrt(1.0 - r2));
		float lat = e.y + (fbm(vec2(e.x * 1.6 + time * 0.03, e.y * 7.0)) - 0.5) * 0.22;
		float band = sin(lat * 15.0) * 0.5 + 0.5;
		vec3 c = mix(vec3(0.30, 0.12, 0.44), vec3(0.96, 0.52, 0.42), band);
		c = mix(c, vec3(0.99, 0.86, 0.66), smoothstep(0.72, 0.95, fbm(vec2(e.x * 2.0, lat * 11.0) + 4.0) + band * 0.25));
		float light = dot(n, normalize(vec3(0.75, -0.45, 0.42)));
		c *= smoothstep(-0.15, 0.85, light) * 1.05 + 0.03;
		c += vec3(0.25, 0.55, 1.1) * pow(1.0 - n.z, 3.0) * sat(light + 0.35);
		if (ring > 1.32 && ring < 2.2 && !front) c *= 1.0;
		o = vec4(c, 1);
	}
	if (ring > 1.32 && ring < 2.2 && (front || r2 > 1.0)) {
		float g = noise(vec2(ring * 26.0, 1.0)) * 0.7 + noise(vec2(ring * 70.0, 5.0)) * 0.3;
		float a = smoothstep(0.25, 0.6, g) * 0.85 * step(0.03, abs(ring - 1.86));
		float dark = !front && dot(d - vec2(-0.75, 0.45) * 0.9, d - vec2(-0.75, 0.45) * 0.9) < 0.8 ? 0.25 : 1.0;
		vec3 c = mix(vec3(0.55, 0.36, 0.66), vec3(1.0, 0.86, 0.74), g) * dark;
		o = vec4(mix(o.rgb, c, a), max(o.a, a));
	}
	return o * c_planet.w;
}

vec4 galaxy(vec2 p) {
	vec2 along = vec2(cos(c_galaxy2.w), sin(c_galaxy2.w)), side = vec2(-along.y, along.x);
	vec2 d = p - c_galaxy.xy;
	float cut = c_galaxy2.y, where = dot(d, side), wall = 0.0;
	if (cut > 0.0) {                                     // as duas metades se afastam e escorregam
		float rough = (fbm(vec2(dot(d, along) * 0.10, 2.0)) - 0.5) * min(cut, 6.0);
		where += rough;
		wall = abs(where) - cut;
		if (wall < 0.0) return vec4(0);
		d -= sign(where) * (side * cut + along * cut * 0.7);
	}
	vec2 e = spin(-0.45) * d / c_galaxy.z;
	e.y /= c_galaxy2.z;
	float r = length(e);
	if (r > 1.25) return vec4(0);
	float th = atan(e.y, e.x), t = c_galaxy.w;
	float wind = th - 4.4 * log(r + 0.06) - t;           // braços em espiral logarítmica
	vec2 grain = spin(-t) * e;
	float dust = fbm(grain * 7.0 + 3.0), knots = fbm(grain * 15.0 + 20.0);
	float arm = pow(0.5 + 0.5 * cos(wind * 2.0 + (dust - 0.5) * 2.2), 2.2);
	float thin = pow(0.5 + 0.5 * cos(wind * 4.0 + 1.5 + (knots - 0.5) * 2.0), 3.0);
	float lane = pow(0.5 + 0.5 * cos(wind * 2.0 + 1.25 + (dust - 0.5) * 2.0), 5.0);
	float disc = exp(-r * 2.9) * smoothstep(1.22, 0.55, r);
	vec3 c = mix(vec3(0.42, 0.40, 1.30), vec3(1.25, 0.70, 1.15), sat(1.0 - r * 1.9)) * (0.16 + 1.55 * arm + 0.45 * thin) * disc * (0.5 + dust);
	c += vec3(1.7, 0.45, 0.95) * smoothstep(0.62, 0.80, knots) * arm * disc * 2.4;      // berçários de estrelas
	c += vec3(0.30, 0.85, 1.60) * smoothstep(0.60, 0.74, dust) * arm * disc * 1.0;
	c *= 1.0 - 0.72 * lane * smoothstep(0.08, 0.25, r);
	vec2 cell = floor(grain * 150.0);
	float s = hash(cell);
	if (s > 0.955 - 0.05 * arm) c += vec3(1.1, 1.1, 1.5) * disc * (0.6 + 2.4 * hash(cell + 3.0)) * (0.7 + 0.3 * sin(time * 3.0 + s * 700.0));
	c += vec3(1.9, 1.45, 0.95) * exp(-r * r * 60.0) * 1.5 + vec3(1.2, 0.75, 0.62) * exp(-r * 8.5) * 0.85;
	if (cut > 0.0) c += (vec3(1.0, 1.7, 2.6) * exp(-wall * 1.3) + vec3(1.2, 0.4, 1.8) * exp(-wall * 0.22) * 0.5) * smoothstep(1.2, 0.2, r) * 1.6;
	return vec4(c, 1) * c_galaxy2.x;
}

void ps_espaco() {
	vec2 px = floor(gl_FragCoord.xy);                    // cada pixel vale meia unidade, como a arte
	vec2 p = (px + 0.5) * 0.5 - SCREEN * 0.5;
	float t = c_space.x;
	vec3 c = clouds(p / 150.0 + vec2(t * 0.02, 0.0), t) * c_space.y;
	vec4 g = c_galaxy2.x > 0.0 ? galaxy(p) : vec4(0);
	c = c * (1.0 - 0.35 * g.a) + g.rgb;
	c = steps(max(c, 0.0), 18.0, px);                    // poucos tons e trama, como o resto do jogo
	c += star_layer(p + vec2(t * 1.3, 0), 7.0, 0.42, 3.0, 0.0) * 0.42 * c_space.w;
	c += star_layer(p + vec2(t * 2.6, 0), 15.0, 0.55, 40.0, 0.0) * 0.8 * c_space.w;
	c += star_layer(p + vec2(t * 5.0, 0), 34.0, 0.62, 90.0, 1.0) * 1.35 * c_space.w;
	for (int i = 0; i < 3; i++) {                        // estrelas cadentes
		float slot = floor(time * 0.7 + float(i) * 0.37), k = fract(time * 0.7 + float(i) * 0.37);
		vec2 from = (hash2(vec2(slot, float(i))) - vec2(0.3, 0.9)) * vec2(300, 130), dir = normalize(vec2(-0.86, 0.42));
		vec2 q = p - from - dir * k * 260.0;
		float back = -dot(q, dir), off = abs(dot(q, vec2(-dir.y, dir.x)));
		if (back > 0.0 && back < 34.0 && off < 0.3) c += vec3(0.9, 1.1, 1.6) * (1.0 - back / 34.0) * c_space.w * (1.0 - k);
	}
	if (c_space.z > 0.0) c += streaks(p, c_space.z);
	if (c_planet.w > 0.0) {
		vec4 b = planet(p);
		c = mix(c, steps(b.rgb, 14.0, px), b.a);
	}
	if (c_nova.w > 0.0) {                                // supernova
		vec2 d = p - c_nova.xy;
		float r = length(d), a = atan(d.y, d.x);
		float rays = noise(vec2(a * 9.0, time * 1.5)) * 0.6 + noise(vec2(a * 24.0, 4.0)) * 0.4;
		float shell = r - c_nova.z * (0.90 + 0.20 * fbm(vec2(a * 3.0 + 9.0, time * 0.6)));
		vec3 fire = mix(vec3(2.6, 2.2, 2.0), vec3(0.8, 0.35, 2.2), sat(r / max(c_nova.z, 1.0)));
		c += fire * c_nova.w * (shell < 0.0 ? exp(shell * 0.055) * (0.5 + rays) : exp(-shell * 0.16) * 0.9);
		c += vec3(1.0, 1.6, 2.6) * c_nova.w * exp(-abs(shell) * 0.5) * 1.6;
		c += vec3(2.4, 2.2, 2.6) * c_nova.w * exp(-r * r / (40.0 + c_nova.z * 9.0));
		c += vec3(1.0, 0.8, 1.6) * c_nova.w * pow(rays, 4.0) * exp(-r / 130.0) * 1.8;
	}
	o0 = vec4(c * c_world.z, 1);
}
