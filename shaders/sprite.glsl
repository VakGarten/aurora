// Personagens, objetos, paredes e partículas, já com a luz do mapa. Também a interface.
layout(binding = 0) uniform sampler2D tex;
layout(binding = 5) uniform sampler2D light_ground;
layout(binding = 6) uniform sampler2D light_people;
layout(binding = 7) uniform sampler2D shadow_tex;
layout(binding = 9) uniform sampler2D light_dir;

// fx.x: 0 parede (luz do chão), 1 personagem, 2 brilha sozinho, 3 silhueta de estrelas
// fx.y: balanço do vento em pixels, fx.z: atraso do balanço, fx.w: altura (0 no pé, 1 no topo)
vec2 sway() {
	vec2 p = uv;
	if (fx.y > 0.0 && sw_wind > 0.5) {
		float gust = sin(time * 1.3 + fx.z) * 0.6 + sin(time * 2.9 + fx.z * 1.7) * 0.4;
		p.x += round(gust * fx.y * fx.w * fx.w) / float(textureSize(tex, 0).x);      // sempre em pixels inteiros
	}
	return p;
}

void ps_sprite() {
	vec2 dx = dFdx(uv) * zoom * 0.5, dy = dFdy(uv) * zoom * 0.5;     // um pixel da arte para a direita e para baixo
	vec2 at = sway();
	vec4 t = textureLod(tex, at, 0.0);
	float a = t.a * color.a;
	if (a < 0.004) discard;
	if (fx.x > 2.5) {                                              // barreira quebrada: só o contorno, cheio de estrelas
		vec2 p = floor((gl_FragCoord.xy / zoom + cam) * 2.0) + 0.5;
		if (t.a < 0.5 || bayer(p) > color.a * 1.35) discard;
		float rim = min(min(textureLod(tex, at + dx, 0.0).a, textureLod(tex, at - dx, 0.0).a), min(textureLod(tex, at + dy, 0.0).a, textureLod(tex, at - dy, 0.0).a));
		o0 = vec4(rim < 0.5 ? vec3(0.6, 1.1, 1.5) : little_sky(p) * 1.25, 1);
		return;
	}
	bool alone = t.a > 0.97 && t.a < 0.99;                           // alfa 250: a arte pede para brilhar sozinha
	vec3 c = min(t.rgb * color.rgb, 1.25);
	if (alone) c *= 1.45;
	else if (fx.x < 1.5) {
		vec2 where = floor((gl_FragCoord.xy / zoom + cam) * 2.0) + 0.5;
		vec2 l = (where * 0.5 - light_from) * 2.0 / light_size;
		vec3 from = textureLod(light_dir, l, 0.0).rgb;
		vec2 to = normalize(from.xy + 1e-5);
		if (fx.x < 0.5) {
			if (sw_relief > 0.5) {
				vec2 o = dx * round(to.x * 1.45) + dy * round(to.y * 1.45);
				c *= 1.0 + clamp((luma(textureLod(tex, at - o, 0.0).rgb) - luma(textureLod(tex, at + o, 0.0).rgb)) * 1.4, -0.22, 0.28) * min(length(from.xy) * 2.0, 1.0);
			}
			c *= soft_light(textureLod(light_ground, l, 0.0).rgb, 0.60);
			c *= 1.0 - 0.46 * textureLod(shadow_tex, gl_FragCoord.xy / (SCREEN * zoom), 0.0).r;
		} else {
			vec3 base = c;
			c *= soft_light(textureLod(light_people, l, 0.0).rgb, 0.35);
			if (sw_relief > 0.5 && t.a > 0.99 && fx.y == 0.0) {      // contorno aceso do lado da luz
				vec2 o = dx * to.x + dy * to.y;
				float rim = textureLod(tex, at + o * 2.0, 0.0).a < 0.5 && textureLod(tex, at + o, 0.0).a > 0.5 ? 1.0 : 0.0;
				c += (base * 0.8 + 0.10) * textureLod(light_people, l, 0.0).rgb * rim * min(length(from.xy) * 1.6, 0.75);
			}
		}
	}
	o0 = vec4(c, a);
}

// Reflexo na água: a cor pura, sem luz.
void ps_puro() {
	vec4 t = textureLod(tex, sway(), 0.0) * color;
	o0 = vec4(t.rgb * t.a, t.a);
}

// Silhueta deitada no chão.
void ps_sombra() { o0 = vec4(textureLod(tex, sway(), 0.0).a * color.a); }

void ps_ui() { o0 = textureLod(tex, uv, 0.0) * color; }
