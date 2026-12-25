// Cutscene da Quebra-Mundos: o mundo como imagem, os cacos de vidro, os traços de luz e o acabamento de cinema.
layout(binding = 0) uniform sampler2D tex;
layout(binding = 1) uniform sampler2D bloom;
layout(binding = 2) uniform sampler2D sky;
const float TAU = 6.2831853;

// O jogo congelado, perdendo a cor enquanto a espada bebe a luz.
void ps_mundo() {
	vec3 c = uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0 ? vec3(0.02, 0.01, 0.04) : textureLod(tex, uv, 0.0).rgb;
	float l = luma(c);
	c = mix(l * vec3(0.72, 0.80, 1.18), c, c_world.x) * c_world.y;
	o0 = vec4(c, 1);
}

void ps_copia() { o0 = vec4(textureLod(tex, uv, 0.0).rgb, 1); }

// Desenhos que brilham sozinhos. Cor acima de 1 vira brilho.
void ps_cena() {
	vec4 t = textureLod(tex, uv, 0.0);
	if (t.a < 0.004) discard;
	if (t.a > 0.97 && t.a < 0.99) t.rgb *= 1.0 + 0.75 * fx.y;
	vec3 c = mix(t.rgb * color.rgb, color.rgb, fx.x);     // fx.x = silhueta de uma cor só
	o0 = vec4(c, t.a * color.a);
}

// Vidro: fx.xyz = direção da face, fx.w = 0 frente, 1 lado cortado, 2 verso. color = luz, borda, rachadura, presença.
void ps_caco() {
	vec3 n = normalize(fx.xyz);
	bool rim = fx.w > 0.5 && fx.w < 1.5, back = fx.w > 1.5;
	vec3 c = textureLod(tex, clamp(uv + n.xy * 0.018 * c_world.w, 0.001, 0.999), 0.0).rgb;
	vec3 to = normalize(vec3(0.45, -0.62, 0.64));
	float shine = pow(sat(abs(dot(n, to))), 26.0), graze = pow(1.0 - sat(abs(n.z)), 2.0);
	vec3 seen = textureLod(sky, fract(gl_FragCoord.xy / (SCREEN * zoom) + n.xy * 0.35), 0.0).rgb;
	c *= 1.0 + 0.45 * c_world.w;
	if (back) c = c * vec3(0.42, 0.50, 0.80) + seen * 0.30 + vec3(0.01, 0.03, 0.08);
	if (rim) c = mix(c, vec3(0.35, 0.95, 1.35), 0.72) * (0.75 + 0.8 * graze) + shine * 1.4;
	else {
		c *= mix(1.0, color.r, c_world.w);
		c += (vec3(0.9, 1.05, 1.25) * shine * 0.80 + vec3(0.16, 0.36, 0.75) * graze * 0.35 + seen * graze * 0.5) * c_world.w;
	}
	float edge = exp(-color.g * 2.1) + 0.07 * exp(-color.g * 0.35) * min(color.b, 1.0);                    // luz que vaza pela borda
	c += vec3(0.45, 0.95, 1.55) * edge * color.b;
	o0 = vec4(c, color.a);
}

float star_poly(vec2 p, float k) {                        // distância até uma estrela de linhas {8/3}
	float d = 9.0;
	for (int i = 0; i < 8; i++) {
		float a = float(i) / 8.0 * TAU, b = a + 3.0 / 8.0 * TAU;
		vec2 u = vec2(cos(a), sin(a)) * k, v = vec2(cos(b), sin(b)) * k, e = v - u, q = p - u;
		d = min(d, length(q - e * clamp(dot(q, e) / dot(e, e), 0.0, 1.0)));
	}
	return d;
}

// Formas de luz. fx.x escolhe: 0 mancha, 1 feixe, 2 anel, 3 círculo de runas, 4 estrela, 5 riscos em volta, 6 riscos de velocidade
void ps_traco() {
	vec2 dx = dFdx(uv), dy = dFdy(uv);
	float art = zoom * 0.5;                                 // encaixa a forma na grade de pixels da arte
	vec2 off = (floor(gl_FragCoord.xy / art) + 0.5) * art - gl_FragCoord.xy;
	vec2 p = uv + dx * off.x + dy * off.y;
	int kind = int(fx.x + 0.5);
	float v = 0.0, r = length(p), unit = length(vec2(dx.x, dy.x)) * art;       // tamanho de um pixel da arte em uv
	vec3 c = color.rgb;
	if (kind == 0) v = pow(sat(1.0 - r), 2.0);
	else if (kind == 1) {
		float w = 1.0 - fx.z * abs(p.x * 2.0 - 1.0);         // fx.z afina as pontas
		float wob = fx.y * (noise(vec2(p.x * 26.0 - time * 14.0, 3.0)) - 0.5);
		float d = abs(p.y + wob) / max(w, 0.02);
		v = smoothstep(0.30, 0.10, d) * 1.6 + pow(sat(1.0 - d), 3.0) * 0.7;
		c = mix(c, vec3(max(c.r, max(c.g, c.b))), smoothstep(0.26, 0.08, d) * 0.85);
	} else if (kind == 2) v = smoothstep(fx.z, 0.0, abs(r - fx.y)) * (fx.w > 0.0 ? smoothstep(0.2, 0.6, noise(vec2(atan(p.y, p.x) * 6.0, fx.w))) : 1.0);
	else if (kind == 3) {
		float turn = fx.y, show = fx.z, a = atan(p.y, p.x), line = max(unit * 0.9, 0.006);
		float reach = step(fract(a / TAU + 0.75), show);     // desenha-se em volta, como um compasso
		vec2 q = spin(turn) * p, s = spin(-turn * 0.6) * p;
		v += step(abs(r - 0.97), line) * reach + step(abs(r - 0.90), line * 0.6) * reach + step(abs(r - 0.70), line * 0.8) * reach;
		v += step(star_poly(q, 0.90), line * 0.8) * step(r, 0.90) * smoothstep(0.35, 0.8, show);
		v += step(star_poly(s, 0.46), line * 0.8) * smoothstep(0.55, 1.0, show) + step(abs(r - 0.46), line * 0.8) * reach;
		float b = atan(s.y, s.x) / TAU * 28.0;               // runas entre os anéis
		vec2 g = floor(vec2(fract(b) * 5.0, (r - 0.735) / 0.13 * 5.0));
		if (r > 0.735 && r < 0.865 && g.x > 0.5 && g.x < 4.5 && hash(g + floor(b) * 7.0) > 0.45) v += 0.8 * reach;
		float m = atan(q.y, q.x) / TAU * 72.0;
		if (r > 0.905 && r < 0.96 && fract(m) < 0.3) v += 0.55 * reach;
		v *= 0.85 + 0.15 * sin(time * 20.0 + r * 9.0);
	} else if (kind == 4) {
		vec2 q = abs(p);
		v = max(sat(1.0 - q.x) * step(q.y, 0.06 * (1.0 - q.x) + unit * 0.5), sat(1.0 - q.y) * step(q.x, 0.06 * (1.0 - q.y) + unit * 0.5)) + 0.5 * pow(sat(1.0 - r * 1.6), 3.0);
	} else if (kind == 5) {
		float a = atan(p.y, p.x) / TAU * 110.0, id = floor(a), h = hash(vec2(id, floor(time * 15.0)));
		v = step(fx.y + h * 0.5, r) * step(abs(fract(a) - 0.5), 0.16 + 0.34 * h * r) * step(0.45, h) * sat((r - fx.y) * 1.6);
	} else if (kind == 6) {
		float row = floor(p.y * fx.y), h = hash(vec2(row, 7.0));
		float x = fract(p.x * (0.6 + h) + time * (2.2 + h * 3.0) * fx.z + h * 9.0);
		v = step(0.58, h) * smoothstep(0.35 + 0.4 * h, 1.0, x) * (0.4 + 0.6 * hash(vec2(row, 2.0)));
	}
	o0 = vec4(c * v * color.a, 0);
}

// Acabamento: tremor de lente, clarões, quadro em negativo e grão de filme.
void ps_cine() {
	vec2 at = uv;
	if (c_view.w < 0.0) {                                   // cutscene desenhada em 2D: cor chapada, sem brilho nem lente
		vec3 f = textureLod(tex, at, 0.0).rgb;
		o0 = vec4(mix(f, vec3(0.97, 0.94, 0.89), floor(sat(c_fx.x) * 4.0 + 0.5) / 4.0), 1);
		return;
	}
	if (c_shock.w > 0.0) {
		vec2 v = at * SCREEN - c_shock.xy;
		float d = length(v), ring = exp(-pow((d - c_shock.z) / 11.0, 2.0));
		at -= v / max(d, 1.0) * ring * c_shock.w * 9.0 / SCREEN;
	}
	vec2 mid = c_view.xy / SCREEN;
	vec3 c = vec3(0);
	if (c_fx.z > 0.001) {                                   // borrão de zoom
		float j = hash(floor(gl_FragCoord.xy / zoom * 2.0) + c_view.z) / 14.0;
		for (int i = 0; i < 14; i++) {
			vec2 q = mix(at, mid, (float(i) / 14.0 + j) * c_fx.z), s = (q - mid) * c_fx.w;
			c += vec3(textureLod(tex, q + s, 0.0).r, textureLod(tex, q, 0.0).g, textureLod(tex, q - s, 0.0).b);
		}
		c /= 14.0;
	} else {                                                // cores que se separam nas bordas
		vec2 s = (at - mid) * c_fx.w;
		c = vec3(textureLod(tex, at + s, 0.0).r, textureLod(tex, at, 0.0).g, textureLod(tex, at - s, 0.0).b);
	}
	c += textureLod(bloom, at, 0.0).rgb * 0.52;
	float flash = sat(c_fx.x);
	c *= 1.0 + 2.6 * flash;                                 // o clarão acende a imagem antes de cobrir
	c = c / (1.0 + max(max(c.r, max(c.g, c.b)) - 0.80, 0.0) * 0.8);
	if (c_fx.y > 0.0) {                                     // quadro de impacto em preto e branco
		float l = luma(c), ink = step(0.24 + 0.10 * bayer(gl_FragCoord.xy / zoom * 2.0), l);
		vec3 a = mix(vec3(0.02, 0.01, 0.05), vec3(1.0, 0.99, 0.96), ink);
		c = mix(c, c_fx.y > 1.5 ? a : 1.0 - a, 1.0);
	}
	c = mix(c, vec3(0.96, 0.98, 1.0), flash * flash);
	vec2 q = (uv - 0.5) * vec2(1.0, 0.9);
	c *= 1.0 - 0.45 * smoothstep(0.34, 0.80, length(q)) * (1.0 - sat(c_fx.x));
	c += (hash(floor(gl_FragCoord.xy / zoom * 2.0) + fract(c_view.z * 13.7) * 91.0) - 0.5) * c_view.w;
	o0 = vec4(clamp(c, 0.0, 1.0), 1);
}
